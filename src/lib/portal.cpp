// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "portal.h"

#include "nodevalidation.h"

#include <KLocalizedString>

#include <QHostAddress>

using namespace Qt::StringLiterals;

namespace KIscsi
{

namespace
{

bool parsePort(const QString &text, int *port)
{
    bool ok = false;
    const int value = text.toInt(&ok);
    if (!ok || value < 1 || value > 65535) {
        return false;
    }
    *port = value;
    return true;
}

} // namespace

bool parsePortal(const QString &rawText, PortalInput *result, QString *error)
{
    const QString text = rawText.trimmed();
    PortalInput parsed;

    if (text.isEmpty()) {
        *error = i18nc("@info", "Enter the IP address or name of the storage server.");
        return false;
    }

    if (text.startsWith(u'[')) {
        // "[IPv6]" or "[IPv6]:port"
        const int close = text.indexOf(u']');
        if (close < 0) {
            *error = i18nc("@info", "The address is missing a closing bracket “]”.");
            return false;
        }
        parsed.host = text.mid(1, close - 1);
        const QString rest = text.mid(close + 1);
        if (!rest.isEmpty() && (!rest.startsWith(u':') || !parsePort(rest.mid(1), &parsed.port))) {
            *error = i18nc("@info", "The port must be a number from 1 to 65535.");
            return false;
        }
        if (QHostAddress(parsed.host).protocol() != QAbstractSocket::IPv6Protocol) {
            *error = i18nc("@info", "“%1” is not a valid IPv6 address.", parsed.host);
            return false;
        }
    } else if (text.count(u':') > 1) {
        // Bare IPv6 without brackets: no port possible.
        parsed.host = text;
        if (QHostAddress(parsed.host).protocol() != QAbstractSocket::IPv6Protocol) {
            *error = i18nc("@info", "“%1” is not a valid IPv6 address.", parsed.host);
            return false;
        }
    } else {
        // IPv4 or DNS name, optionally ":port".
        const int colon = text.indexOf(u':');
        parsed.host = colon < 0 ? text : text.left(colon);
        if (colon >= 0 && !parsePort(text.mid(colon + 1), &parsed.port)) {
            *error = i18nc("@info", "The port must be a number from 1 to 65535.");
            return false;
        }
        if (!Validation::isValidHost(parsed.host)) {
            *error = i18nc("@info", "“%1” is not a valid address or server name.", parsed.host);
            return false;
        }
    }

    *result = parsed;
    return true;
}

} // namespace KIscsi
