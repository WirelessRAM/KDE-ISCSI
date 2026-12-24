// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include <QList>
#include <QMetaType>
#include <QString>
#include <QVariantMap>

namespace KIscsi
{

/**
 * Identifies one open-iscsi node record: a target reached through one portal.
 * This is the unit that discovery returns, that Login/Logout take, and that
 * the KAuth helper modifies.
 */
struct NodeRef {
    QString target; ///< Target name. Usually an IQN, but not always (seen live on TrueNAS).
    QString address; ///< Portal IP literal (IPv4 or IPv6, no brackets).
    int port = 3260;
    int tpgt = 1; ///< Target portal group tag.
    QString iface = QStringLiteral("default");

    /// "addr:port" with IPv6 wrapped in brackets, as shown to users and as iscsiadm expects.
    QString portal() const;

    /// Serialization used for KAuth action arguments.
    QVariantMap toVariantMap() const;
    static NodeRef fromVariantMap(const QVariantMap &map);

    bool operator==(const NodeRef &other) const = default;
};

/// One logical unit (disk) exposed by a logged-in session.
struct LunInfo {
    int lun = 0;
    QString device; ///< Kernel block device name, e.g. "sda".
    quint64 sizeBytes = 0;
    QString vendor;
    QString model;

    /// UDisks2 / Solid UDI of the whole-disk block device.
    QString udi() const;
    QString devicePath() const;

    bool operator==(const LunInfo &other) const = default;
};

/// A live iSCSI session (one logged-in node).
struct SessionInfo {
    QString id; ///< Kernel session name, e.g. "session2".
    NodeRef node;
    QString state; ///< Kernel session state, e.g. "LOGGED_IN", "FAILED", "FREE".
    QList<LunInfo> luns;

    bool isLoggedIn() const
    {
        return state == QLatin1String("LOGGED_IN");
    }

    bool operator==(const SessionInfo &other) const = default;
};

} // namespace KIscsi

Q_DECLARE_METATYPE(KIscsi::NodeRef)
