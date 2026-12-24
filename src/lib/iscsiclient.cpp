// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "iscsiclient.h"

#include "nodevalidation.h"

#include <KAuth/Action>
#include <KAuth/ActionReply>
#include <KAuth/ExecuteJob>

#include <Solid/DeviceNotifier>

using namespace Qt::StringLiterals;

namespace KIscsi
{

namespace
{
const QString HelperId = u"org.kde.kiscsi.helper"_s;
const QString ManageAction = u"org.kde.kiscsi.helper.manage"_s;
const QString ReadInitiatorNameAction = u"org.kde.kiscsi.helper.readinitiatorname"_s;

/// The password dialog may stay open for a while, and a login may take over two minutes.
constexpr int HelperTimeoutMs = 5 * 60 * 1000;

/// Connecting one target adds several devices at once (the disk, its partitions);
/// wait this long after the last one, then refresh once.
constexpr int RefreshDelayMs = 300;

/// A dropped connection that is being retried changes no device, so Solid
/// cannot report it. Check for that this often; reading /sys is cheap.
constexpr int StateCheckIntervalMs = 10000;
} // namespace

IscsiClient::IscsiClient(QObject *parent)
    : QObject(parent)
    , m_demo(isDemoMode())
{
    qRegisterMetaType<KIscsi::NodeRef>();
    m_refreshSoon.setSingleShot(true);
    m_refreshSoon.setInterval(RefreshDelayMs);
    connect(&m_refreshSoon, &QTimer::timeout, this, &IscsiClient::refreshSessions);
    m_stateCheck.setInterval(StateCheckIntervalMs);
    connect(&m_stateCheck, &QTimer::timeout, this, &IscsiClient::refreshSessions);
}

bool IscsiClient::isDemoMode()
{
    return qEnvironmentVariable("KISCSI_DEMO") == u"1";
}

void IscsiClient::setParentWindowProvider(const std::function<QWindow *()> &provider)
{
    m_parentWindow = provider;
}

void IscsiClient::start()
{
    if (m_demo) {
        return; // demo sessions are kept in m_sessions directly
    }
    // Sessions can also change outside this page (iscsiadm, startup, another
    // tool). When one does, its disks appear or disappear, and Solid says so.
    auto *notifier = Solid::DeviceNotifier::instance();
    connect(notifier, &Solid::DeviceNotifier::deviceAdded, &m_refreshSoon, qOverload<>(&QTimer::start));
    connect(notifier, &Solid::DeviceNotifier::deviceRemoved, &m_refreshSoon, qOverload<>(&QTimer::start));
    refreshSessions();
    m_stateCheck.start();
}

QList<SessionInfo> IscsiClient::sessions() const
{
    return m_sessions;
}

void IscsiClient::refreshSessions()
{
    if (m_demo) {
        return;
    }
    const QList<SessionInfo> current = m_sysfs.sessions();
    if (current != m_sessions) {
        m_sessions = current;
        Q_EMIT sessionsChanged();
    }
}

bool IscsiClient::classify(int kauthError, const NodeOperations::Result &result, Failure *failure)
{
    using KAuth::ActionReply;
    using NodeOperations::Problem;

    switch (kauthError) {
    case ActionReply::NoError:
        break;
    case ActionReply::UserCancelledError:
        *failure = Failure::Cancelled;
        return true;
    case ActionReply::AuthorizationDeniedError:
        *failure = Failure::NotAuthorized;
        return true;
    case ActionReply::NoResponderError:
    case ActionReply::NoSuchActionError:
    case ActionReply::InvalidActionError:
    case ActionReply::BackendError:
        *failure = Failure::HelperMissing;
        return true;
    default:
        *failure = Failure::Other;
        return true;
    }

    switch (result.problem) {
    case Problem::None:
        return false;
    case Problem::NotInstalled:
        *failure = Failure::NotInstalled;
        break;
    case Problem::TimedOut:
        *failure = Failure::TimedOut;
        break;
    case Problem::StillConnected:
        *failure = Failure::StillConnected;
        break;
    case Problem::ExitCode:
        *failure = Failure::Iscsiadm;
        break;
    case Problem::InvalidRequest:
    case Problem::CouldNotStart:
        *failure = Failure::Other;
        break;
    }
    return true;
}

void IscsiClient::runHelper(Operation operation, const QVariantMap &arguments, const std::function<void(const NodeOperations::Result &)> &onSuccess)
{
    KAuth::Action action(ManageAction);
    action.setHelperId(HelperId);
    action.setArguments(arguments);
    action.setTimeout(HelperTimeoutMs);
    // polkit doesn't know our action, so the helper is not installed (checked on Fedora 45:
    // running it anyway only fails later with a vague D-Bus error).
    if (action.status() == KAuth::Action::InvalidStatus) {
        QTimer::singleShot(0, this, [this, operation]() {
            Q_EMIT failed(operation, Failure::HelperMissing, 0, u"polkit action not installed"_s);
        });
        return;
    }
    if (m_parentWindow) {
        // Keeps the password dialog on top of System Settings (and silences a KAuth warning).
        action.setParentWindow(m_parentWindow());
    }

    KAuth::ExecuteJob *job = action.execute();
    connect(job, &KJob::result, this, [this, job, operation, onSuccess]() {
        const NodeOperations::Result result = NodeOperations::Result::fromVariantMap(job->data());
        refreshSessions();
        Failure failure;
        if (classify(job->error(), result, &failure)) {
            Q_EMIT failed(operation, failure, result.exitCode, job->errorString());
            return;
        }
        onSuccess(result);
    });
    job->start();
}

void IscsiClient::discover(const QString &host, int port)
{
    if (m_demo) {
        demoDiscover(host, port);
        return;
    }
    const QVariantMap arguments{{u"operation"_s, u"discover"_s}, {u"host"_s, host}, {u"port"_s, port}};
    runHelper(Operation::Discover, arguments, [this, host, port](const NodeOperations::Result &result) {
        Q_EMIT discovered(host, port, result.found);
    });
}

void IscsiClient::runNodeOperation(Operation operation, const QString &name, const NodeRef &node)
{
    if (m_demo) {
        demoRun(operation, node);
        return;
    }
    QVariantMap arguments = node.toVariantMap();
    arguments.insert(u"operation"_s, name);
    runHelper(operation, arguments, [this, operation, node](const NodeOperations::Result &) {
        Q_EMIT finished(operation, node);
    });
}

void IscsiClient::readInitiatorName()
{
    if (m_demo) {
        QTimer::singleShot(0, this, [this]() {
            Q_EMIT initiatorNameRead(u"iqn.2026-12.org.example.demo:this-computer"_s);
        });
        return;
    }
    KAuth::Action action(ReadInitiatorNameAction);
    action.setHelperId(HelperId);
    if (action.status() == KAuth::Action::InvalidStatus) {
        // Helper not installed: the page simply doesn't show the name.
        QTimer::singleShot(0, this, [this]() {
            Q_EMIT initiatorNameRead(QString());
        });
        return;
    }
    KAuth::ExecuteJob *job = action.execute();
    connect(job, &KJob::result, this, [this, job]() {
        const QString name = job->error() == 0 ? job->data().value(u"initiatorName"_s).toString() : QString();
        // Checked again here: only a valid iSCSI name is ever shown.
        Q_EMIT initiatorNameRead(Validation::isValidTargetName(name) ? name : QString());
    });
    job->start();
}

void IscsiClient::connectNode(const NodeRef &node)
{
    runNodeOperation(Operation::Connect, u"connect"_s, node);
}

void IscsiClient::disconnectNode(const NodeRef &node)
{
    runNodeOperation(Operation::Disconnect, u"disconnect"_s, node);
}

void IscsiClient::forgetNode(const NodeRef &node)
{
    runNodeOperation(Operation::Forget, u"forget"_s, node);
}

} // namespace KIscsi
