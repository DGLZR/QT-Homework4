#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QByteArray>
#include <QString>
#include <QVariantMap>

namespace Protocol {

constexpr quint16 DefaultPort = 6029;
constexpr quint16 kDefaultPort = DefaultPort;
constexpr int MaxPacketSize = 64 * 1024;

// A packet is exactly one compact JSON object followed by '\n'.
// parsePacket accepts an optional final newline so both buffered lines and
// buildPacket output can be validated directly.
bool parsePacket(const QByteArray &packet, QVariantMap &out, QString *error = nullptr);
QByteArray buildPacket(const QVariantMap &packet);

QVariantMap makeLogin(const QString &username);
QVariantMap makeWelcome(const QStringList &userlist);
QVariantMap makeUsers(const QStringList &userlist);
QVariantMap makeMessage(const QString &sender, const QString &text);
QVariantMap makePrivate(const QString &sender, const QString &recipient,
                        const QString &text);
QVariantMap makeError(const QString &text);
QVariantMap makeGoodbye();

} // namespace Protocol

// Compatibility alias shared with the client and server.
namespace Packet = Protocol;

#endif // PROTOCOL_H
