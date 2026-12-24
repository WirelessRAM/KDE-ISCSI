// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "iscsitypes.h"

using namespace Qt::StringLiterals;

namespace KIscsi
{

QString NodeRef::portal() const
{
    const QString host = address.contains(u':') ? u'[' + address + u']' : address;
    return host + u':' + QString::number(port);
}

QVariantMap NodeRef::toVariantMap() const
{
    return {
        {u"target"_s, target},
        {u"address"_s, address},
        {u"port"_s, port},
        {u"tpgt"_s, tpgt},
        {u"iface"_s, iface},
    };
}

NodeRef NodeRef::fromVariantMap(const QVariantMap &map)
{
    // Missing or wrongly typed values become invalid (empty / -1) and are
    // rejected later by validateNode(); never guess a default here.
    NodeRef node;
    node.target = map.value(u"target"_s).toString();
    node.address = map.value(u"address"_s).toString();
    bool ok = false;
    node.port = map.value(u"port"_s).toInt(&ok);
    if (!ok) {
        node.port = -1;
    }
    node.tpgt = map.value(u"tpgt"_s).toInt(&ok);
    if (!ok) {
        node.tpgt = -1;
    }
    node.iface = map.value(u"iface"_s).toString();
    return node;
}

QString LunInfo::udi() const
{
    return u"/org/freedesktop/UDisks2/block_devices/"_s + device;
}

QString LunInfo::devicePath() const
{
    return u"/dev/"_s + device;
}

} // namespace KIscsi
