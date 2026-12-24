// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "iscsiclient.h"
#include "sessionsmodel.h"
#include "targetsmodel.h"

#include <KAuth/ActionReply>

#include <QAbstractItemModelTester>
#include <QTest>

#include <optional>

using namespace Qt::StringLiterals;
using namespace KIscsi;

/// The two lists shown in the UI, plus how answers from the helper are sorted.
class ModelsTest : public QObject
{
    Q_OBJECT

private:
    static NodeRef node(const QString &name)
    {
        return {name, u"10.0.0.11"_s, 3260, 1, u"default"_s};
    }

    static SessionInfo session(const QString &name, const QString &state)
    {
        SessionInfo s;
        s.id = u"session1"_s;
        s.node = node(name);
        s.state = state;
        return s;
    }

private Q_SLOTS:
    void targetsAreAddedOnceAndMarkedConnected()
    {
        TargetsModel model;
        QAbstractItemModelTester tester(&model);

        model.addTargets({node(u"iqn.a:one"_s), node(u"iqn.a:two"_s)});
        model.addTargets({node(u"iqn.a:one"_s)}); // rediscovery: no duplicate
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.index(0).data(TargetsModel::PortalRole).toString(), u"10.0.0.11:3260"_s);
        QCOMPARE(model.index(0).data(TargetsModel::ConnectedRole).toBool(), false);

        model.setSessions({session(u"iqn.a:two"_s, u"LOGGED_IN"_s)});
        QCOMPARE(model.index(0).data(TargetsModel::ConnectedRole).toBool(), false);
        QCOMPARE(model.index(1).data(TargetsModel::ConnectedRole).toBool(), true);

        model.removeTarget(node(u"iqn.a:one"_s));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.targetAt(0).target, u"iqn.a:two"_s);
        QCOMPARE(model.targetAt(5).target, QString()); // out of range is safe
    }

    void sessionsShowStateAndDisks()
    {
        SessionsModel model;
        QAbstractItemModelTester tester(&model);

        SessionInfo s = session(u"iqn.a:one"_s, u"FAILED"_s);
        s.luns.append({0, u"sdb"_s, 1024ull * 1024 * 1024, u"TrueNAS"_s, u"iSCSI Disk"_s});
        model.setSessions({s});

        QCOMPARE(model.rowCount(), 1);
        QVERIFY(model.index(0).data(SessionsModel::StateRole).toString().contains(u"reconnecting"_s));
        const QStringList disks = model.index(0).data(SessionsModel::DisksRole).toStringList();
        QCOMPARE(disks.size(), 1);
        QVERIFY(disks.first().contains(u"/dev/sdb"_s));
        QVERIFY(disks.first().contains(u"TrueNAS iSCSI Disk"_s));
    }

    void helperAnswersAreClassified()
    {
        using F = IscsiClient::Failure;
        using KAuth::ActionReply;
        using NodeOperations::Problem;
        auto classify = [](int kauthError, Problem problem = Problem::None) {
            NodeOperations::Result result;
            result.problem = problem;
            F failure = F::Other;
            return IscsiClient::classify(kauthError, result, &failure) ? std::optional<F>(failure) : std::nullopt;
        };
        // Success: nothing to report.
        QVERIFY(classify(ActionReply::NoError) == std::nullopt);
        // KAuth itself said no.
        QVERIFY(classify(ActionReply::UserCancelledError) == F::Cancelled);
        QVERIFY(classify(ActionReply::AuthorizationDeniedError) == F::NotAuthorized);
        QVERIFY(classify(ActionReply::NoSuchActionError) == F::HelperMissing);
        QVERIFY(classify(ActionReply::NoResponderError) == F::HelperMissing);
        // The helper ran, and iscsiadm (or its checks) said no.
        QVERIFY(classify(ActionReply::NoError, Problem::ExitCode) == F::Iscsiadm);
        QVERIFY(classify(ActionReply::NoError, Problem::NotInstalled) == F::NotInstalled);
        QVERIFY(classify(ActionReply::NoError, Problem::TimedOut) == F::TimedOut);
        QVERIFY(classify(ActionReply::NoError, Problem::StillConnected) == F::StillConnected);
        QVERIFY(classify(ActionReply::NoError, Problem::InvalidRequest) == F::Other);
    }
};

QTEST_GUILESS_MAIN(ModelsTest)

#include "modelstest.moc"
