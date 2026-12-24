// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include "iscsitypes.h"

#include <QList>
#include <QString>

namespace KIscsi
{

/**
 * Reads live iSCSI sessions and their disks from sysfs.
 *
 * Every attribute used here is world-readable, so this works without any
 * privileges (unlike `iscsiadm -m session`, which needs root to read the
 * CHAP attributes). Credentials (username/password files) are never read.
 *
 * The root is configurable so tests can point it at a fake tree.
 */
class SysfsSessionReader
{
public:
    explicit SysfsSessionReader(const QString &sysfsRoot = QStringLiteral("/sys"));

    QList<SessionInfo> sessions() const;

    /// True if a session for this target and portal exists in any state other than FREE.
    bool hasActiveSession(const NodeRef &node) const;

private:
    QString readAttribute(const QString &path) const;
    QList<LunInfo> readLuns(const QString &sessionDir) const;

    QString m_root;
};

} // namespace KIscsi
