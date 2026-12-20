#include "RmSerialFrame.h"

#include "CRC.h"

#include <QtEndian>

namespace RM {
namespace {

void setError(QString *error, const QString &message) {
  if (error) {
    *error = message;
  }
}

quint16 readLe16(const QByteArray &bytes, int offset) {
  return static_cast<quint16>(
      static_cast<quint8>(bytes.at(offset)) |
      (static_cast<quint16>(static_cast<quint8>(bytes.at(offset + 1))) << 8));
}

void writeLe16(QByteArray *bytes, int offset, quint16 value) {
  (*bytes)[offset] = static_cast<char>(value & 0xFF);
  (*bytes)[offset + 1] = static_cast<char>((value >> 8) & 0xFF);
}

} // namespace

bool RmSerialFrame::validateLength(quint16 commandId, int length,
                                   QString *error) {
  if (length < 0) {
    setError(error, QStringLiteral("serial payload length is negative"));
    return false;
  }
  if (commandId == RobotToTerminal && length > MaxRobotToTerminalPayload) {
    setError(error,
             QStringLiteral("0x0310 payload exceeds %1 bytes")
                 .arg(MaxRobotToTerminalPayload));
    return false;
  }
  if (commandId == TerminalToRobot && length > MaxTerminalToRobotPayload) {
    setError(error,
             QStringLiteral("0x0311 payload exceeds %1 bytes")
                 .arg(MaxTerminalToRobotPayload));
    return false;
  }
  return true;
}

QByteArray RmSerialFrame::encode(quint16 commandId, quint8 sequence,
                                 const QByteArray &data, QString *error) {
  if (error) {
    error->clear();
  }
  if (!validateLength(commandId, data.size(), error)) {
    return {};
  }

  QByteArray frame(HeaderBytes + data.size() + TailBytes, '\0');
  frame[0] = static_cast<char>(SOF);
  writeLe16(&frame, 1, static_cast<quint16>(data.size()));
  frame[3] = static_cast<char>(sequence);
  frame[4] = 0;
  writeLe16(&frame, 5, commandId);
  if (!data.isEmpty()) {
    frame.replace(HeaderBytes, data.size(), data);
  }

  auto *raw = reinterpret_cast<unsigned char *>(frame.data());
  Append_CRC8_Check_Sum(raw, 5);
  Append_CRC16_Check_Sum(raw, frame.size());
  return frame;
}

bool RmSerialFrame::decodeExact(const QByteArray &frame, Decoded *decoded,
                                QString *error) {
  if (error) {
    error->clear();
  }
  if (!decoded) {
    setError(error, QStringLiteral("decoded frame output is null"));
    return false;
  }
  if (frame.size() < HeaderBytes + TailBytes) {
    setError(error, QStringLiteral("serial frame is shorter than 9 bytes"));
    return false;
  }
  if (static_cast<quint8>(frame.at(0)) != SOF) {
    setError(error, QStringLiteral("serial frame SOF is not 0xA5"));
    return false;
  }

  const quint16 dataLength = readLe16(frame, 1);
  const quint16 commandId = readLe16(frame, 5);
  if (!validateLength(commandId, dataLength, error)) {
    return false;
  }

  const int expectedLength = HeaderBytes + dataLength + TailBytes;
  if (frame.size() != expectedLength) {
    setError(error,
             QStringLiteral("serial frame length mismatch: expected %1 got %2")
                 .arg(expectedLength)
                 .arg(frame.size()));
    return false;
  }

  QByteArray mutableFrame = frame;
  auto *raw = reinterpret_cast<unsigned char *>(mutableFrame.data());
  if (!Verify_CRC8_Check_Sum(raw, 5)) {
    setError(error, QStringLiteral("serial frame header CRC8 mismatch"));
    return false;
  }
  if (!Verify_CRC16_Check_Sum(raw, frame.size())) {
    setError(error, QStringLiteral("serial frame CRC16 mismatch"));
    return false;
  }

  decoded->commandId = commandId;
  decoded->sequence = static_cast<quint8>(frame.at(3));
  decoded->data = frame.mid(HeaderBytes, dataLength);
  return true;
}

RmSerialStreamDecoder::Result
RmSerialStreamDecoder::push(const QByteArray &bytes,
                            RmSerialFrame::Decoded *decoded, QString *error) {
  if (error) {
    error->clear();
  }
  if (!bytes.isEmpty()) {
    m_buffer.append(bytes);
  }
  if (m_buffer.size() > 4096) {
    m_buffer = m_buffer.right(1024);
    setError(error, QStringLiteral("serial receive buffer overflow; resynced"));
    return Result::InvalidFrame;
  }

  while (!m_buffer.isEmpty()) {
    const int sof = m_buffer.indexOf(static_cast<char>(RmSerialFrame::SOF));
    if (sof < 0) {
      m_buffer.clear();
      setError(error, QStringLiteral("serial noise discarded; SOF not found"));
      return Result::InvalidFrame;
    }
    if (sof > 0) {
      m_buffer.remove(0, sof);
    }
    if (m_buffer.size() < RmSerialFrame::HeaderBytes) {
      return Result::NeedMoreData;
    }

    const quint16 dataLength = readLe16(m_buffer, 1);
    const quint16 commandId = readLe16(m_buffer, 5);
    if (!RmSerialFrame::validateLength(commandId, dataLength, error)) {
      m_buffer.remove(0, 1);
      return Result::InvalidFrame;
    }

    const int frameLength =
        RmSerialFrame::HeaderBytes + dataLength + RmSerialFrame::TailBytes;
    if (m_buffer.size() < frameLength) {
      return Result::NeedMoreData;
    }

    const QByteArray candidate = m_buffer.left(frameLength);
    RmSerialFrame::Decoded candidateDecoded;
    if (!RmSerialFrame::decodeExact(candidate, &candidateDecoded, error)) {
      m_buffer.remove(0, 1);
      return Result::InvalidFrame;
    }

    m_buffer.remove(0, frameLength);
    if (decoded) {
      *decoded = candidateDecoded;
    }
    return Result::FrameReady;
  }
  return Result::NeedMoreData;
}

void RmSerialStreamDecoder::clear() { m_buffer.clear(); }

} // namespace RM
