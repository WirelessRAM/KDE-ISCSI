// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include <KAuth/ActionReply>

#include <QObject>
#include <QVariantMap>

/**
 * KAuth helper, runs as root. One action changes things,
 * org.kde.kiscsi.helper.manage, so
 * the user is asked for the administrator password once (polkit remembers it
 * for a few minutes) rather than once per step. See PLAN.md section 3a.
 *
 * Requests, by "operation" (no other keys are accepted):
 *   discover    {operation, host, port}
 *   connect     {operation, target, address, port, tpgt, iface}
 *   disconnect  {operation, target, address, port, tpgt, iface}
 *   forget      {operation, target, address, port, tpgt, iface}
 *
 * The work itself is in src/common/nodeoperations.cpp. The reply always
 * carries NodeOperations::Result as data; a malformed request is refused.
 *
 * A second, read-only action, org.kde.kiscsi.helper.readinitiatorname, needs
 * no password: it only returns this computer's initiator name, which the
 * page shows so the user can copy it into the server's access rules.
 *
 * Slot names must match the last component of the action ID.
 */
class KIscsiHelper : public QObject
{
    Q_OBJECT

public Q_SLOTS:
    KAuth::ActionReply manage(const QVariantMap &args);
    /// org.kde.kiscsi.helper.readinitiatorname: no arguments, no password. Returns {"initiatorName": ...}.
    KAuth::ActionReply readinitiatorname(const QVariantMap &args);
};
