#include "protocol.h"

#include <QCoreApplication>
#include <QTest>
#include <QVarLengthArray>

using namespace Protocol;

class ProtocolTest : public QObject
{
    Q_OBJECT

private slots:
    void rejectsInvalidInput();
    void buildsCompactPacketWithNewline();
    void handlesFragmentationAndCoalescing();
    void roundTripsChineseAndSpecialCharacters();
    void carriesPrivateMessageFields();
    void enforcesMaximumPacketSize();
    void convenienceFactoriesHaveExpectedShape();
};

void ProtocolTest::rejectsInvalidInput()
{
    QVariantMap out;
    QVERIFY(!parsePacket(QByteArray(), out));
    QVERIFY(out.isEmpty());
    QVERIFY(!parsePacket(QByteArray("\n"), out));
    QVERIFY(!parsePacket(QByteArray("{"), out));
    QVERIFY(!parsePacket(QByteArray("[]"), out));
    QVERIFY(!parsePacket(QByteArray("{}"), out));
    QVERIFY(!parsePacket(QByteArray("{\"type\":7}"), out));
    QVERIFY(!parsePacket(QByteArray("{\"type\":\"\"}"), out));
    QVERIFY(!parsePacket(QByteArray("{\"type\":\"login\"}\n{\"type\":\"goodbye\"}\n"), out));
    QVERIFY(!parsePacket(QByteArray("{\"type\":\"goodbye\"}\n\n"), out));
    QVERIFY(!parsePacket(QByteArray(MaxPacketSize + 1, 'x'), out));
}

void ProtocolTest::buildsCompactPacketWithNewline()
{
    const QByteArray wire = buildPacket({{QStringLiteral("type"), QStringLiteral("goodbye")}});
    QCOMPARE(wire, QByteArray("{\"type\":\"goodbye\"}\n"));
    QVERIFY(wire.endsWith('\n'));
    QCOMPARE(wire.count('\n'), 1);

    QVariantMap parsed;
    QVERIFY(parsePacket(wire, parsed));
    QCOMPARE(parsed.value(QStringLiteral("type")).toString(), QStringLiteral("goodbye"));
}

void ProtocolTest::handlesFragmentationAndCoalescing()
{
    const QByteArray first = buildPacket(makeMessage(QStringLiteral("甲"), QStringLiteral("第一条")));
    const QByteArray second = buildPacket(makeMessage(QStringLiteral("乙"), QStringLiteral("第二条")));
    const QByteArray third = buildPacket(makeGoodbye());
    const QByteArray stream = first + second + third;

    // Emulate a TCP buffer receiving one byte at a time (fragmentation).
    QByteArray buffered;
    QVarLengthArray<QVariantMap, 3> decoded;
    for (int i = 0; i < stream.size(); ++i) {
        buffered.append(stream.at(i));
        while (buffered.contains('\n')) {
            const int newline = buffered.indexOf('\n');
            const QByteArray line = buffered.left(newline + 1);
            buffered.remove(0, newline + 1);
            QVariantMap packet;
            QVERIFY(parsePacket(line, packet));
            decoded.append(packet);
        }
    }
    QVERIFY(buffered.isEmpty());
    QCOMPARE(decoded.size(), 3);
    QCOMPARE(decoded.at(0).value(QStringLiteral("text")).toString(), QStringLiteral("第一条"));
    QCOMPARE(decoded.at(1).value(QStringLiteral("sender")).toString(), QStringLiteral("乙"));
    QCOMPARE(decoded.at(2).value(QStringLiteral("type")).toString(), QStringLiteral("goodbye"));

    // Emulate many complete packets arriving in one readyRead (coalescing).
    buffered = stream;
    int packets = 0;
    while (buffered.contains('\n')) {
        const int newline = buffered.indexOf('\n');
        const QByteArray line = buffered.left(newline + 1);
        buffered.remove(0, newline + 1);
        QVariantMap packet;
        QVERIFY(parsePacket(line, packet));
        ++packets;
    }
    QCOMPARE(packets, 3);
    QVERIFY(buffered.isEmpty());
}

void ProtocolTest::roundTripsChineseAndSpecialCharacters()
{
    const QString text = QStringLiteral("中文、引号\" 反斜杠\\ 换行\n 制表\t 表情😀 %1")
                             .arg(QString(300, QLatin1Char('x')));
    QVariantMap parsed;
    QVERIFY(parsePacket(buildPacket(makeMessage(QStringLiteral("梁展榕"), text)), parsed));
    QCOMPARE(parsed.value(QStringLiteral("sender")).toString(), QStringLiteral("梁展榕"));
    QCOMPARE(parsed.value(QStringLiteral("text")).toString(), text);
}

void ProtocolTest::carriesPrivateMessageFields()
{
    const QByteArray wire = buildPacket(makePrivate(QStringLiteral("Alice"),
                                                    QStringLiteral("Bob"),
                                                    QStringLiteral("悄悄话")));
    QCOMPARE(wire.count('\n'), 1); // The embedded JSON newline must be escaped.
    QVariantMap parsed;
    QVERIFY(parsePacket(wire, parsed));
    QCOMPARE(parsed.value(QStringLiteral("type")).toString(), QStringLiteral("private"));
    QCOMPARE(parsed.value(QStringLiteral("sender")).toString(), QStringLiteral("Alice"));
    QCOMPARE(parsed.value(QStringLiteral("recipient")).toString(), QStringLiteral("Bob"));
    QCOMPARE(parsed.value(QStringLiteral("text")).toString(), QStringLiteral("悄悄话"));
}

void ProtocolTest::enforcesMaximumPacketSize()
{
    QVariantMap packet = makeMessage(QStringLiteral("A"), QString());
    const QByteArray empty = buildPacket(packet);
    const int overhead = empty.size();
    packet.insert(QStringLiteral("text"), QString(MaxPacketSize - overhead, QLatin1Char('m')));
    const QByteArray boundary = buildPacket(packet);
    QCOMPARE(boundary.size(), MaxPacketSize);
    QVariantMap parsed;
    QVERIFY(parsePacket(boundary, parsed));
    QCOMPARE(parsed.value(QStringLiteral("text")).toString().size(), MaxPacketSize - overhead);

    packet.insert(QStringLiteral("text"), QString(MaxPacketSize - overhead + 1, QLatin1Char('m')));
    QVERIFY(!parsePacket(buildPacket(packet), parsed));
}

void ProtocolTest::convenienceFactoriesHaveExpectedShape()
{
    QCOMPARE(makeLogin(QStringLiteral(" alice ")).value(QStringLiteral("username")).toString(),
             QStringLiteral(" alice "));
    QCOMPARE(makeWelcome({QStringLiteral("A")}).value(QStringLiteral("userlist")).toStringList(),
             QStringList{QStringLiteral("A")});
    QCOMPARE(makeUsers({QStringLiteral("A")}).value(QStringLiteral("type")).toString(),
             QStringLiteral("users"));
    QCOMPARE(makeMessage(QStringLiteral("A"), QStringLiteral("B")).value(QStringLiteral("text")).toString(),
             QStringLiteral("B"));
    QCOMPARE(makePrivate(QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C"))
                 .value(QStringLiteral("recipient")).toString(), QStringLiteral("B"));
    QCOMPARE(makeError(QStringLiteral("oops")).value(QStringLiteral("text")).toString(),
             QStringLiteral("oops"));
    QCOMPARE(makeGoodbye().value(QStringLiteral("type")).toString(), QStringLiteral("goodbye"));
}

QTEST_GUILESS_MAIN(ProtocolTest)
#include "protocol_test.moc"
