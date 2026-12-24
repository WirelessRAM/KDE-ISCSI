// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "kiscsihelper.h"

#include "nodeoperations.h"
#include "sysfssessions.h"

#include <KAuth/HelperSupport>

#include <QSet>

using namespace Qt::StringLiterals;
using namespace KIscsi;

namespace
{

/// True if @p args has exactly these keys, no more and no fewer.
bool hasExactKeys(const QVariantMap &args, const QStringList &keys)
{
    return args.size() == keys.size() && QSet<QString>(keys.cbegin(), keys.cend()) == QSet<QString>(args.keyBegin(), args.keyEnd());
}

KAuth::ActionReply malformed()
{
    KAuth::ActionReply reply = KAuth::ActionReply::HelperErrorReply();
    reply.setErrorDescription(u"Malformed request"_s);
    return reply;
}

} // namespace

KAuth::ActionReply KIscsiHelper::manage(const QVariantMap &args)
{
    const QString operation = args.value(u"operation"_s).toString();
    const QString iscsiadm = NodeOperations::findIscsiadm();
    NodeOperations::Result result;

    if (operation == u"discover") {
        if (!hasExactKeys(args, {u"operation"_s, u"host"_s, u"port"_s}) || args.value(u"port"_s).typeId() != QMetaType::Int) {
            return malformed();
        }
        result = NodeOperations::discover(args.value(u"host"_s).toString(), args.value(u"port"_s).toInt(), iscsiadm);
    } else {
        // The other three take one saved-record reference. Values are checked in NodeOperations.
        if (!hasExactKeys(args, {u"operation"_s, u"target"_s, u"address"_s, u"port"_s, u"tpgt"_s, u"iface"_s})) {
            return malformed();
        }
        const NodeRef node = NodeRef::fromVariantMap(args);
        if (operation == u"connect") {
            result = NodeOperations::connectNode(node, iscsiadm);
        } else if (operation == u"disconnect") {
            result = NodeOperations::disconnectNode(node, iscsiadm);
        } else if (operation == u"forget") {
            result = NodeOperations::forgetNode(node, iscsiadm, SysfsSessionReader());
        } else {
            return malformed();
        }
    }

    // Outcomes (including iscsiadm failures) travel as data so the page can explain them.
    KAuth::ActionReply reply = KAuth::ActionReply::SuccessReply();
    reply.setData(result.toVariantMap());
    return reply;
}

KAuth::ActionReply KIscsiHelper::readinitiatorname(const QVariantMap &args)
{
    if (!args.isEmpty()) {
        return malformed();
    }
    // Reads one fixed file and returns one validated value; nothing else.
    KAuth::ActionReply reply = KAuth::ActionReply::SuccessReply();
    reply.addData(u"initiatorName"_s, NodeOperations::readInitiatorName());
    return reply;
}

KAUTH_HELPER_MAIN("org.kde.kiscsi.helper", KIscsiHelper)

#include "moc_kiscsihelper.cpp"
