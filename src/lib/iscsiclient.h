// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include "iscsitypes.h"
#include "nodeoperations.h"
#include "sysfssessions.h"

#include <QObject>
#include <QTimer>

#include <functional>

class QWindow;

namespace KIscsi
{

/**
 * The page's only way to change anything: it asks our root helper
 * (src/helper/) to run iscsiadm, through KAuth. KAuth shows the
 * administrator password dialog (polkit) when needed.
 *
 * Every call is asynchronous: looking up a server that is switched off can
 * take a minute, and the password dialog can stay open for minutes, so the
 * page must never wait on them. Results arrive as signals.
 *
 * The list of live sessions is read from /sys (no password needed). It is
 * re-read when Solid (KDE's device library) reports that a device appeared
 * or disappeared, which is what happens when a target connects or
 * disconnects, and straight after each operation.
 */
class IscsiClient : public QObject
{
    Q_OBJECT

public:
    enum class Operation {
        Discover,
        Connect,
        Disconnect,
        Forget,
    };
    Q_ENUM(Operation)

    /// Why an operation failed, so the page can choose a helpful message.
    enum class Failure {
        Cancelled, ///< The user closed the password dialog.
        NotAuthorized, ///< Wrong password, or the user may not do this.
        HelperMissing, ///< Our helper is not installed (or KAuth/polkit could not run it).
        NotInstalled, ///< iscsiadm is missing.
        TimedOut, ///< iscsiadm took too long and was stopped.
        StillConnected, ///< Forget was refused: disconnect first.
        Iscsiadm, ///< iscsiadm reported an error; see the exit code.
        Other, ///< Anything else; the details say more.
    };
    Q_ENUM(Failure)

    explicit IscsiClient(QObject *parent = nullptr);

    /**
     * Demo mode (environment variable KISCSI_DEMO=1): made-up targets and disks,
     * so the page can be tried and shown without any storage server. Nothing on
     * the computer is read or changed. See iscsiclient_demo.cpp.
     */
    static bool isDemoMode();
    /// Demo mode: the one-target server's disk pretends to be mounted, to show the "Disk in Use" dialog.
    static QStringList demoMountPoints(const NodeRef &node);

    /// Where the password dialog should belong (the System Settings window). Asked before each request.
    void setParentWindowProvider(const std::function<QWindow *()> &provider);

    /// Read the current sessions and start watching for changes. Call once.
    void start();
    QList<SessionInfo> sessions() const;

    /// Ask a server which targets it offers. Saves nothing on this computer.
    void discover(const QString &host, int port);
    /// Connect, and reconnect at every startup (like a Windows "Favorite Target").
    void connectNode(const NodeRef &node);
    /// Disconnect, and stay disconnected after a restart. The caller must unmount its disks first.
    void disconnectNode(const NodeRef &node);
    /// Delete the saved record of a target that is not connected.
    void forgetNode(const NodeRef &node);
    /// Ask the helper for this computer's initiator name (no password). Answer: initiatorNameRead().
    void readInitiatorName();

    /**
     * Sort an answer from KAuth into a Failure. Returns false if it was a success.
     * @p kauthError is KAuth::ExecuteJob::error(). Public for tests.
     */
    static bool classify(int kauthError, const NodeOperations::Result &result, Failure *failure);

Q_SIGNALS:
    void sessionsChanged();
    /// Empty if it could not be read (for example, the helper is not installed).
    void initiatorNameRead(const QString &name);
    void discovered(const QString &host, int port, const QList<KIscsi::NodeRef> &targets);
    /// Connect, disconnect or forget worked.
    void finished(KIscsi::IscsiClient::Operation operation, const KIscsi::NodeRef &node);
    /// @p exitCode is iscsiadm's when failure is Iscsiadm; @p details is for the debug log only.
    void failed(KIscsi::IscsiClient::Operation operation, KIscsi::IscsiClient::Failure failure, int exitCode, const QString &details);

private:
    void refreshSessions();
    /// Send one request to the helper; @p onSuccess runs with its result if it worked.
    void runHelper(Operation operation, const QVariantMap &arguments, const std::function<void(const NodeOperations::Result &)> &onSuccess);
    void runNodeOperation(Operation operation, const QString &name, const NodeRef &node);

    // Demo mode, implemented in iscsiclient_demo.cpp.
    void demoDiscover(const QString &host, int port);
    void demoRun(Operation operation, const NodeRef &node);

    std::function<QWindow *()> m_parentWindow;
    SysfsSessionReader m_sysfs;
    QTimer m_refreshSoon; ///< Groups a burst of device events into one refresh.
    QTimer m_stateCheck; ///< Slow check for connection-state changes, which have no device event.
    QList<SessionInfo> m_sessions;
    const bool m_demo;
};

} // namespace KIscsi
