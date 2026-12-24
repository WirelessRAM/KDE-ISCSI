// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include "iscsitypes.h"

#include <QAbstractListModel>

namespace KIscsi
{

/**
 * The "Discovered targets" list (Windows: Targets tab).
 *
 * Holds every target found by discovery, and marks the ones that currently
 * have a live session as connected.
 */
class TargetsModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Role {
        TargetNameRole = Qt::UserRole + 1,
        PortalRole,
        ConnectedRole,
    };
    Q_ENUM(Role)

    explicit TargetsModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /// Add newly discovered targets. Targets already in the list are kept once.
    void addTargets(const QList<NodeRef> &targets);
    /// Remove one target (after the helper deleted its record).
    void removeTarget(const NodeRef &node);
    /// Update the "connected" marks from the current session list.
    void setSessions(const QList<SessionInfo> &sessions);

    NodeRef targetAt(int row) const;

private:
    struct Entry {
        NodeRef node;
        bool connected = false;
    };
    QList<Entry> m_entries;
    QList<SessionInfo> m_sessions;
};

} // namespace KIscsi
