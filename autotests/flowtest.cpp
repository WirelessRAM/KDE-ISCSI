// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include <KQuickConfigModule>
#include <KQuickConfigModuleLoader>

#include <QAbstractItemModel>
#include <QQmlEngine>
#include <QQuickItem>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

/**
 * Clicks through the whole page in demo mode (no storage server, nothing on
 * the computer changes), with the QML page loaded, and fails on any warning.
 *
 * Steps: initiator name shown -> bad address -> Discover Targets on a one-target
 * server (lists it, connects nothing) -> Quick Connect on a two-target server
 * (lists both, picks none) -> connect one -> it shows as connected with a disk ->
 * its details page opens -> disconnect -> forget one -> Quick Connect on the
 * one-target server (connects by itself) -> both servers are remembered, refresh
 * and remove one -> disconnect while its disk is "in use" -> Disconnect Anyway.
 * In demo mode 192.0.2.11 offers one target and any other server offers two.
 */
class FlowTest : public QObject
{
    Q_OBJECT

private:
    KQuickConfigModule *m_kcm = nullptr;
    std::shared_ptr<QQmlEngine> m_engine;

    bool busy() const
    {
        return m_kcm->property("busy").toBool();
    }
    QAbstractItemModel *model(const char *name) const
    {
        return m_kcm->property(name).value<QAbstractItemModel *>();
    }
    void call(const char *method, const QVariant &argument = {})
    {
        bool ok = false;
        if (!argument.isValid()) {
            ok = QMetaObject::invokeMethod(m_kcm, method);
        } else if (argument.typeId() == QMetaType::QString) {
            ok = QMetaObject::invokeMethod(m_kcm, method, Q_ARG(QString, argument.toString()));
        } else {
            ok = QMetaObject::invokeMethod(m_kcm, method, Q_ARG(int, argument.toInt()));
        }
        QVERIFY2(ok, method);
    }

private Q_SLOTS:
    void init()
    {
        // Any warning (for example a QML error in a list row) fails the test.
        // Qt resets this after every test step, so it is set again before each one.
        QTest::failOnWarning(QRegularExpression(u".*"_s));
    }

    void initTestCase()
    {
        QTest::failOnWarning(QRegularExpression(u".*"_s));
        qputenv("KISCSI_DEMO", "1");

        m_engine = std::make_shared<QQmlEngine>();
        const auto result = KQuickConfigModuleLoader::loadModule(KPluginMetaData(QStringLiteral(KCM_PLUGIN_FILE)), this, {}, m_engine);
        QVERIFY2(result.plugin, qPrintable(result.errorString));
        m_kcm = result.plugin;
        QVERIFY2(m_kcm->mainUi(), qPrintable(m_kcm->errorString()));
        QVERIFY(m_kcm->property("demoMode").toBool());
    }

    void initiatorNameIsShown()
    {
        // Demo mode has a made-up name; the real one comes from the helper without a password.
        QTRY_COMPARE(m_kcm->property("initiatorName").toString(), u"iqn.2026-12.org.example.demo:this-computer"_s);
    }

    void badAddressShowsError()
    {
        call("quickConnect", u"not a server!"_s);
        QVERIFY(!m_kcm->property("errorText").toString().isEmpty());
        QVERIFY(!busy());
    }

    void discoverOnlyLists()
    {
        call("discoverTargets", u"192.0.2.11"_s);
        QTRY_VERIFY_WITH_TIMEOUT(!busy(), 5000);
        QCOMPARE(model("targets")->rowCount(), 1);
        // Even with a single target, Discover Targets never connects.
        QCOMPARE(model("sessions")->rowCount(), 0);
    }

    void quickConnectFindsTwoTargets()
    {
        call("quickConnect", u"192.0.2.10"_s);
        QVERIFY(busy());
        QTRY_VERIFY_WITH_TIMEOUT(!busy(), 5000);
        QCOMPARE(model("targets")->rowCount(), 3);
        // Two targets: Quick Connect lists them instead of picking one.
        QCOMPARE(model("sessions")->rowCount(), 0);
        QVERIFY(m_kcm->property("errorText").toString().isEmpty());
    }

    void connectShowsSessionWithDisk()
    {
        // Rows: 0 = "single" (from 192.0.2.11), 1 = "vm-storage", 2 = "backups". Use vm-storage:
        // its disk is not "in use", so the plain disconnect below goes through.
        call("connectTarget", 1);
        QTRY_VERIFY_WITH_TIMEOUT(!busy(), 5000);
        QAbstractItemModel *sessions = model("sessions");
        QCOMPARE(sessions->rowCount(), 1);
        const QStringList disks = sessions->index(0, 0).data(sessions->roleNames().key("disks")).toStringList();
        QCOMPARE(disks.size(), 1);
        // The targets list marks it as connected.
        QAbstractItemModel *targets = model("targets");
        QVERIFY(targets->index(1, 0).data(targets->roleNames().key("connected")).toBool());
    }

    void detailsPage()
    {
        // The details page opens for the connected target and shows its disk.
        QAbstractItemModel *sessions = model("sessions");
        const QString target = sessions->index(0, 0).data(sessions->roleNames().key("targetName")).toString();
        const QString portal = sessions->index(0, 0).data(sessions->roleNames().key("portal")).toString();
        QVariantMap details;
        QVERIFY(QMetaObject::invokeMethod(m_kcm, "sessionDetails", Q_RETURN_ARG(QVariantMap, details), Q_ARG(QString, target), Q_ARG(QString, portal)));
        QCOMPARE(details.value(u"targetName"_s).toString(), target);
        QCOMPARE(details.value(u"disks"_s).toList().size(), 1);

        m_kcm->push(u"TargetDetails.qml"_s, {{u"targetName"_s, target}, {u"portal"_s, portal}});
        QCOMPARE(m_kcm->depth(), 2);
        m_kcm->pop();
        QCOMPARE(m_kcm->depth(), 1);
    }

    void disconnect()
    {
        call("disconnectSession", 0);
        QTRY_VERIFY_WITH_TIMEOUT(!busy(), 5000);
        QCOMPARE(model("sessions")->rowCount(), 0);
    }

    void forgetTarget()
    {
        call("removeTarget", 2);
        QTRY_VERIFY_WITH_TIMEOUT(!busy(), 5000);
        QCOMPARE(model("targets")->rowCount(), 2);
    }

    void quickConnectWithOneTargetConnects()
    {
        call("quickConnect", u"192.0.2.11"_s);
        QTRY_VERIFY_WITH_TIMEOUT(!busy(), 5000);
        QCOMPARE(model("sessions")->rowCount(), 1);
    }

    void serversAreRemembered()
    {
        // Both servers looked up so far are remembered (in memory only, in demo mode).
        QCOMPARE(m_kcm->property("servers").toStringList(), QStringList({u"192.0.2.11"_s, u"192.0.2.10"_s}));
        call("refreshServer", 1);
        QVERIFY(busy());
        QTRY_VERIFY_WITH_TIMEOUT(!busy(), 5000);
        call("removeServer", 1);
        QCOMPARE(m_kcm->property("servers").toStringList(), QStringList({u"192.0.2.11"_s}));
    }

    void diskInUseThenDisconnectAnyway()
    {
        // In demo mode the one-target server's disk pretends to be mounted at /mnt/demo.
        QSignalSpy inUse(m_kcm, SIGNAL(diskInUse(QString, QStringList)));
        call("disconnectSession", 0);
        QCOMPARE(inUse.count(), 1);
        QCOMPARE(inUse.first().at(1).toStringList(), QStringList({u"/mnt/demo"_s}));
        QCOMPARE(model("sessions")->rowCount(), 1); // nothing disconnected yet

        // What the dialog's "Disconnect Anyway" button does.
        call("disconnectAnyway");
        QTRY_VERIFY_WITH_TIMEOUT(!busy(), 5000);
        QCOMPARE(model("sessions")->rowCount(), 0);
        QVERIFY(m_kcm->property("errorText").toString().isEmpty());
    }
};

QTEST_MAIN(FlowTest)

#include "flowtest.moc"
