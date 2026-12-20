#include "RmSerialTransport.h"

namespace RM {

RmSerialTransport::RmSerialTransport(QObject *parent) : QObject(parent) {
  connect(&m_port, &QSerialPort::readyRead, this,
          &RmSerialTransport::onReadyRead);
  connect(&m_port, &QSerialPort::errorOccurred, this,
          &RmSerialTransport::onSerialError);
}

bool RmSerialTransport::openPort(const QString &portName, qint32 baudRate,
                                 QString *error) {
  if (error) {
    error->clear();
  }
  closePort();
  m_port.setPortName(portName);
  m_port.setBaudRate(baudRate);
  m_port.setDataBits(QSerialPort::Data8);
  m_port.setStopBits(QSerialPort::OneStop);
  m_port.setParity(QSerialPort::NoParity);
  m_port.setFlowControl(QSerialPort::NoFlowControl);
  if (!m_port.open(QIODevice::ReadWrite)) {
    if (error) {
      *error = m_port.errorString();
    }
    return false;
  }
  m_decoder.clear();
  m_sequence = 0;
  return true;
}

void RmSerialTransport::closePort() {
  if (m_port.isOpen()) {
    m_port.close();
  }
  m_decoder.clear();
}

bool RmSerialTransport::isOpen() const { return m_port.isOpen(); }

QString RmSerialTransport::portName() const { return m_port.portName(); }

bool RmSerialTransport::sendFrame(quint16 commandId, const QByteArray &data,
                                  QString *error) {
  if (!m_port.isOpen()) {
    if (error) {
      *error = QStringLiteral("serial port is not open");
    }
    return false;
  }

  const quint8 sequence = m_sequence;
  const QByteArray frame =
      RmSerialFrame::encode(commandId, sequence, data, error);
  if (frame.isEmpty()) {
    return false;
  }
  const qint64 written = m_port.write(frame);
  if (written != frame.size()) {
    if (error) {
      *error = QStringLiteral("serial write queued %1 of %2 bytes")
                   .arg(written)
                   .arg(frame.size());
    }
    return false;
  }
  m_port.flush();
  ++m_sequence;
  return true;
}

void RmSerialTransport::onReadyRead() { processInput(); }

void RmSerialTransport::processInput() {
  const QByteArray bytes = m_port.readAll();
  if (bytes.isEmpty()) {
    return;
  }

  bool firstPush = true;
  while (true) {
    RmSerialFrame::Decoded decoded;
    QString error;
    const auto result =
        m_decoder.push(firstPush ? bytes : QByteArray{}, &decoded, &error);
    firstPush = false;
    if (result == RmSerialStreamDecoder::Result::NeedMoreData) {
      break;
    }
    if (result == RmSerialStreamDecoder::Result::InvalidFrame) {
      emit transportError(error);
      continue;
    }
    emit frameReceived(decoded.commandId, decoded.sequence, decoded.data);
  }
}

void RmSerialTransport::onSerialError(QSerialPort::SerialPortError error) {
  if (error == QSerialPort::NoError) {
    return;
  }
  emit transportError(m_port.errorString());
}

} // namespace RM
