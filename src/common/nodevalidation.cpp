// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "nodevalidation.h"

#include <QAbstractSocket>
#include <QHostAddress>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace KIscsi::Validation
{

namespace
{
void setError(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
}

bool isAsciiAlnum(QChar c)
{
    const char16_t u = c.unicode();
    return (u >= u'a' && u <= u'z') || (u >= u'A' && u <= u'Z') || (u >= u'0' && u <= u'9');
}
} // namespace

bool isValidTargetName(const QString &name, QString *error)
{
    if (name.isEmpty()) {
        setError(error, u"Target name is empty"_s);
        return false;
    }
    // Every allowed character is ASCII, so length in QChars == length in bytes.
    if (name.size() > MaxTargetNameBytes) {
        setError(error, u"Target name is longer than 223 bytes"_s);
        return false;
    }
    if (name.front() == u'-') {
        setError(error, u"Target name must not start with '-'"_s);
        return false;
    }
    for (const QChar c : name) {
        if (!isAsciiAlnum(c) && c != u'.' && c != u':' && c != u'-' && c != u'_') {
            setError(error, u"Target name contains a character that is not allowed"_s);
            return false;
        }
    }
    return true;
}

bool isValidIpLiteral(const QString &address, QString *error)
{
    if (address.isEmpty() || address.size() > 45 /* longest IPv6 text form */) {
        setError(error, u"Portal address is empty or too long"_s);
        return false;
    }
    // QHostAddress also accepts some odd forms (e.g. scope IDs "%eth0");
    // allow only hex digits, '.', and ':' before handing it over.
    for (const QChar c : address) {
        const char16_t u = c.unicode();
        const bool hex = (u >= u'0' && u <= u'9') || (u >= u'a' && u <= u'f') || (u >= u'A' && u <= u'F');
        if (!hex && c != u'.' && c != u':') {
            setError(error, u"Portal address must be an IP address"_s);
            return false;
        }
    }
    QHostAddress parsed;
    if (!parsed.setAddress(address)) {
        setError(error, u"Portal address is not a valid IP address"_s);
        return false;
    }
    const auto protocol = parsed.protocol();
    if (protocol != QAbstractSocket::IPv4Protocol && protocol != QAbstractSocket::IPv6Protocol) {
        setError(error, u"Portal address is not a valid IP address"_s);
        return false;
    }
    return true;
}

bool isValidHostName(const QString &name, QString *error)
{
    // Each label starts and ends with a letter or digit, so no name can start with '-'.
    // \A and \z (not ^ and $): '$' would also accept a newline at the end.
    static const QRegularExpression pattern(
        u"\\A(?=.{1,253}\\z)[A-Za-z0-9]([A-Za-z0-9-]{0,61}[A-Za-z0-9])?(\\.[A-Za-z0-9]([A-Za-z0-9-]{0,61}[A-Za-z0-9])?)*\\z"_s);
    if (!pattern.match(name).hasMatch()) {
        setError(error, u"Server name is not a valid DNS name"_s);
        return false;
    }
    return true;
}

bool isValidHost(const QString &host, QString *error)
{
    return isValidIpLiteral(host, nullptr) || isValidHostName(host, error);
}

bool isValidIfaceName(const QString &iface, QString *error)
{
    if (iface.isEmpty() || iface.size() > MaxIfaceNameLength || iface.front() == u'-') {
        setError(error, u"Interface name is invalid"_s);
        return false;
    }
    for (const QChar c : iface) {
        if (!isAsciiAlnum(c) && c != u'.' && c != u'-' && c != u'_') {
            setError(error, u"Interface name contains a character that is not allowed"_s);
            return false;
        }
    }
    return true;
}

bool isValidNode(const NodeRef &node, QString *error)
{
    if (!isValidTargetName(node.target, error) || !isValidIpLiteral(node.address, error) || !isValidIfaceName(node.iface, error)) {
        return false;
    }
    if (node.port < 1 || node.port > 65535) {
        setError(error, u"Port must be between 1 and 65535"_s);
        return false;
    }
    if (node.tpgt < 0 || node.tpgt > 65535) {
        setError(error, u"Portal group tag must be between 0 and 65535"_s);
        return false;
    }
    return true;
}

} // namespace KIscsi::Validation
