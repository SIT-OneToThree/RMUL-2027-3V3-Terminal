#pragma once

#include <QByteArray>
#include <QString>

namespace RM {

class RmSerialFrame {
public:
  static constexpr quint8 SOF = 0xA5;
  static constexpr quint16 RobotToTerminal = 0x0310;
  static constexpr quint16 TerminalToRobot = 0x0311;
  static constexpr int MaxRobotToTerminalPayload = 300;
  static constexpr int MaxTerminalToRobotPayload = 60;
  static constexpr int HeaderBytes = 7;
  static constexpr int TailBytes = 2;

  struct Decoded {
    quint16 commandId = 0;
    quint8 sequence = 0;
    QByteArray data;
  };

  static QByteArray encode(quint16 commandId, quint8 sequence,
                           const QByteArray &data, QString *error = nullptr);
  static bool decodeExact(const QByteArray &frame, Decoded *decoded,
                          QString *error = nullptr);
  static bool validateLength(quint16 commandId, int length,
                             QString *error = nullptr);
};

class RmSerialStreamDecoder {
public:
  enum class Result { NeedMoreData, FrameReady, InvalidFrame };

  Result push(const QByteArray &bytes, RmSerialFrame::Decoded *decoded,
              QString *error = nullptr);
  void clear();
  int bufferedBytes() const { return m_buffer.size(); }

private:
  QByteArray m_buffer;
};

} // namespace RM
