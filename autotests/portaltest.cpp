// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "portal.h"

#include <QTest>

using namespace Qt::StringLiterals;
using namespace KIscsi;

/// What users may type into the Quick Connect box.
class PortalTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parse_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<bool>("valid");
        QTest::addColumn<QString>("host");
        QTest::addColumn<int>("port");

        QTest::newRow("IPv4") << u"192.168.1.50"_s << true << u"192.168.1.50"_s << 3260;
        QTest::newRow("IPv4 + port") << u"192.168.1.50:3261"_s << true << u"192.168.1.50"_s << 3261;
        QTest::newRow("spaces trimmed") << u"  10.0.0.1  "_s << true << u"10.0.0.1"_s << 3260;
        QTest::newRow("IPv6 bare") << u"fd00::5"_s << true << u"fd00::5"_s << 3260;
        QTest::newRow("IPv6 brackets") << u"[fd00::5]"_s << true << u"fd00::5"_s << 3260;
        QTest::newRow("IPv6 + port") << u"[fd00::5]:3260"_s << true << u"fd00::5"_s << 3260;
        QTest::newRow("hostname") << u"nas.example.lan"_s << true << u"nas.example.lan"_s << 3260;
        QTest::newRow("hostname + port") << u"nas:3260"_s << true << u"nas"_s << 3260;

        QTest::newRow("empty") << QString() << false << QString() << 0;
        QTest::newRow("port 0") << u"10.0.0.1:0"_s << false << QString() << 0;
        QTest::newRow("port too big") << u"10.0.0.1:70000"_s << false << QString() << 0;
        QTest::newRow("port not a number") << u"10.0.0.1:abc"_s << false << QString() << 0;
        QTest::newRow("missing bracket") << u"[fd00::5:3260"_s << false << QString() << 0;
        QTest::newRow("bad IPv6") << u"fd00:::zz"_s << false << QString() << 0;
        QTest::newRow("URL") << u"iscsi://10.0.0.1"_s << false << QString() << 0;
        QTest::newRow("space inside") << u"nas server"_s << false << QString() << 0;
        QTest::newRow("leading dash") << u"-nas"_s << false << QString() << 0;
    }

    void parse()
    {
        QFETCH(QString, text);
        QFETCH(bool, valid);
        QFETCH(QString, host);
        QFETCH(int, port);

        PortalInput result;
        QString error;
        QCOMPARE(parsePortal(text, &result, &error), valid);
        if (valid) {
            QCOMPARE(result.host, host);
            QCOMPARE(result.port, port);
        } else {
            QVERIFY2(!error.isEmpty(), "invalid input must come with a message for the user");
        }
    }
};

QTEST_GUILESS_MAIN(PortalTest)

#include "portaltest.moc"
