// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "kcm_iscsi.h"

#include "kcmiscsidata.h"
#include "kiscsi_kcm_debug.h"
#include "portal.h"
#include "systemstate.h"

#include <KConfigGroup>
#include <KFormat>
#include <KLocalizedString>
#include <KPluginFactory>
#include <KSharedConfig>

#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStandardPaths>

#include <algorithm>

// The plugin provides two objects: the page itself, and KCMIscsiData, which
// System Settings asks first whether the page applies to this computer.
K_PLUGIN_FACTORY_WITH_JSON(KCMIscsiFactory, "kcm_iscsi.json", registerPlugin<KCMIscsi>(); registerPlugin<KCMIscsiData>();)

using namespace Qt::StringLiterals;
using namespace KIscsi;

KCMIscsi::KCMIscsi(QObject *parent, const KPluginMetaData &metaData)
    : KQuickConfigModule(parent, metaData)
{
    // Connecting and disconnecting take effect immediately (like the Windows
    // iSCSI Initiator), so there is nothing to Apply or reset to defaults.
    setButtons(KQuickConfigModule::NoAdditionalButton);

    // Keep both lists in step with the live sessions.
    connect(&m_client, &IscsiClient::sessionsChanged, this, [this]() {
        m_sessions.setSessions(m_client.sessions());
        m_targets.setSessions(m_client.sessions());
        Q_EMIT sessionsUpdated();
        qCDebug(KISCSI_KCM) << "Live sessions:" << m_client.sessions().size(); // count only, no names
    });
    connect(&m_client, &IscsiClient::discovered, this, &KCMIscsi::onDiscovered);
    connect(&m_client, &IscsiClient::finished, this, &KCMIscsi::onFinished);
    connect(&m_client, &IscsiClient::failed, this, &KCMIscsi::onFailed);

    // "Disconnect Anyway": unmounting is done (or failed); disconnect regardless.
    connect(&m_unmounter, &Unmounter::finished, this, [this](const QStringList &stillMounted) {
        m_stillMounted = stillMounted;
        const NodeRef node = m_inUse.node;
        m_inUse = {};
        m_inUseVolumes.clear();
        setBusy(i18nc("@info:progress", "Disconnecting from %1…", node.target));
        m_client.disconnectNode(node);
    });

    // "Open in Dolphin/Filelight": the disk's file systems are mounted (or failed); open the first.
    connect(&m_mounter, &Mounter::finished, this, [this](const QStringList &mountPoints, const QString &firstError) {
        setIdle();
        if (!mountPoints.isEmpty()) {
            launchApp(mountPoints.constFirst());
        } else if (!firstError.isEmpty()) {
            showError(i18nc("@info %1 is a technical error message", "Could not mount the disk: %1", firstError));
        } else {
            showInfo(i18nc("@info", "The disk was not mounted, so nothing was opened."));
        }
    });

    // The password dialog belongs to the window this page is shown in.
    m_client.setParentWindowProvider([this]() -> QWindow * {
        return mainUi() ? mainUi()->window() : nullptr;
    });
    connect(&m_client, &IscsiClient::initiatorNameRead, this, [this](const QString &name) {
        m_initiatorName = name;
        Q_EMIT initiatorNameChanged();
    });

    // Remembered servers live in the user's own settings file (~/.config/kcm_iscsirc).
    // Demo mode keeps them in memory only, so it changes nothing on the computer.
    bool firstRun = false;
    if (!demoMode()) {
        const KConfigGroup group = KSharedConfig::openConfig(u"kcm_iscsirc"_s)->group(u"Servers"_s);
        m_servers = group.readEntry("Addresses", QStringList());
        firstRun = !group.hasKey("Addresses");
    }

    m_client.start();

    // The first time, start the list with the servers of targets that are already
    // connected (they are clearly in use), so the list isn't empty until the next
    // look-up. Only once: a server removed later stays removed.
    if (firstRun) {
        for (const SessionInfo &session : m_client.sessions()) {
            const QString address = serverText(session.node.address, session.node.port);
            if (!m_servers.contains(address)) {
                m_servers.append(address);
            }
        }
        saveServers();
    }
    m_client.readInitiatorName();
    qCDebug(KISCSI_KCM) << "KCM loaded" << (demoMode() ? "(demo mode)" : "");
}

// ---- Properties -------------------------------------------------------------

QAbstractItemModel *KCMIscsi::targets()
{
    return &m_targets;
}

QAbstractItemModel *KCMIscsi::sessions()
{
    return &m_sessions;
}

bool KCMIscsi::busy() const
{
    return !m_busyText.isEmpty();
}

QString KCMIscsi::busyText() const
{
    return m_busyText;
}

bool KCMIscsi::demoMode() const
{
    return IscsiClient::isDemoMode();
}

bool KCMIscsi::partitionManagerAvailable() const
{
    return !demoMode() && !QStandardPaths::findExecutable(u"partitionmanager"_s).isEmpty();
}

QString KCMIscsi::initiatorName() const
{
    return m_initiatorName;
}

void KCMIscsi::copyInitiatorName()
{
    if (!m_initiatorName.isEmpty()) {
        QGuiApplication::clipboard()->setText(m_initiatorName);
        showInfo(i18nc("@info", "Copied this computer's initiator name. Paste it into the storage server's list of allowed initiators."));
    }
}

QStringList KCMIscsi::servers() const
{
    return m_servers;
}

bool KCMIscsi::dolphinAvailable() const
{
    return !demoMode() && !QStandardPaths::findExecutable(u"dolphin"_s).isEmpty();
}

bool KCMIscsi::filelightAvailable() const
{
    return !demoMode() && !QStandardPaths::findExecutable(u"filelight"_s).isEmpty();
}

QString KCMIscsi::errorText() const
{
    return m_errorText;
}

QString KCMIscsi::infoText() const
{
    return m_infoText;
}

// ---- Messages and busy state ------------------------------------------------

void KCMIscsi::setBusy(const QString &text)
{
    m_busyText = text;
    Q_EMIT busyChanged();
}

void KCMIscsi::setIdle()
{
    m_busyText.clear();
    Q_EMIT busyChanged();
}

void KCMIscsi::showError(const QString &text)
{
    m_errorText = text;
    m_infoText.clear();
    Q_EMIT messagesChanged();
}

void KCMIscsi::showInfo(const QString &text)
{
    m_infoText = text;
    m_errorText.clear();
    Q_EMIT messagesChanged();
}

void KCMIscsi::clearMessages()
{
    m_errorText.clear();
    m_infoText.clear();
    Q_EMIT messagesChanged();
}

// ---- Discover Targets and Quick Connect -----------------------------------------
//
// 1. startDiscovery(): check the address, then ask the server which targets it offers.
//                      This only lists them; nothing is saved on this computer.
// 2. onDiscovered():   show them. For Quick Connect only: if there is exactly one,
//                      connect to it straight away.

bool KCMIscsi::isConnected(const NodeRef &node) const
{
    const auto sessions = m_client.sessions();
    return std::any_of(sessions.cbegin(), sessions.cend(), [&node](const SessionInfo &s) {
        return s.node.target == node.target && s.node.address == node.address && s.node.port == node.port;
    });
}

void KCMIscsi::discoverTargets(const QString &portalText)
{
    startDiscovery(portalText, false);
}

void KCMIscsi::quickConnect(const QString &portalText)
{
    startDiscovery(portalText, true);
}

void KCMIscsi::startDiscovery(const QString &portalText, bool connectIfOne)
{
    if (busy()) {
        return;
    }
    PortalInput portal;
    QString error;
    if (!parsePortal(portalText, &portal, &error)) {
        showError(error);
        return;
    }
    clearMessages();
    m_quickConnect = connectIfOne;
    setBusy(i18nc("@info:progress", "Searching %1 for targets…", portalText.trimmed()));
    m_client.discover(portal.host, portal.port);
}

void KCMIscsi::onDiscovered(const QString &host, int port, const QList<NodeRef> &targets)
{
    rememberServer(host, port); // it answered, so it is worth remembering
    const bool wasQuickConnect = m_quickConnect;
    m_quickConnect = false;

    if (targets.isEmpty()) {
        setIdle();
        showInfo(i18nc("@info", "The server %1 answered, but it offers no targets to this computer.", host));
        return;
    }
    m_targets.addTargets(targets);

    if (wasQuickConnect && targets.size() == 1) {
        const NodeRef node = targets.constFirst();
        if (isConnected(node)) {
            setIdle();
            showInfo(i18nc("@info", "Already connected to %1.", node.target));
            return;
        }
        setBusy(i18nc("@info:progress", "Connecting to %1…", node.target));
        m_client.connectNode(node);
        return;
    }
    setIdle();
    showInfo(i18ncp("@info", "Found 1 target on %2. Click Connect to use it.", "Found %1 targets on %2. Choose the one to connect to.", targets.size(), host));
}

// ---- Connect, disconnect, forget ------------------------------------------------

void KCMIscsi::connectTarget(int row)
{
    const NodeRef node = m_targets.targetAt(row);
    if (busy() || node.target.isEmpty()) {
        return;
    }
    clearMessages();
    setBusy(i18nc("@info:progress", "Connecting to %1…", node.target));
    m_client.connectNode(node);
}

void KCMIscsi::disconnectSession(int row)
{
    const SessionInfo session = m_sessions.sessionAt(row);
    if (busy() || session.id.isEmpty()) {
        return;
    }
    // Disconnecting a disk that is in use can lose data, so stop and ask (see disconnectAnyway()).
    QStringList mountPoints;
    QStringList volumes;
    if (demoMode()) {
        mountPoints = IscsiClient::demoMountPoints(session.node);
    } else {
        if (!SystemState::canCheckMounts()) {
            // Fail safe: if we can't tell whether a disk is in use, don't disconnect it.
            showError(i18nc("@info",
                            "Could not check whether the disks of %1 are in use, so it was not disconnected. Eject them in Dolphin first, "
                            "then disconnect it with iscsiadm.",
                            session.node.target));
            return;
        }
        for (const LunInfo &lun : session.luns) {
            const auto mounted = SystemState::mountedVolumesOf(lun.device);
            for (const SystemState::MountedVolume &volume : mounted) {
                mountPoints.append(volume.mountPoint);
                volumes.append(volume.udi);
            }
        }
    }
    if (!mountPoints.isEmpty()) {
        m_inUse = session;
        m_inUseVolumes = volumes;
        Q_EMIT diskInUse(session.node.target, mountPoints);
        return;
    }
    clearMessages();
    setBusy(i18nc("@info:progress", "Disconnecting from %1…", session.node.target));
    m_client.disconnectNode(session.node);
}

void KCMIscsi::disconnectAnyway()
{
    if (busy() || m_inUse.id.isEmpty()) {
        return;
    }
    clearMessages();
    // Unmount first, like Eject in Dolphin: that writes pending changes to the disk.
    // The answer arrives in Unmounter::finished (see the constructor).
    setBusy(i18nc("@info:progress", "Unmounting the disks of %1…", m_inUse.node.target));
    m_unmounter.unmount(m_inUseVolumes);
}

// ---- Details page ------------------------------------------------------------------

QVariantMap KCMIscsi::sessionDetails(const QString &targetName, const QString &portal) const
{
    for (const SessionInfo &session : m_client.sessions()) {
        if (session.node.target != targetName || session.node.portal() != portal) {
            continue;
        }
        // Mount points are only looked up if Solid can see this computer's volumes.
        const bool mountsKnown = demoMode() || SystemState::canCheckMounts();
        QVariantList disks;
        for (const LunInfo &lun : session.luns) {
            QStringList mountPoints;
            if (demoMode()) {
                mountPoints = IscsiClient::demoMountPoints(session.node);
            } else if (mountsKnown) {
                for (const SystemState::MountedVolume &volume : SystemState::mountedVolumesOf(lun.device)) {
                    mountPoints.append(volume.mountPoint);
                }
            }
            disks.append(QVariantMap{
                {u"lun"_s, lun.lun},
                {u"device"_s, lun.devicePath()},
                {u"size"_s, KFormat().formatByteSize(double(lun.sizeBytes))},
                {u"product"_s, QString(lun.vendor + u' ' + lun.model).trimmed()},
                {u"mountPoints"_s, mountPoints},
                {u"mountsKnown"_s, mountsKnown},
            });
        }
        return {
            {u"targetName"_s, session.node.target},
            {u"portal"_s, session.node.portal()},
            {u"state"_s, SessionsModel::stateText(session.state)},
            {u"sessionId"_s, session.id},
            {u"iface"_s, session.node.iface},
            {u"disks"_s, disks},
        };
    }
    return {};
}

// ---- Remembered servers ------------------------------------------------------------

QString KCMIscsi::serverText(const QString &host, int port)
{
    // Written the way the user would type it: port only if not the default.
    const QString bracketed = host.contains(u':') ? u'[' + host + u']' : host;
    return port == 3260 ? host : bracketed + u':' + QString::number(port);
}

void KCMIscsi::rememberServer(const QString &host, int port)
{
    const QString address = serverText(host, port);
    if (!m_servers.contains(address)) {
        m_servers.append(address);
        saveServers();
    }
}

void KCMIscsi::saveServers()
{
    if (!demoMode()) {
        KConfigGroup group = KSharedConfig::openConfig(u"kcm_iscsirc"_s)->group(u"Servers"_s);
        group.writeEntry("Addresses", m_servers);
        group.sync();
    }
    Q_EMIT serversChanged();
}

void KCMIscsi::refreshServer(int row)
{
    if (row >= 0 && row < m_servers.size()) {
        discoverTargets(m_servers.at(row));
    }
}

void KCMIscsi::removeServer(int row)
{
    if (row >= 0 && row < m_servers.size()) {
        m_servers.removeAt(row);
        saveServers();
    }
}

void KCMIscsi::removeTarget(int row)
{
    const NodeRef node = m_targets.targetAt(row);
    if (busy() || node.target.isEmpty()) {
        return;
    }
    if (m_targets.index(row).data(TargetsModel::ConnectedRole).toBool()) {
        showError(i18nc("@info", "Disconnect from %1 before removing it.", node.target));
        return;
    }
    clearMessages();
    setBusy(i18nc("@info:progress", "Removing %1…", node.target));
    m_client.forgetNode(node);
}

void KCMIscsi::onFinished(IscsiClient::Operation operation, const NodeRef &node)
{
    setIdle();
    switch (operation) {
    case IscsiClient::Operation::Connect:
        showInfo(i18nc("@info",
                       "Connected to %1. Its disks now appear in Dolphin and in the Disks & Devices widget. It will reconnect automatically "
                       "whenever this computer starts, until you disconnect it here.",
                       node.target));
        break;
    case IscsiClient::Operation::Disconnect:
        if (!m_stillMounted.isEmpty()) {
            // "Disconnect Anyway" could not unmount everything first: say so plainly.
            showError(i18nc("@info %2 is a list of folders",
                            "Disconnected from %1, but it could not be unmounted first from: %2. Programs that were using it may have lost "
                            "unsaved changes. Check the disk for errors the next time you connect it.",
                            node.target,
                            m_stillMounted.join(u", "_s)));
            m_stillMounted.clear();
            break;
        }
        showInfo(i18nc("@info", "Disconnected from %1. It will not reconnect when this computer starts.", node.target));
        break;
    case IscsiClient::Operation::Forget:
        m_targets.removeTarget(node);
        showInfo(i18nc("@info", "Removed %1 from this computer.", node.target));
        break;
    case IscsiClient::Operation::Discover:
        break; // handled by onDiscovered()
    }
}

void KCMIscsi::openInPartitionManager(const QString &devicePath)
{
    const QString program = QStandardPaths::findExecutable(u"partitionmanager"_s);
    if (!program.isEmpty() && devicePath.startsWith(u"/dev/"_s)) {
        QProcess::startDetached(program, {u"--device"_s, devicePath});
    }
}

void KCMIscsi::openInDolphin(const QString &devicePath)
{
    openDisk(devicePath, u"dolphin"_s);
}

void KCMIscsi::openInFilelight(const QString &devicePath)
{
    openDisk(devicePath, u"filelight"_s);
}

// Shared by Open in Dolphin and Open in Filelight: both need the disk mounted.
void KCMIscsi::openDisk(const QString &devicePath, const QString &program)
{
    if (busy() || !devicePath.startsWith(u"/dev/"_s)) {
        return;
    }
    const auto fileSystems = SystemState::fileSystemsOf(QFileInfo(devicePath).fileName());
    if (fileSystems.isEmpty()) {
        showError(i18nc("@info",
                        "This disk has no file system that can be opened. If it is new, create one in Partition Manager first. "
                        "If it is encrypted, unlock it in Dolphin."));
        return;
    }
    m_openWith = program;
    // Already mounted: just open it.
    for (const SystemState::MountedVolume &fileSystem : fileSystems) {
        if (!fileSystem.mountPoint.isEmpty()) {
            launchApp(fileSystem.mountPoint);
            return;
        }
    }
    // Mount every file system on the disk (as clicking it in Dolphin would), then open the first.
    // The answer arrives in Mounter::finished (see the constructor).
    QStringList udis;
    for (const SystemState::MountedVolume &fileSystem : fileSystems) {
        udis.append(fileSystem.udi);
    }
    clearMessages();
    setBusy(i18nc("@info:progress", "Mounting %1…", devicePath));
    m_mounter.mount(udis);
}

void KCMIscsi::launchApp(const QString &folder)
{
    const QString program = QStandardPaths::findExecutable(m_openWith);
    // A mount point is always a full path, so it starts with "/" and can never be read as an option.
    if (program.isEmpty() || !folder.startsWith(u'/')) {
        return;
    }
    if (m_openWith == u"dolphin"_s) {
        QProcess::startDetached(program, {u"--new-window"_s, u"--"_s, folder});
    } else {
        // Filelight scans the first argument it is given, whatever it is, so no "--" here.
        QProcess::startDetached(program, {folder});
    }
}

// ---- Failures -------------------------------------------------------------------

void KCMIscsi::onFailed(IscsiClient::Operation operation, IscsiClient::Failure failure, int exitCode, const QString &details)
{
    using Op = IscsiClient::Operation;
    using F = IscsiClient::Failure;

    m_quickConnect = false;
    m_stillMounted.clear();
    setIdle();
    // Details come from KAuth, never from iscsiadm's output, so they hold no settings or passwords.
    qCDebug(KISCSI_KCM) << "Operation failed:" << operation << failure << exitCode << details;

    switch (failure) {
    case F::Cancelled:
        showInfo(i18nc("@info", "The password dialog was closed, so nothing was changed."));
        return;
    case F::NotAuthorized:
        showError(i18nc("@info", "Administrator rights are needed for this, and they were not granted."));
        return;
    case F::HelperMissing:
        showError(i18nc("@info", "The part of this page that runs with administrator rights is not installed, so nothing can be changed."));
        return;
    case F::NotInstalled:
        showError(i18nc("@info", "The iSCSI tools (iscsiadm) are not installed. Install the “open-iscsi” or “iscsi-initiator-utils” package."));
        return;
    case F::TimedOut:
        showError(i18nc("@info", "The storage server did not answer in time. Check the address, and that the server is switched on and reachable."));
        return;
    case F::StillConnected:
        showError(i18nc("@info", "Disconnect from this target before removing it."));
        return;
    case F::Iscsiadm:
    case F::Other:
        break;
    }

    // iscsiadm exit codes, from "EXIT STATUS" in `man iscsiadm`.
    QString reason;
    switch (exitCode) {
    case 4: // ISCSI_ERR_TRANS: could not connect
    case 8: // ISCSI_ERR_TRANS_TIMEOUT
    case 11: // ISCSI_ERR_PDU_TIMEOUT
    case 23: // ISCSI_ERR_HOST_NOT_FOUND
        reason = i18nc("@info", "The storage server could not be reached. Check the address, and that the server is switched on and reachable.");
        break;
    case 24: // ISCSI_ERR_LOGIN_AUTH_FAILED
        reason = i18nc("@info", "The server asks for a user name and password (CHAP). This prototype does not support passwords yet.");
        break;
    case 5: // ISCSI_ERR_LOGIN
    case 19: // ISCSI_ERR_FATAL_LOGIN
        reason = i18nc("@info", "The server refused the connection. On the server, check that this computer is allowed to use this target.");
        break;
    case 12: // ISCSI_ERR_TRANS_NOT_FOUND
    case 18: // ISCSI_ERR_ISCSID_COMM_ERR
    case 20: // ISCSI_ERR_ISCSID_NOTCONN
        reason = i18nc("@info", "The iSCSI service (iscsid) is not running on this computer.");
        break;
    default:
        if (failure == F::Iscsiadm) {
            reason = i18nc("@info", "iscsiadm reported error %1.", exitCode);
        } else if (!details.isEmpty()) {
            // KAuth's own wording (never iscsiadm output, so no settings or passwords).
            reason = i18nc("@info %1 is a technical error message", "Something unexpected went wrong: %1", details);
        } else {
            reason = i18nc("@info", "Something unexpected went wrong.");
        }
        break;
    }

    switch (operation) {
    case Op::Discover:
        showError(i18nc("@info %1 is the reason", "Searching for targets failed. %1", reason));
        break;
    case Op::Connect:
        showError(i18nc("@info %1 is the reason", "Connecting failed. %1", reason));
        break;
    case Op::Disconnect:
        showError(i18nc("@info %1 is the reason", "Disconnecting failed. %1", reason));
        break;
    case Op::Forget:
        showError(i18nc("@info %1 is the reason", "Removing the target failed. %1", reason));
        break;
    }
}

#include "kcm_iscsi.moc"
