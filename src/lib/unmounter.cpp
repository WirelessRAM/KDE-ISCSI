// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "unmounter.h"

#include <Solid/StorageAccess>

#include <QTimer>

namespace KIscsi
{

void Unmounter::unmount(const QStringList &udis)
{
    m_pending = udis;
    m_stillMounted.clear();
    // Start from the event loop, so finished() never fires before the caller has returned.
    QTimer::singleShot(0, this, &Unmounter::next);
}

void Unmounter::next()
{
    while (!m_pending.isEmpty()) {
        m_current = Solid::Device(m_pending.takeFirst());
        auto *access = m_current.as<Solid::StorageAccess>();
        if (!access || !access->isAccessible()) {
            continue; // gone or already unmounted meanwhile
        }
        m_currentMountPoint = access->filePath();
        connect(access, &Solid::StorageAccess::teardownDone, this, &Unmounter::onTeardownDone, Qt::SingleShotConnection);
        access->teardown();
        return; // continues in onTeardownDone()
    }
    m_current = Solid::Device();
    Q_EMIT finished(m_stillMounted);
}

void Unmounter::onTeardownDone(Solid::ErrorType error, const QVariant &errorData, const QString &udi)
{
    Q_UNUSED(errorData)
    Q_UNUSED(udi)
    if (error != Solid::NoError) {
        m_stillMounted.append(m_currentMountPoint);
    }
    next();
}

} // namespace KIscsi
