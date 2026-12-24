// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "systemstate.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace KIscsi;

/// Read-only checks about this computer, run against fake folders.
class SystemStateTest : public QObject
{
    Q_OBJECT

private:
    static void touch(const QString &path)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }

private Q_SLOTS:
    void blockDeviceFamilyFindsEverythingOnTheDisk()
    {
        // Fake /sys: disk sdb with two partitions; sdb2 is encrypted (dm-0), which holds an LVM volume (dm-1).
        QTemporaryDir sys;
        const QString block = sys.filePath(u"class/block/"_s);
        touch(block + u"sdb/sdb1/partition"_s);
        touch(block + u"sdb/sdb2/partition"_s);
        QDir().mkpath(block + u"sdb/queue"_s); // not a partition: no "partition" file
        QDir().mkpath(block + u"sdb2/holders/dm-0"_s); // in real /sys, sdb2 is also listed here
        QDir().mkpath(block + u"dm-0/holders/dm-1"_s);
        QDir().mkpath(block + u"dm-1/holders/dm-0"_s); // a loop must not hang the walk
        // Another disk's devices are not part of this one.
        touch(block + u"sdc/sdc1/partition"_s);

        QStringList family = SystemState::blockDeviceFamily(u"sdb"_s, sys.path());
        family.sort();
        QCOMPARE(family, QStringList({u"dm-0"_s, u"dm-1"_s, u"sdb"_s, u"sdb1"_s, u"sdb2"_s}));

        // A disk that is not there is just itself.
        QCOMPARE(SystemState::blockDeviceFamily(u"sdz"_s, sys.path()), QStringList({u"sdz"_s}));
    }

    void iscsiSupportNeedsIscsiadm()
    {
        QTemporaryDir root;
        const QString iscsiadm = root.filePath(u"sbin/iscsiadm"_s);

        // Not installed: System Settings hides the page.
        QVERIFY(!SystemState::iscsiSupportInstalled(iscsiadm));

        // Present but not runnable: still hidden.
        touch(iscsiadm);
        QVERIFY(!SystemState::iscsiSupportInstalled(iscsiadm));

        // Installed: the page is shown.
        QVERIFY(QFile::setPermissions(iscsiadm, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(SystemState::iscsiSupportInstalled(iscsiadm));
    }
};

QTEST_GUILESS_MAIN(SystemStateTest)

#include "systemstatetest.moc"
