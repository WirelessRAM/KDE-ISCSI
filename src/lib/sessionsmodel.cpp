// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "sessionsmodel.h"

#include <KFormat>
#include <KLocalizedString>

namespace KIscsi
{

QString SessionsModel::stateText(const QString &kernelState)
{
    if (kernelState == QLatin1String("LOGGED_IN")) {
        return i18nc("@info:status iSCSI session", "Connected");
    }
    if (kernelState == QLatin1String("FAILED")) {
        // The kernel keeps retrying until the recovery timeout runs out.
        return i18nc("@info:status iSCSI session", "Connection lost, reconnecting…");
    }
    if (kernelState == QLatin1String("FREE")) {
        return i18nc("@info:status iSCSI session", "Disconnecting…");
    }
    return i18nc("@info:status iSCSI session", "Unknown state");
}

namespace
{
QString diskText(const LunInfo &lun)
{
    const QString size = KFormat().formatByteSize(double(lun.sizeBytes));
    const QString product = QString(lun.vendor + QLatin1Char(' ') + lun.model).trimmed();
    if (product.isEmpty()) {
        return i18nc("@info LUN number, device path, size", "LUN %1: %2, %3", lun.lun, lun.devicePath(), size);
    }
    return i18nc("@info LUN number, device path, size, vendor and model", "LUN %1: %2, %3 (%4)", lun.lun, lun.devicePath(), size, product);
}
} // namespace

SessionsModel::SessionsModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int SessionsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_sessions.size());
}

QVariant SessionsModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const SessionInfo &session = m_sessions.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case TargetNameRole:
        return session.node.target;
    case PortalRole:
        return session.node.portal();
    case StateRole:
        return stateText(session.state);
    case DisksRole: {
        QStringList disks;
        for (const LunInfo &lun : session.luns) {
            disks.append(diskText(lun));
        }
        return disks;
    }
    case DevicePathsRole: {
        QStringList paths;
        for (const LunInfo &lun : session.luns) {
            paths.append(lun.devicePath());
        }
        return paths;
    }
    }
    return {};
}

QHash<int, QByteArray> SessionsModel::roleNames() const
{
    return {
        {TargetNameRole, "targetName"},
        {PortalRole, "portal"},
        {StateRole, "status"}, // not "state": that name is taken by every QML Item
        {DisksRole, "disks"},
        {DevicePathsRole, "devicePaths"},
    };
}

void SessionsModel::setSessions(const QList<SessionInfo> &sessions)
{
    // Sessions change rarely and the list is short: a full reset keeps this simple.
    beginResetModel();
    m_sessions = sessions;
    endResetModel();
}

SessionInfo SessionsModel::sessionAt(int row) const
{
    return (row >= 0 && row < m_sessions.size()) ? m_sessions.at(row) : SessionInfo{};
}

} // namespace KIscsi
