#include "network/RmSerialFrame.h"

#include <QtTest>

namespace {

quint16 readLe16(const QByteArray &bytes, int offset) {
  return static_cast<quint16>(
      static_cast<quint8>(bytes.at(offset)) |
      (static_cast<quint16>(static_cast<quint8>(bytes.at(offset + 1))) << 8));
}

} // namespace

class TestRmSerialFrame : public QObject {
  Q_OBJECT

private slots:
  void encodesAndDecodes0311Boundary() {
    const QByteArray payload(60, '\x5a');
    QString error;
    const QByteArray frame =
        RM::RmSerialFrame::encode(RM::RmSerialFrame::TerminalToRobot, 7,
                                  payload, &error);
    QVERIFY2(!frame.isEmpty(), qPrintable(error));
    QCOMPARE(frame.size(), 69);
    QCOMPARE(static_cast<quint8>(frame.at(0)), RM::RmSerialFrame::SOF);
    QCOMPARE(readLe16(frame, 1), quint16(60));
    QCOMPARE(static_cast<quint8>(frame.at(3)), quint8(7));
    QCOMPARE(readLe16(frame, 5), RM::RmSerialFrame::TerminalToRobot);

    RM::RmSerialFrame::Decoded decoded;
    QVERIFY2(RM::RmSerialFrame::decodeExact(frame, &decoded, &error),
             qPrintable(error));
    QCOMPARE(decoded.commandId, RM::RmSerialFrame::TerminalToRobot);
    QCOMPARE(decoded.sequence, quint8(7));
    QCOMPARE(decoded.data, payload);
  }

  void matchesOfficialGoldenFrameBytes() {
    const QByteArray terminal =
        RM::RmSerialFrame::encode(RM::RmSerialFrame::TerminalToRobot, 0,
                                  QByteArray::fromHex("010203"));
    QCOMPARE(terminal.toHex(' '),
             QByteArray("a5 03 00 00 54 11 03 01 02 03 8b 49"));

    const QByteArray robot =
        RM::RmSerialFrame::encode(RM::RmSerialFrame::RobotToTerminal, 5,
                                  QByteArray::fromHex("1020"));
    QCOMPARE(robot.toHex(' '),
             QByteArray("a5 02 00 05 2a 10 03 10 20 69 a4"));
  }

  void rejectsPayloadBeyondOfficialLimits() {
    QString error;
    QVERIFY(RM::RmSerialFrame::encode(
                RM::RmSerialFrame::TerminalToRobot, 0, QByteArray(61, 'x'),
                &error)
                .isEmpty());
    QVERIFY(error.contains(QStringLiteral("60")));

    QVERIFY(RM::RmSerialFrame::encode(
                RM::RmSerialFrame::RobotToTerminal, 0, QByteArray(301, 'x'),
                &error)
                .isEmpty());
    QVERIFY(error.contains(QStringLiteral("300")));
  }

  void streamDecoderHandlesByteByByteAndStickyFrames() {
    const QByteArray robotPayload(300, 'r');
    const QByteArray terminalPayload(60, 't');
    const QByteArray robotFrame = RM::RmSerialFrame::encode(
        RM::RmSerialFrame::RobotToTerminal, 11, robotPayload);
    const QByteArray terminalFrame = RM::RmSerialFrame::encode(
        RM::RmSerialFrame::TerminalToRobot, 12, terminalPayload);
    QVERIFY(!robotFrame.isEmpty());
    QVERIFY(!terminalFrame.isEmpty());

    RM::RmSerialStreamDecoder decoder;
    QList<RM::RmSerialFrame::Decoded> frames;
    for (char byte : robotFrame) {
      RM::RmSerialFrame::Decoded decoded;
      const auto result = decoder.push(QByteArray(1, byte), &decoded);
      QVERIFY(result == RM::RmSerialStreamDecoder::Result::NeedMoreData ||
              result == RM::RmSerialStreamDecoder::Result::FrameReady);
      if (result == RM::RmSerialStreamDecoder::Result::FrameReady) {
        frames.append(decoded);
      }
    }
    QCOMPARE(frames.size(), 1);
    QCOMPARE(frames.first().commandId, RM::RmSerialFrame::RobotToTerminal);
    QCOMPARE(frames.first().data.size(), 300);

    decoder.clear();
    QByteArray merged;
    merged.append('\x11');
    merged.append(robotFrame);
    merged.append(terminalFrame);
    RM::RmSerialFrame::Decoded decoded;
    QCOMPARE(decoder.push(merged, &decoded),
             RM::RmSerialStreamDecoder::Result::FrameReady);
    QCOMPARE(decoded.commandId, RM::RmSerialFrame::RobotToTerminal);
    QCOMPARE(decoder.push({}, &decoded),
             RM::RmSerialStreamDecoder::Result::FrameReady);
    QCOMPARE(decoded.commandId, RM::RmSerialFrame::TerminalToRobot);
    QCOMPARE(decoded.data, terminalPayload);
  }

  void detectsHeaderAndPayloadCorruption() {
    const QByteArray frame = RM::RmSerialFrame::encode(
        RM::RmSerialFrame::TerminalToRobot, 1, QByteArray("hello"));
    QVERIFY(!frame.isEmpty());

    QByteArray badHeader = frame;
    badHeader[4] = static_cast<char>(badHeader.at(4) ^ 0x01);
    RM::RmSerialFrame::Decoded decoded;
    QVERIFY(!RM::RmSerialFrame::decodeExact(badHeader, &decoded));

    QByteArray badPayload = frame;
    badPayload[7] = static_cast<char>(badPayload.at(7) ^ 0x01);
    QVERIFY(!RM::RmSerialFrame::decodeExact(badPayload, &decoded));
  }
};

QTEST_APPLESS_MAIN(TestRmSerialFrame)
#include "test_rm_serial_frame.moc"
