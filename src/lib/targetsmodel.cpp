// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "targetsmodel.h"

#include <algorithm>

namespace KIscsi
{

namespace
{
/// A session belongs to a target if name and portal match (tpgt/iface may differ in sysfs).
bool sessionMatches(const SessionInfo &session, const NodeRef &node)
{
    return session.node.target == node.target && session.node.address == node.address && session.node.port == node.port;
}
} // namespace

TargetsModel::TargetsModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int TargetsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_entries.size());
}

QVariant TargetsModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const Entry &entry = m_entries.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case TargetNameRole:
        return entry.node.target;
    case PortalRole:
        return entry.node.portal();
    case ConnectedRole:
        return entry.connected;
    }
    return {};
}

QHash<int, QByteArray> TargetsModel::roleNames() const
{
    return {
        {TargetNameRole, "targetName"},
        {PortalRole, "portal"},
        {ConnectedRole, "connected"},
    };
}

void TargetsModel::addTargets(const QList<NodeRef> &targets)
{
    for (const NodeRef &node : targets) {
        const bool known = std::any_of(m_entries.cbegin(), m_entries.cend(), [&node](const Entry &e) {
            return e.node == node;
        });
        if (known) {
            continue;
        }
        const bool connected = std::any_of(m_sessions.cbegin(), m_sessions.cend(), [&node](const SessionInfo &s) {
            return sessionMatches(s, node);
        });
        beginInsertRows({}, int(m_entries.size()), int(m_entries.size()));
        m_entries.append({node, connected});
        endInsertRows();
    }
}

void TargetsModel::removeTarget(const NodeRef &node)
{
    for (int row = 0; row < m_entries.size(); ++row) {
        if (m_entries.at(row).node == node) {
            beginRemoveRows({}, row, row);
            m_entries.removeAt(row);
            endRemoveRows();
            return;
        }
    }
}

void TargetsModel::setSessions(const QList<SessionInfo> &sessions)
{
    m_sessions = sessions;
    for (int row = 0; row < m_entries.size(); ++row) {
        Entry &entry = m_entries[row];
        const bool connected = std::any_of(sessions.cbegin(), sessions.cend(), [&entry](const SessionInfo &s) {
            return sessionMatches(s, entry.node) && s.isLoggedIn();
        });
        if (connected != entry.connected) {
            entry.connected = connected;
            const QModelIndex changed = index(row);
            Q_EMIT dataChanged(changed, changed, {ConnectedRole});
        }
    }
}

NodeRef TargetsModel::targetAt(int row) const
{
    return (row >= 0 && row < m_entries.size()) ? m_entries.at(row).node : NodeRef{};
}

} // namespace KIscsi
