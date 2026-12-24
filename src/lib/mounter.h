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
 * Mounts volumes one after another through Solid, exactly like clicking a
 * device in Dolphin's Devices panel: UDisks picks the folder (usually
 * /run/media/<user>/<label>) and asks for a password if needed.
 *
 * Used by "Open in Dolphin". The counterpart of Unmounter.
 */
class Mounter : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    /// Mount the volumes with these Solid ids. finished() follows, also for an empty list.
    void mount(const QStringList &udis);

Q_SIGNALS:
    /// Where the volumes are now mounted, and the first error text if any failed.
    void finished(const QStringList &mountPoints, const QString &firstError);

private:
    void next();
    void onSetupDone(Solid::ErrorType error, const QVariant &errorData, const QString &udi);

    QStringList m_pending;
    QStringList m_mountPoints;
    QString m_firstError;
    Solid::Device m_current; ///< Kept alive while its mount runs.
};

} // namespace KIscsi
