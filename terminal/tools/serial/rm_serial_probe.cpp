#include "network/RmSerialFrame.h"
#include "network/RmSerialTransport.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QElapsedTimer>
#include <QSerialPortInfo>
#include <QSet>
#include <QTimer>

#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>

namespace {

QString hex(const QByteArray &data) {
  return QString::fromLatin1(data.toHex(' '));
}

struct ProbeStats {
  QElapsedTimer elapsed;
  quint64 txAttempts = 0;
  quint64 txFrames = 0;
  quint64 txBytes = 0;
  quint64 rx0310 = 0;
  quint64 rx0311 = 0;
  quint64 rxOther = 0;
  quint64 rxFrames = 0;
  quint64 rxBytes = 0;
  quint64 transportErrors = 0;
  quint64 sequenceGaps = 0;
  quint64 duplicateSequences = 0;
  QSet<quint16> receivedCommandIds;
  bool hasLastSequence = false;
  quint8 lastSequence = 0;

  void noteRx(quint16 commandId, quint8 sequence, int byteCount) {
    ++rxFrames;
    rxBytes += static_cast<quint64>(byteCount);
    receivedCommandIds.insert(commandId);
    if (commandId == RM::RmSerialFrame::RobotToTerminal) {
      ++rx0310;
      if (hasLastSequence) {
        const quint8 delta = static_cast<quint8>(sequence - lastSequence);
        if (delta == 0) {
          ++duplicateSequences;
        } else if (delta > 1) {
          sequenceGaps += static_cast<quint64>(delta - 1);
        }
      }
      hasLastSequence = true;
      lastSequence = sequence;
    } else if (commandId == RM::RmSerialFrame::TerminalToRobot) {
      ++rx0311;
    } else {
      ++rxOther;
    }
  }
};

bool expectFrame(quint16 commandId, quint8 sequence, const QByteArray &data,
                 const QByteArray &expectedHex, QString *error) {
  QString encodeError;
  const QByteArray encoded =
      RM::RmSerialFrame::encode(commandId, sequence, data, &encodeError);
  const QByteArray expected = QByteArray::fromHex(expectedHex);
  if (!encodeError.isEmpty() || encoded != expected) {
    *error = QStringLiteral("golden encode mismatch for cmd=0x%1: %2")
                 .arg(commandId, 4, 16, QLatin1Char('0'))
                 .arg(encodeError.isEmpty() ? hex(encoded) : encodeError);
    return false;
  }

  RM::RmSerialFrame::Decoded decoded;
  QString decodeError;
  if (!RM::RmSerialFrame::decodeExact(encoded, &decoded, &decodeError) ||
      decoded.commandId != commandId || decoded.sequence != sequence ||
      decoded.data != data) {
    *error = QStringLiteral("golden decode mismatch for cmd=0x%1: %2")
                 .arg(commandId, 4, 16, QLatin1Char('0'))
                 .arg(decodeError);
    return false;
  }
  return true;
}

bool runSelfTest(QString *error) {
  if (!expectFrame(RM::RmSerialFrame::TerminalToRobot, 0,
                   QByteArray::fromHex("010203"),
                   "a50300005411030102038b49", error)) {
    return false;
  }
  if (!expectFrame(RM::RmSerialFrame::RobotToTerminal, 5,
                   QByteArray::fromHex("1020"),
                   "a50200052a1003102069a4", error)) {
    return false;
  }

  QString lengthError;
  if (RM::RmSerialFrame::encode(RM::RmSerialFrame::TerminalToRobot, 0,
                                QByteArray(60, 'T'), &lengthError)
          .isEmpty() ||
      !RM::RmSerialFrame::encode(RM::RmSerialFrame::TerminalToRobot, 0,
                                 QByteArray(61, 'T'), &lengthError)
           .isEmpty() ||
      RM::RmSerialFrame::encode(RM::RmSerialFrame::RobotToTerminal, 0,
                                QByteArray(300, 'R'), &lengthError)
          .isEmpty() ||
      !RM::RmSerialFrame::encode(RM::RmSerialFrame::RobotToTerminal, 0,
                                 QByteArray(301, 'R'), &lengthError)
           .isEmpty()) {
    *error = QStringLiteral("60/61 or 300/301 byte boundary validation failed");
    return false;
  }

  const QByteArray splitFrame = RM::RmSerialFrame::encode(
      RM::RmSerialFrame::RobotToTerminal, 7, QByteArray("stream"));
  RM::RmSerialStreamDecoder decoder;
  RM::RmSerialFrame::Decoded decoded;
  QString streamError;
  for (int i = 0; i < splitFrame.size(); ++i) {
    const auto result =
        decoder.push(splitFrame.mid(i, 1), &decoded, &streamError);
    if (i + 1 < splitFrame.size() &&
        result != RM::RmSerialStreamDecoder::Result::NeedMoreData) {
      *error = QStringLiteral("split-frame decoder reported a frame too early");
      return false;
    }
    if (i + 1 == splitFrame.size() &&
        result != RM::RmSerialStreamDecoder::Result::FrameReady) {
      *error = QStringLiteral("split-frame decoder did not finish the frame");
      return false;
    }
  }

  RM::RmSerialStreamDecoder noisyDecoder;
  const QByteArray noisyInput = QByteArray::fromHex("00a4ff") + splitFrame;
  const auto noisyResult =
      noisyDecoder.push(noisyInput, &decoded, &streamError);
  if (noisyResult != RM::RmSerialStreamDecoder::Result::FrameReady ||
      decoded.commandId != RM::RmSerialFrame::RobotToTerminal ||
      decoded.sequence != 7 || decoded.data != QByteArray("stream")) {
    *error = QStringLiteral("noise-resynchronization validation failed");
    return false;
  }

  return true;
}

void printPorts() {
  const auto ports = QSerialPortInfo::availablePorts();
  if (ports.isEmpty()) {
    std::cout << "No serial ports found.\n";
    return;
  }
  for (const QSerialPortInfo &port : ports) {
    std::cout << port.portName().toStdString() << "  "
              << port.description().toStdString() << "  "
              << port.manufacturer().toStdString() << '\n';
  }
}

} // namespace

int main(int argc, char *argv[]) {
  qSetMessagePattern(QStringLiteral("%{message}"));
  QCoreApplication app(argc, argv);
  QCoreApplication::setApplicationName(QStringLiteral("rm_serial_probe"));

  QCommandLineParser parser;
  parser.setApplicationDescription(
      QStringLiteral("RoboMaster 2027 UART 0x0310/0x0311 probe"));
  parser.addHelpOption();
  QCommandLineOption listOption(QStringLiteral("list"),
                                QStringLiteral("List available serial ports."));
  QCommandLineOption selfTestOption(
      QStringLiteral("self-test"),
      QStringLiteral("Run golden-frame, boundary and stream self-tests."));
  QCommandLineOption portOption(QStringLiteral("port"),
                                QStringLiteral("Serial port name, e.g. COM5."),
                                QStringLiteral("port"));
  QCommandLineOption baudOption(
      QStringLiteral("baud"),
      QStringLiteral("Baud rate (default 921600 for the image-link UART)."),
      QStringLiteral("baud"), QStringLiteral("921600"));
  QCommandLineOption sendOption(
      QStringLiteral("send-hex"),
      QStringLiteral("Payload bytes to send as command 0x0311."),
      QStringLiteral("hex"));
  QCommandLineOption repeatOption(
      QStringLiteral("repeat"), QStringLiteral("Number of sends (default 1)."),
      QStringLiteral("count"), QStringLiteral("1"));
  QCommandLineOption hzOption(
      QStringLiteral("hz"),
      QStringLiteral("Send frequency, capped at the official 75 Hz."),
      QStringLiteral("hz"), QStringLiteral("75"));
  QCommandLineOption listenOption(
      QStringLiteral("listen-ms"),
      QStringLiteral("How long to receive 0x0310 after sending."),
      QStringLiteral("ms"), QStringLiteral("5000"));
  QCommandLineOption requireRxOption(
      QStringLiteral("require-rx"),
      QStringLiteral("Exit with code 2 unless any valid frame arrives."));
  QCommandLineOption requireCommandOption(
      QStringLiteral("require-cmd"),
      QStringLiteral("Exit with code 2 unless this command id arrives (hex)."),
      QStringLiteral("cmd"));
  parser.addOptions({listOption, selfTestOption, portOption, baudOption,
                     sendOption, repeatOption, hzOption, listenOption,
                     requireRxOption, requireCommandOption});
  parser.process(app);

  if (parser.isSet(selfTestOption)) {
    QString error;
    if (!runSelfTest(&error)) {
      std::cerr << "SELF-TEST FAIL: " << error.toStdString() << '\n';
      return 1;
    }
    std::cout << "SELF-TEST PASS\n";
    return 0;
  }
  if (parser.isSet(listOption)) {
    printPorts();
    return 0;
  }
  if (!parser.isSet(portOption)) {
    parser.showHelp(2);
  }

  const bool requireCommand = parser.isSet(requireCommandOption);
  quint16 requiredCommandId = 0;
  if (requireCommand) {
    QString commandText = parser.value(requireCommandOption).trimmed();
    if (commandText.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive)) {
      commandText.remove(0, 2);
    }
    bool ok = false;
    requiredCommandId = commandText.toUShort(&ok, 16);
    if (!ok) {
      std::cerr << "Invalid --require-cmd value\n";
      return 2;
    }
  }

  RM::RmSerialTransport transport;
  ProbeStats stats;
  QObject::connect(
      &transport, &RM::RmSerialTransport::frameReceived, &app,
      [&stats](quint16 commandId, quint8 sequence, const QByteArray &data) {
        stats.noteRx(commandId, sequence, data.size());
        std::cout << "RX "
                  << QDateTime::currentDateTime()
                         .toString(QStringLiteral("HH:mm:ss.zzz"))
                         .toStdString()
                  << " cmd=0x" << std::hex << std::setw(4)
                  << std::setfill('0') << commandId << std::dec << " seq="
                  << int(sequence) << " bytes=" << data.size()
                  << " data=" << hex(data).toStdString() << '\n';
        std::cout.flush();
      });
  QObject::connect(
      &transport, &RM::RmSerialTransport::transportError, &app,
      [&stats](const QString &error) {
        ++stats.transportErrors;
        std::cerr << "SERIAL ERROR: " << error.toStdString() << '\n';
      });

  stats.elapsed.start();
  QString error;
  const qint32 baud = parser.value(baudOption).toInt();
  if (!transport.openPort(parser.value(portOption), baud, &error)) {
    std::cerr << "Open failed: " << error.toStdString() << '\n';
    return 1;
  }
  std::cout << "OPEN " << transport.portName().toStdString()
            << " baud=" << baud << " 8N1 no-flow\n";

  if (parser.isSet(sendOption)) {
    const QByteArray payload =
        QByteArray::fromHex(parser.value(sendOption).remove(' ').toLatin1());
    const int repeat = qMax(1, parser.value(repeatOption).toInt());
    const int hz = qBound(1, parser.value(hzOption).toInt(), 75);
    auto remaining = std::make_shared<int>(repeat);
    auto send = std::make_shared<std::function<void()>>();
    *send = [&transport, &app, &stats, payload, hz, send, remaining]() {
      ++stats.txAttempts;
      QString sendError;
      if (!transport.sendFrame(RM::RmSerialFrame::TerminalToRobot, payload,
                               &sendError)) {
        std::cerr << "TX failed: " << sendError.toStdString() << '\n';
        return;
      }
      ++stats.txFrames;
      stats.txBytes += static_cast<quint64>(payload.size());
      std::cout << "TX cmd=0x0311 bytes=" << payload.size()
                << " data=" << hex(payload).toStdString() << '\n';
      std::cout.flush();
      --(*remaining);
      if (*remaining <= 0) {
        return;
      }
      QTimer::singleShot(qMax(1, 1000 / hz), &app, *send);
    };
    QTimer::singleShot(0, &app, *send);
  }

  const int listenMs = qMax(1, parser.value(listenOption).toInt());
  QTimer::singleShot(listenMs, &app, &QCoreApplication::quit);
  const int eventLoopResult = app.exec();

  const qint64 elapsedMs = qMax<qint64>(1, stats.elapsed.elapsed());
  const double elapsedSec = static_cast<double>(elapsedMs) / 1000.0;
  std::cout << "SUMMARY elapsed_ms=" << elapsedMs
            << " tx_attempts=" << stats.txAttempts
            << " tx_frames=" << stats.txFrames
            << " tx_bytes=" << stats.txBytes
            << " tx_hz=" << std::fixed << std::setprecision(2)
            << static_cast<double>(stats.txFrames) / elapsedSec
            << " rx_frames=" << stats.rxFrames
            << " rx_0310=" << stats.rx0310
            << " rx_0311=" << stats.rx0311
            << " rx_other=" << stats.rxOther
            << " rx_bytes=" << stats.rxBytes
            << " rx_0310_hz=" << static_cast<double>(stats.rx0310) / elapsedSec
            << " sequence_gaps=" << stats.sequenceGaps
            << " duplicate_sequences=" << stats.duplicateSequences
            << " transport_errors=" << stats.transportErrors << '\n';
  std::cout.flush();

  if (eventLoopResult != 0) {
    return eventLoopResult;
  }
  if (parser.isSet(sendOption) && stats.txFrames == 0) {
    return 1;
  }
  if (parser.isSet(requireRxOption) && stats.rxFrames == 0) {
    std::cerr << "REQUIRE-RX FAIL: no valid frame received\n";
    return 2;
  }
  if (requireCommand && !stats.receivedCommandIds.contains(requiredCommandId)) {
    std::cerr << "REQUIRE-CMD FAIL: command 0x" << std::hex
              << std::setw(4) << std::setfill('0') << requiredCommandId
              << " was not received\n";
    return 2;
  }
  return 0;
}
