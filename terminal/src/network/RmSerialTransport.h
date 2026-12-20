#pragma once

#include "RmSerialFrame.h"

#include <QObject>
#include <QSerialPort>

namespace RM {

class RmSerialTransport : public QObject {
  Q_OBJECT

public:
  explicit RmSerialTransport(QObject *parent = nullptr);

  bool openPort(const QString &portName, qint32 baudRate = 921600,
                QString *error = nullptr);
  void closePort();
  bool isOpen() const;
  QString portName() const;

  bool sendFrame(quint16 commandId, const QByteArray &data,
                 QString *error = nullptr);

signals:
  void frameReceived(quint16 commandId, quint8 sequence,
                     const QByteArray &data);
  void transportError(const QString &error);

private slots:
  void onReadyRead();
  void onSerialError(QSerialPort::SerialPortError error);

private:
  void processInput();

  QSerialPort m_port;
  RmSerialStreamDecoder m_decoder;
  quint8 m_sequence = 0;
};

} // namespace RM
