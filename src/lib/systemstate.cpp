// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "systemstate.h"

#include "nodeoperations.h"

#include <QDir>

#include <QFileInfo>
#include <algorithm>

#include <Solid/Block>
#include <Solid/Device>
#include <Solid/StorageAccess>
#include <Solid/StorageVolume>

using namespace Qt::StringLiterals;

namespace KIscsi::SystemState
{

namespace
{
/// A disk never has this many partitions and stacked devices; stops a runaway walk.
constexpr qsizetype MaxFamilySize = 256;
} // namespace

QStringList blockDeviceFamily(const QString &device, const QString &sysRoot)
{
    // Walk down from the disk: partitions are folders under the disk that have a
    // "partition" file; stacked devices are listed in each device's "holders" folder.
    const QString blockDir = sysRoot + u"/class/block/"_s;
    QStringList family = {device};
    for (qsizetype i = 0; i < family.size() && family.size() < MaxFamilySize; ++i) {
        const QString base = blockDir + family.at(i);
        QStringList children = QDir(base + u"/holders"_s).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::System);
        const QStringList subdirs = QDir(base).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &sub : subdirs) {
            if (QFileInfo::exists(base + u'/' + sub + u"/partition"_s)) {
                children.append(sub);
            }
        }
        for (const QString &child : std::as_const(children)) {
            if (!family.contains(child)) { // guards against loops
                family.append(child);
            }
        }
    }
    return family;
}

QList<MountedVolume> mountedVolumesOf(const QString &device)
{
    const QStringList family = blockDeviceFamily(device);
    QList<MountedVolume> mounted;
    // Every mountable thing Solid knows about; keep the mounted ones that belong to this disk.
    const auto volumes = Solid::Device::listFromType(Solid::DeviceInterface::StorageAccess);
    for (const Solid::Device &volume : volumes) {
        const auto *block = volume.as<Solid::Block>();
        const auto *access = volume.as<Solid::StorageAccess>();
        if (!block || !access || !access->isAccessible() || access->filePath().isEmpty()) {
            continue;
        }
        // Block::device() is a path such as "/dev/sdb1" or "/dev/dm-0".
        if (family.contains(QFileInfo(block->device()).fileName())) {
            mounted.append({volume.udi(), access->filePath()});
        }
    }
    return mounted;
}

QList<MountedVolume> fileSystemsOf(const QString &device)
{
    const QStringList family = blockDeviceFamily(device);
    QList<MountedVolume> fileSystems;
    const auto volumes = Solid::Device::listFromType(Solid::DeviceInterface::StorageVolume);
    for (const Solid::Device &volume : volumes) {
        const auto *block = volume.as<Solid::Block>();
        const auto *storage = volume.as<Solid::StorageVolume>();
        const auto *access = volume.as<Solid::StorageAccess>();
        // Only real file systems. Not filtered on isIgnored(): Solid sets that for volumes mounted
        // outside the usual user folders (e.g. /mnt/... from /etc/fstab), which must still open.
        if (!block || !storage || !access || storage->usage() != Solid::StorageVolume::FileSystem) {
            continue;
        }
        if (family.contains(QFileInfo(block->device()).fileName())) {
            fileSystems.append({volume.udi(), access->isAccessible() ? access->filePath() : QString()});
        }
    }
    return fileSystems;
}

QStringList mountPointsOf(const QString &device)
{
    QStringList mountPoints;
    const auto mounted = mountedVolumesOf(device);
    for (const MountedVolume &volume : mounted) {
        mountPoints.append(volume.mountPoint);
    }
    return mountPoints;
}

bool canCheckMounts()
{
    // Any running system has at least one mounted volume that Solid knows
    // about (usually "/"). None at all means Solid can't see anything.
    const auto volumes = Solid::Device::listFromType(Solid::DeviceInterface::StorageAccess);
    return std::any_of(volumes.cbegin(), volumes.cend(), [](const Solid::Device &volume) {
        const auto *access = volume.as<Solid::StorageAccess>();
        return access && access->isAccessible();
    });
}

bool iscsiSupportInstalled(const QString &iscsiadmPath)
{
    // iscsiadm comes with open-iscsi (Debian, Ubuntu, Arch, openSUSE) or
    // iscsi-initiator-utils (Fedora, RHEL).
    const QString iscsiadm = iscsiadmPath.isEmpty() ? NodeOperations::findIscsiadm() : iscsiadmPath;
    return !iscsiadm.isEmpty() && QFileInfo(iscsiadm).isExecutable();
}

} // namespace KIscsi::SystemState
