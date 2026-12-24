// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include "iscsitypes.h"

#include <QAbstractListModel>

namespace KIscsi
{

/**
 * The "Connected targets" list (Windows: Targets tab status + Volumes and Devices).
 *
 * One row per live session, with a short description of each disk it provides.
 */
class SessionsModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        TargetNameRole = Qt::UserRole + 1,
        PortalRole,
        StateRole, ///< Translated, e.g. "Connected" or "Reconnecting…".
        DisksRole, ///< QStringList, e.g. "LUN 0: /dev/sda, 2 TiB (TrueNAS iSCSI Disk)".
        DevicePathsRole, ///< QStringList of whole-disk paths, e.g. "/dev/sda".
    };
    Q_ENUM(Role)

    explicit SessionsModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// The kernel's session state ("LOGGED_IN", …) in words, e.g. "Connected".
    static QString stateText(const QString &kernelState);

    void setSessions(const QList<SessionInfo> &sessions);
    SessionInfo sessionAt(int row) const;

private:
    QList<SessionInfo> m_sessions;
};

} // namespace KIscsi
