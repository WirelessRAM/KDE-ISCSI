// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "sysfssessions.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace KIscsi;

/**
 * Builds a small fake /sys tree with the same layout as a real Fedora 45
 * machine (checked live in Phase 0) and reads it back.
 */
class SysfsTest : public QObject
{
    Q_OBJECT

private:
    static void writeFile(const QString &path, const QByteArray &content)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content + '\n');
    }

    /// One session ("session2") with one disk ("sda", LUN 0, 2 TiB).
    static void buildFakeSysfs(const QString &root, const QByteArray &state)
    {
        const QString session = root + u"/class/iscsi_session/session2"_s;
        writeFile(session + u"/state"_s, state);
        writeFile(session + u"/targetname"_s, "iqn.2005-10.org.example:disk1");
        writeFile(session + u"/tpgt"_s, "1");
        writeFile(session + u"/ifacename"_s, "default");
        // These exist on real systems but must never be read by our code.
        writeFile(session + u"/username"_s, "secret-user");
        writeFile(session + u"/password"_s, "secret-password");

        const QString conn = root + u"/class/iscsi_connection/connection2:0"_s;
        writeFile(conn + u"/persistent_address"_s, "10.0.0.11");
        writeFile(conn + u"/persistent_port"_s, "3260");

        const QString lun = session + u"/device/target12:0:0/12:0:0:0"_s;
        writeFile(lun + u"/vendor"_s, "TrueNAS ");
        writeFile(lun + u"/model"_s, "iSCSI Disk      ");
        QDir().mkpath(lun + u"/block/sda"_s);
        writeFile(root + u"/class/block/sda/size"_s, "4294967296"); // sectors of 512 bytes = 2 TiB
    }

private Q_SLOTS:
    void readsSessionAndDisk()
    {
        QTemporaryDir root;
        buildFakeSysfs(root.path(), "LOGGED_IN");

        const auto sessions = SysfsSessionReader(root.path()).sessions();
        QCOMPARE(sessions.size(), 1);
        const SessionInfo &s = sessions.first();
        QCOMPARE(s.id, u"session2"_s);
        QCOMPARE(s.state, u"LOGGED_IN"_s);
        QVERIFY(s.isLoggedIn());
        QCOMPARE(s.node.target, u"iqn.2005-10.org.example:disk1"_s);
        QCOMPARE(s.node.address, u"10.0.0.11"_s);
        QCOMPARE(s.node.port, 3260);
        QCOMPARE(s.node.tpgt, 1);

        QCOMPARE(s.luns.size(), 1);
        const LunInfo &lun = s.luns.first();
        QCOMPARE(lun.lun, 0);
        QCOMPARE(lun.device, u"sda"_s);
        QCOMPARE(lun.devicePath(), u"/dev/sda"_s);
        QCOMPARE(lun.udi(), u"/org/freedesktop/UDisks2/block_devices/sda"_s);
        QCOMPARE(lun.sizeBytes, quint64(2199023255552));
        QCOMPARE(lun.vendor, u"TrueNAS"_s); // padding trimmed
        QCOMPARE(lun.model, u"iSCSI Disk"_s);
    }

    void activeSessionCheck()
    {
        QTemporaryDir root;
        buildFakeSysfs(root.path(), "FAILED"); // reconnecting still counts as active
        const SysfsSessionReader reader(root.path());

        QVERIFY(reader.hasActiveSession({u"iqn.2005-10.org.example:disk1"_s, u"10.0.0.11"_s, 3260, 1, u"default"_s}));
        QVERIFY(!reader.hasActiveSession({u"iqn.2005-10.org.example:other"_s, u"10.0.0.11"_s, 3260, 1, u"default"_s}));
        QVERIFY(!reader.hasActiveSession({u"iqn.2005-10.org.example:disk1"_s, u"10.0.0.99"_s, 3260, 1, u"default"_s}));
    }

    void noIscsiAtAll()
    {
        QTemporaryDir root; // empty: iscsi kernel modules not loaded
        QVERIFY(SysfsSessionReader(root.path()).sessions().isEmpty());
    }
};

QTEST_GUILESS_MAIN(SysfsTest)

#include "sysfstest.moc"
