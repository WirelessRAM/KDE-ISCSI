// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include <Solid/Device>
#include <Solid/SolidNamespace>

#include <QObject>
#include <QStringList>
#include <QVariant>

namespace KIscsi
{

/**
 * Unmounts volumes one after another through Solid, exactly like Eject in
 * Dolphin: pending changes are written to the disk first, and UDisks asks for
 * a password if the volume was mounted by another user (for example from
 * /etc/fstab).
 *
 * Used by "Disconnect Anyway": it tries to unmount everything first, then the
 * page disconnects whether or not that worked.
 */
class Unmounter : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    /// Unmount the volumes with these Solid ids. finished() follows, also for an empty list.
    void unmount(const QStringList &udis);

Q_SIGNALS:
    /// Every volume was tried; these mount points are still mounted (busy, refused or cancelled).
    void finished(const QStringList &stillMounted);

private:
    void next();
    void onTeardownDone(Solid::ErrorType error, const QVariant &errorData, const QString &udi);

    QStringList m_pending;
    QStringList m_stillMounted;
    Solid::Device m_current; ///< Kept alive while its unmount runs.
    QString m_currentMountPoint;
};

} // namespace KIscsi
