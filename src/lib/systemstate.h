// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

/**
 * Small read-only questions about this computer, answered without any
 * administrator rights.
 */
namespace KIscsi::SystemState
{

/**
 * The kernel names of a disk and of everything built on it: its partitions,
 * and devices stacked on top such as encrypted volumes and LVM volumes
 * ("sdb" -> "sdb", "sdb1", "dm-0", ...). Read from /sys, no password needed.
 * @p sysRoot is for tests.
 */
QStringList blockDeviceFamily(const QString &device, const QString &sysRoot = QStringLiteral("/sys"));

/// A mounted volume: Solid's id for it (used to unmount it) and where it is mounted.
struct MountedVolume {
    QString udi;
    QString mountPoint;
};

/// The mounted volumes on a disk, including its partitions and encrypted or LVM volumes.
QList<MountedVolume> mountedVolumesOf(const QString &device);

/**
 * The file systems on a disk that Dolphin could open, mounted or not
 * (mountPoint is empty if not mounted). Encrypted volumes that are still
 * locked are not included: unlocking them needs a passphrase prompt that
 * this page does not have; Dolphin can unlock them.
 */
QList<MountedVolume> fileSystemsOf(const QString &device);

/**
 * Where a disk (or anything on it: partitions, encrypted volumes, LVM) is
 * mounted. @p device is the kernel name, e.g. "sdb". Empty if nothing is mounted.
 *
 * Uses Solid, KDE's device library, which Dolphin uses too, so "mounted"
 * means the same here as there. Used to stop the user disconnecting a disk
 * that is in use, which could lose data.
 */
QStringList mountPointsOf(const QString &device);

/**
 * Whether Solid can see this computer's volumes at all. If it can't (for
 * example the UDisks service is not running), mountPointsOf() would wrongly
 * report "nothing mounted", so the page must not trust it.
 */
bool canCheckMounts();

/**
 * Whether this computer has the open-iscsi tools (iscsiadm), which is all the
 * page and its helper need. System Settings hides the page when this is false
 * (see KCMIscsiData).
 *
 * Only looks for the file; it does not start any service. @p iscsiadmPath is
 * for tests; by default the usual system locations are checked.
 */
bool iscsiSupportInstalled(const QString &iscsiadmPath = QString());

} // namespace KIscsi::SystemState
