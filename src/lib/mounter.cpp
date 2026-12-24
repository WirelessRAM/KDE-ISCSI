// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "mounter.h"

#include <Solid/StorageAccess>

#include <QTimer>

namespace KIscsi
{

namespace
{
/// How long to wait before looking again for the folder of a just-mounted volume.
constexpr int MountPointRetryMs = 500;
} // namespace

void Mounter::mount(const QStringList &udis)
{
    m_pending = udis;
    m_mountPoints.clear();
    m_firstError.clear();
    // Start from the event loop, so finished() never fires before the caller has returned.
    QTimer::singleShot(0, this, &Mounter::next);
}

void Mounter::next()
{
    while (!m_pending.isEmpty()) {
        m_current = Solid::Device(m_pending.takeFirst());
        auto *access = m_current.as<Solid::StorageAccess>();
        if (!access) {
            continue; // gone meanwhile
        }
        if (access->isAccessible()) {
            m_mountPoints.append(access->filePath()); // already mounted meanwhile
            continue;
        }
        connect(access, &Solid::StorageAccess::setupDone, this, &Mounter::onSetupDone, Qt::SingleShotConnection);
        access->setup();
        return; // continues in onSetupDone()
    }
    m_current = Solid::Device();
    Q_EMIT finished(m_mountPoints, m_firstError);
}

void Mounter::onSetupDone(Solid::ErrorType error, const QVariant &errorData, const QString &udi)
{
    Q_UNUSED(udi)
    if (error != Solid::NoError) {
        if (m_firstError.isEmpty()) {
            // Solid's own message, e.g. "wrong file system type"; empty if the user cancelled.
            m_firstError = errorData.toString();
        }
        next();
        return;
    }
    // Mounted. Solid may learn the folder a moment after reporting success, so look again shortly if needed.
    const auto *access = m_current.as<Solid::StorageAccess>();
    if (access && !access->filePath().isEmpty()) {
        m_mountPoints.append(access->filePath());
        next();
        return;
    }
    QTimer::singleShot(MountPointRetryMs, this, [this]() {
        const auto *access = m_current.as<Solid::StorageAccess>();
        if (access && !access->filePath().isEmpty()) {
            m_mountPoints.append(access->filePath());
        }
        next();
    });
}

} // namespace KIscsi
