#include "protocol.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

namespace Protocol {

bool parsePacket(const QByteArray &packet, QVariantMap &out, QString *error)
{
    out.clear();
    if (error)
        error->clear();
    const auto fail = [error](const QString &reason) {
        if (error)
            *error = reason;
        return false;
    };

    if (packet.isEmpty())
        return fail(QStringLiteral("数据包为空"));
    if (packet.size() > MaxPacketSize)
        return fail(QStringLiteral("数据包超过 64KB"));

    QByteArray json = packet;
    if (json.endsWith('\n'))
        json.chop(1);
    if (json.isEmpty())
        return fail(QStringLiteral("数据包没有 JSON 内容"));
    if (json.contains('\n'))
        return fail(QStringLiteral("一次只能解析一个 JSON 行"));

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return fail(QStringLiteral("JSON 语法错误：%1").arg(parseError.errorString()));
    if (!document.isObject())
        return fail(QStringLiteral("JSON 顶层必须是对象"));

    const QJsonObject object = document.object();
    const QJsonValue typeValue = object.value(QLatin1String("type"));
    if (!typeValue.isString() || typeValue.toString().isEmpty())
        return fail(QStringLiteral("type 必须是非空字符串"));

    out = object.toVariantMap();
    return true;
}

QByteArray buildPacket(const QVariantMap &packet)
{
    const QJsonObject object = QJsonObject::fromVariantMap(packet);
    return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

QVariantMap makeLogin(const QString &username)
{
    return {{QStringLiteral("type"), QStringLiteral("login")},
            {QStringLiteral("username"), username}};
}

QVariantMap makeWelcome(const QStringList &userlist)
{
    return {{QStringLiteral("type"), QStringLiteral("welcome")},
            {QStringLiteral("userlist"), userlist}};
}

QVariantMap makeUsers(const QStringList &userlist)
{
    return {{QStringLiteral("type"), QStringLiteral("users")},
            {QStringLiteral("userlist"), userlist}};
}

QVariantMap makeMessage(const QString &sender, const QString &text)
{
    return {{QStringLiteral("type"), QStringLiteral("message")},
            {QStringLiteral("sender"), sender},
            {QStringLiteral("text"), text}};
}

QVariantMap makePrivate(const QString &sender, const QString &recipient,
                        const QString &text)
{
    return {{QStringLiteral("type"), QStringLiteral("private")},
            {QStringLiteral("sender"), sender},
            {QStringLiteral("recipient"), recipient},
            {QStringLiteral("text"), text}};
}

QVariantMap makeError(const QString &text)
{
    return {{QStringLiteral("type"), QStringLiteral("error")},
            {QStringLiteral("text"), text}};
}

QVariantMap makeGoodbye()
{
    return {{QStringLiteral("type"), QStringLiteral("goodbye")}};
}

} // namespace Protocol
