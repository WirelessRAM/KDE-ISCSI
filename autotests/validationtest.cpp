// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "nodevalidation.h"

#include <QTest>

using namespace Qt::StringLiterals;
using namespace KIscsi;

/**
 * The root helper trusts nothing it receives. These tests feed it the kind of
 * input an attacker would try (option injection, shell syntax, control
 * characters, oversized values) and check that all of it is rejected.
 */
class ValidationTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void targetName_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("valid");

        // Accepted: real-world names.
        QTest::newRow("iqn") << u"iqn.2005-10.org.freenas.ctl:disk1"_s << true;
        QTest::newRow("eui") << u"eui.02004567A425678D"_s << true;
        QTest::newRow("non-iqn seen on TrueNAS") << u"nas-iscsi:disk1"_s << true;
        QTest::newRow("underscore") << u"iqn.2003-01.org.linux-iscsi.host:sn_1"_s << true;
        QTest::newRow("223 bytes") << QString(223, u'a') << true;

        // Rejected: empty, too long, option injection, shell and control characters.
        QTest::newRow("empty") << QString() << false;
        QTest::newRow("224 bytes") << QString(224, u'a') << false;
        QTest::newRow("option -o") << u"-o"_s << false;
        QTest::newRow("double dash") << u"--help"_s << false;
        QTest::newRow("space") << u"iqn.a b"_s << false;
        QTest::newRow("shell substitution") << u"$(reboot)"_s << false;
        QTest::newRow("semicolon") << u"a;rm"_s << false;
        QTest::newRow("slash (path)") << u"../../etc/passwd"_s << false;
        QTest::newRow("newline") << u"iqn.a\nb"_s << false;
        QTest::newRow("NUL") << QString(u"iqn.a"_s + QChar(0) + u"b"_s) << false;
        QTest::newRow("non-ASCII") << u"iqn.café"_s << false;
    }

    void targetName()
    {
        QFETCH(QString, name);
        QFETCH(bool, valid);
        QCOMPARE(Validation::isValidTargetName(name), valid);
    }

    void ipLiteral_data()
    {
        QTest::addColumn<QString>("address");
        QTest::addColumn<bool>("valid");

        QTest::newRow("IPv4") << u"192.0.2.50"_s << true;
        QTest::newRow("IPv6") << u"fd00::5"_s << true;
        QTest::newRow("IPv6 loopback") << u"::1"_s << true;

        QTest::newRow("empty") << QString() << false;
        QTest::newRow("hostname") << u"nas.example.lan"_s << false;
        QTest::newRow("bad IPv4") << u"999.1.1.1"_s << false;
        QTest::newRow("brackets") << u"[fd00::5]"_s << false;
        QTest::newRow("scope id") << u"fe80::1%eth0"_s << false;
        QTest::newRow("with port") << u"10.0.0.1:3260"_s << false;
        QTest::newRow("option") << u"-p"_s << false;
    }

    void ipLiteral()
    {
        QFETCH(QString, address);
        QFETCH(bool, valid);
        QCOMPARE(Validation::isValidIpLiteral(address), valid);
    }

    void host_data()
    {
        QTest::addColumn<QString>("host");
        QTest::addColumn<bool>("valid");

        QTest::newRow("IPv4") << u"192.0.2.50"_s << true;
        QTest::newRow("IPv6") << u"fd00::5"_s << true;
        QTest::newRow("name") << u"nas.example.lan"_s << true;
        QTest::newRow("short name") << u"nas"_s << true;

        QTest::newRow("empty") << QString() << false;
        QTest::newRow("option") << u"-o"_s << false;
        QTest::newRow("label starts with dash") << u"nas.-x"_s << false;
        QTest::newRow("trailing newline") << u"nas.example.lan\n"_s << false;
        QTest::newRow("space") << u"nas example"_s << false;
        QTest::newRow("with port") << u"nas:3260"_s << false;
        QTest::newRow("shell") << u"nas;reboot"_s << false;
        QTest::newRow("too long") << QString(254, u'a') << false;
    }

    void host()
    {
        QFETCH(QString, host);
        QFETCH(bool, valid);
        QCOMPARE(Validation::isValidHost(host), valid);
    }

    void iface_data()
    {
        QTest::addColumn<QString>("iface");
        QTest::addColumn<bool>("valid");

        QTest::newRow("default") << u"default"_s << true;
        QTest::newRow("named") << u"iface0.eth-1"_s << true;
        QTest::newRow("empty") << QString() << false;
        QTest::newRow("option") << u"-o"_s << false;
        QTest::newRow("path") << u"../x"_s << false;
        QTest::newRow("65 chars") << QString(65, u'a') << false;
    }

    void iface()
    {
        QFETCH(QString, iface);
        QFETCH(bool, valid);
        QCOMPARE(Validation::isValidIfaceName(iface), valid);
    }

    void nodeRanges()
    {
        NodeRef node{u"iqn.2005-10.org.example:disk"_s, u"10.0.0.1"_s, 3260, 1, u"default"_s};
        QVERIFY(Validation::isValidNode(node));

        NodeRef badPort = node;
        badPort.port = 0;
        QVERIFY(!Validation::isValidNode(badPort));
        badPort.port = 65536;
        QVERIFY(!Validation::isValidNode(badPort));

        NodeRef badTpgt = node;
        badTpgt.tpgt = -1;
        QVERIFY(!Validation::isValidNode(badTpgt));
    }

    void fromVariantMapRejectsWrongTypes()
    {
        // A port sent as text must not silently become a valid number.
        QVariantMap map = NodeRef{u"iqn.a:b"_s, u"10.0.0.1"_s, 3260, 1, u"default"_s}.toVariantMap();
        map[u"port"_s] = u"not a number"_s;
        QVERIFY(!Validation::isValidNode(NodeRef::fromVariantMap(map)));

        map.remove(u"port"_s);
        QVERIFY(!Validation::isValidNode(NodeRef::fromVariantMap(map)));
    }
};

QTEST_GUILESS_MAIN(ValidationTest)

#include "validationtest.moc"
