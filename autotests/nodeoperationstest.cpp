// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "nodeoperations.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace KIscsi;
using NodeOperations::Problem;

/**
 * Tests what the root helper would run, using a fake "iscsiadm" script that
 * records each call and answers with an exit code chosen by the test.
 * Nothing here needs root or touches the system.
 */
class NodeOperationsTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString m_fake;

    /// One line per iscsiadm call, its arguments joined by spaces.
    QStringList calls() const
    {
        QFile log(m_dir.filePath(u"calls.log"_s));
        if (!log.open(QIODevice::ReadOnly)) {
            return {};
        }
        return QString::fromUtf8(log.readAll()).split(u'\n', Qt::SkipEmptyParts);
    }

    void writeFile(const QString &name, const QByteArray &content)
    {
        QFile file(m_dir.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(content);
    }

    /// Exit codes for the 1st, 2nd, ... call. Calls beyond the list exit with 0.
    void setExitCodes(const QList<int> &codes)
    {
        QByteArray text;
        for (int code : codes) {
            text += QByteArray::number(code) + '\n';
        }
        writeFile(u"exitcodes"_s, text);
    }

    static NodeRef node()
    {
        return {u"iqn.2005-10.org.example:disk1"_s, u"10.0.0.11"_s, 3260, 1, u"default"_s};
    }

    /// The fixed start of every command about node(): "-m node -T ... -p ... -I default".
    static QString selector()
    {
        return u"-m node -T iqn.2005-10.org.example:disk1 -p 10.0.0.11:3260 -I default"_s;
    }

private Q_SLOTS:
    void init()
    {
        QVERIFY(m_dir.isValid());
        for (const char *name : {"calls.log", "count", "exitcodes", "stdout"}) {
            QFile::remove(m_dir.filePath(QString::fromLatin1(name)));
        }
        setExitCodes({});

        // The helper clears the environment (no PATH), so the script uses shell builtins only.
        m_fake = m_dir.filePath(u"iscsiadm"_s);
        writeFile(u"iscsiadm"_s,
                  "#!/bin/sh\n"
                  "dir=${0%/*}\n"
                  "printf '%s\\n' \"$*\" >> \"$dir/calls.log\"\n"
                  // Count the calls, and pick this call's exit code from line N of "exitcodes".
                  "n=0; [ -f \"$dir/count\" ] && read n < \"$dir/count\"\n"
                  "n=$((n + 1)); printf '%s\\n' \"$n\" > \"$dir/count\"\n"
                  "code=0; i=0\n"
                  "while read line; do i=$((i + 1)); [ \"$i\" -eq \"$n\" ] && code=$line; done < \"$dir/exitcodes\"\n"
                  // Print "stdout" if the test wrote one (discovery output).
                  "[ -f \"$dir/stdout\" ] && while IFS= read -r l; do printf '%s\\n' \"$l\"; done < \"$dir/stdout\"\n"
                  "exit $code\n");
        QVERIFY(QFile::setPermissions(m_fake, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    }

    // ---- Exact commands ---------------------------------------------------------

    void discoverySavesNothing()
    {
        QCOMPARE(NodeOperations::discoverArguments(u"10.0.0.11"_s, 3260).join(u' '),
                 u"-m discoverydb -t sendtargets -p 10.0.0.11:3260 -o nonpersistent --discover"_s);
        QVERIFY(NodeOperations::discoverArguments(u"fd00::5"_s, 3260).contains(u"[fd00::5]:3260"_s));
        QVERIFY(NodeOperations::discoverArguments(u"nas.example.lan"_s, 3261).contains(u"nas.example.lan:3261"_s));
    }

    void nodeCommands()
    {
        QCOMPARE(NodeOperations::loginArguments(node()).join(u' '), selector() + u" --login"_s);
        QCOMPARE(NodeOperations::logoutArguments(node()).join(u' '), selector() + u" --logout"_s);
        QCOMPARE(NodeOperations::startupArguments(node(), true).join(u' '), selector() + u" -o update -n node.startup -v automatic"_s);
        QCOMPARE(NodeOperations::startupArguments(node(), false).join(u' '), selector() + u" -o update -n node.startup -v manual"_s);
        QCOMPARE(NodeOperations::deleteArguments(node()).join(u' '), selector() + u" -o delete"_s);

        NodeRef v6 = node();
        v6.address = u"fd00::5"_s;
        QVERIFY(NodeOperations::loginArguments(v6).contains(u"[fd00::5]:3260"_s));
    }

    // ---- Connect ----------------------------------------------------------------

    void connectNewTarget()
    {
        setExitCodes({NodeOperations::ExitCode::NoRecords}); // no saved record yet
        QVERIFY(NodeOperations::connectNode(node(), m_fake).ok());
        QCOMPARE(calls(),
                 QStringList({selector(), selector() + u" -o new"_s, selector() + u" --login"_s, selector() + u" -o update -n node.startup -v automatic"_s}));
    }

    void connectSavedTargetKeepsItsSettings()
    {
        // The record exists: "-o new" would overwrite it (and a saved CHAP password), so it is not run.
        QVERIFY(NodeOperations::connectNode(node(), m_fake).ok());
        QCOMPARE(calls(), QStringList({selector(), selector() + u" --login"_s, selector() + u" -o update -n node.startup -v automatic"_s}));
    }

    void connectWhenAlreadyConnected()
    {
        setExitCodes({0, NodeOperations::ExitCode::SessionExists});
        QVERIFY(NodeOperations::connectNode(node(), m_fake).ok());
    }

    void failedLoginToNewTargetLeavesNoRecord()
    {
        setExitCodes({NodeOperations::ExitCode::NoRecords, 0, 24 /* wrong password */});
        const auto result = NodeOperations::connectNode(node(), m_fake);
        QCOMPARE(result.problem, Problem::ExitCode);
        QCOMPARE(result.exitCode, 24);
        // The record it created is deleted again, and startup is never set to automatic.
        QCOMPARE(calls().last(), selector() + u" -o delete"_s);
        QVERIFY(!calls().join(u'\n').contains(u"automatic"_s));
    }

    void failedLoginToSavedTargetChangesNothing()
    {
        setExitCodes({0, 8 /* timed out */});
        QCOMPARE(NodeOperations::connectNode(node(), m_fake).exitCode, 8);
        QCOMPARE(calls(), QStringList({selector(), selector() + u" --login"_s}));
    }

    // ---- Disconnect and forget ------------------------------------------------------

    void disconnectStopsStartupConnection()
    {
        QVERIFY(NodeOperations::disconnectNode(node(), m_fake).ok());
        QCOMPARE(calls(), QStringList({selector() + u" --logout"_s, selector() + u" -o update -n node.startup -v manual"_s}));
    }

    void disconnectWhenAlreadyGone()
    {
        setExitCodes({NodeOperations::ExitCode::NoRecords, NodeOperations::ExitCode::NoRecords});
        QVERIFY(NodeOperations::disconnectNode(node(), m_fake).ok());
    }

    void failedLogoutLeavesStartupAlone()
    {
        setExitCodes({10 /* logout failed */});
        QCOMPARE(NodeOperations::disconnectNode(node(), m_fake).exitCode, 10);
        QCOMPARE(calls().size(), 1);
    }

    void forgetRefusedWhileConnected()
    {
        // Fake sysfs with a live session for node().
        QTemporaryDir sys;
        auto write = [](const QString &path, const QByteArray &content) {
            QDir().mkpath(QFileInfo(path).absolutePath());
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(content);
        };
        write(sys.filePath(u"class/iscsi_session/session1/state"_s), "LOGGED_IN");
        write(sys.filePath(u"class/iscsi_session/session1/targetname"_s), "iqn.2005-10.org.example:disk1");
        write(sys.filePath(u"class/iscsi_connection/connection1:0/persistent_address"_s), "10.0.0.11");
        write(sys.filePath(u"class/iscsi_connection/connection1:0/persistent_port"_s), "3260");

        QCOMPARE(NodeOperations::forgetNode(node(), m_fake, SysfsSessionReader(sys.path())).problem, Problem::StillConnected);
        QVERIFY(calls().isEmpty());

        QTemporaryDir emptySys;
        QVERIFY(NodeOperations::forgetNode(node(), m_fake, SysfsSessionReader(emptySys.path())).ok());
        QCOMPARE(calls(), QStringList({selector() + u" -o delete"_s}));
    }

    // ---- Discovery --------------------------------------------------------------

    void discoverReadsTargets()
    {
        writeFile(u"stdout"_s,
                  "10.0.0.11:3260,1 iqn.2005-10.org.example:disk1\n"
                  "[fd00::5]:3260,1 iqn.2005-10.org.example:disk2\n");
        const auto result = NodeOperations::discover(u"nas.example.lan"_s, 3260, m_fake);
        QVERIFY(result.ok());
        QCOMPARE(result.found.size(), 2);
        QCOMPARE(result.found.at(0), node());
        QCOMPARE(result.found.at(1).address, u"fd00::5"_s);
    }

    void discoverWithNoTargets()
    {
        setExitCodes({NodeOperations::ExitCode::NoRecords}); // iscsiadm: "No portals found"
        const auto result = NodeOperations::discover(u"10.0.0.11"_s, 3260, m_fake);
        QVERIFY(result.ok());
        QVERIFY(result.found.isEmpty());
    }

    void discoveryOutputIsValidated()
    {
        // Whatever a (possibly hostile) server sends back, only clean lines get through.
        const QByteArray output =
            "10.0.0.11:3260,1 iqn.2005-10.org.example:disk1\r\n" // Windows line ending: fine
            "10.0.0.11:3260,1 iqn.2005-10.org.example:disk1\n" // duplicate: dropped
            "10.0.0.11:3260,1 --login\n" // option injection
            "10.0.0.11:3260,1 iqn.evil;reboot\n" // shell character
            "nas.example.lan:3260,1 iqn.2005-10.org.example:disk3\n" // hostname, not an IP
            "10.0.0.11:99999,1 iqn.2005-10.org.example:disk4\n" // bad port
            "10.0.0.11:3260,x iqn.2005-10.org.example:disk5\n" // bad group tag
            "[fd00::5:3260,1 iqn.2005-10.org.example:disk6\n" // missing bracket
            "iscsiadm: No portals found\n" // a message, not a target
            "\n";
        const auto found = NodeOperations::parseDiscoveryOutput(output);
        QCOMPARE(found, QList<NodeRef>({node()}));
    }

    void discoveryOutputIsCapped()
    {
        QByteArray output;
        for (int i = 0; i < NodeOperations::MaxFoundTargets + 10; ++i) {
            output += "10.0.0.11:3260,1 iqn.2005-10.org.example:disk" + QByteArray::number(i) + '\n';
        }
        QCOMPARE(NodeOperations::parseDiscoveryOutput(output).size(), NodeOperations::MaxFoundTargets);
    }

    // ---- Bad input never runs anything ----------------------------------------------

    void badInputRunsNothing()
    {
        NodeRef evil = node();
        evil.target = u"--login"_s;
        QCOMPARE(NodeOperations::connectNode(evil, m_fake).problem, Problem::InvalidRequest);
        evil = node();
        evil.address = u"nas.example.lan"_s; // node records always use IP addresses
        QCOMPARE(NodeOperations::disconnectNode(evil, m_fake).problem, Problem::InvalidRequest);

        QCOMPARE(NodeOperations::discover(u"-o"_s, 3260, m_fake).problem, Problem::InvalidRequest);
        QCOMPARE(NodeOperations::discover(u"nas.example.lan\n"_s, 3260, m_fake).problem, Problem::InvalidRequest);
        QCOMPARE(NodeOperations::discover(u"10.0.0.11"_s, 0, m_fake).problem, Problem::InvalidRequest);

        QVERIFY(calls().isEmpty());
    }

    void refusesRelativeOrMissingProgram()
    {
        QCOMPARE(NodeOperations::connectNode(node(), u"iscsiadm"_s).problem, Problem::NotInstalled);
        QCOMPARE(NodeOperations::connectNode(node(), m_dir.filePath(u"does-not-exist"_s)).problem, Problem::NotInstalled);
    }

    // ---- Initiator name ---------------------------------------------------------------

    void initiatorNameIsRead()
    {
        writeFile(u"initiatorname.iscsi"_s, "## DO NOT EDIT OR REMOVE THIS FILE!\nInitiatorName=iqn.1994-05.com.redhat:abc123\n");
        QCOMPARE(NodeOperations::readInitiatorName(m_dir.filePath(u"initiatorname.iscsi"_s)), u"iqn.1994-05.com.redhat:abc123"_s);
    }

    void badInitiatorNameIsNotShown()
    {
        // Anything that isn't a valid iSCSI name is dropped, as is a missing file.
        writeFile(u"initiatorname.iscsi"_s, "InitiatorName=--evil;reboot\n");
        QVERIFY(NodeOperations::readInitiatorName(m_dir.filePath(u"initiatorname.iscsi"_s)).isEmpty());
        writeFile(u"initiatorname.iscsi"_s, "# only a comment\n");
        QVERIFY(NodeOperations::readInitiatorName(m_dir.filePath(u"initiatorname.iscsi"_s)).isEmpty());
        QVERIFY(NodeOperations::readInitiatorName(m_dir.filePath(u"missing"_s)).isEmpty());
    }

    // ---- The reply sent back to the page --------------------------------------------

    void resultTravelsIntact()
    {
        NodeOperations::Result sent;
        sent.problem = Problem::ExitCode;
        sent.exitCode = 24;
        sent.found = {node()};
        const auto received = NodeOperations::Result::fromVariantMap(sent.toVariantMap());
        QCOMPARE(received.problem, Problem::ExitCode);
        QCOMPARE(received.exitCode, 24);
        QCOMPARE(received.found, sent.found);

        // Nonsense from the other side is never taken as success.
        QCOMPARE(NodeOperations::Result::fromVariantMap({{u"problem"_s, 99}}).problem, Problem::InvalidRequest);
        QCOMPARE(NodeOperations::Result::fromVariantMap({}).problem, Problem::InvalidRequest);
    }
};

QTEST_GUILESS_MAIN(NodeOperationsTest)

#include "nodeoperationstest.moc"
