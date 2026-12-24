// SPDX-FileCopyrightText: 2026 KiISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include "iscsiclient.h"
#include "iscsitypes.h"
#include "mounter.h"
#include "sessionsmodel.h"
#include "targetsmodel.h"
#include "unmounter.h"

#include <KQuickConfigModule>

/**
 * The iSCSI page in System Settings.
 *
 * This class is the glue between the QML page (ui/main.qml) and the client
 * library: it owns the two lists, runs the Quick Connect steps in order, and
 * turns failures into short messages a non-expert can act on.
 *
 * Only one operation runs at a time (the "busy" property). That keeps the
 * flow easy to follow, and iSCSI operations are rare enough that nobody
 * needs to run two at once.
 */
class KCMIscsi : public KQuickConfigModule
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel *targets READ targets CONSTANT)
    Q_PROPERTY(QAbstractItemModel *sessions READ sessions CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString busyText READ busyText NOTIFY busyChanged)
    Q_PROPERTY(bool demoMode READ demoMode CONSTANT)
    Q_PROPERTY(bool partitionManagerAvailable READ partitionManagerAvailable CONSTANT)
    Q_PROPERTY(bool dolphinAvailable READ dolphinAvailable CONSTANT)
    Q_PROPERTY(QString errorText READ errorText NOTIFY messagesChanged)
    Q_PROPERTY(QString infoText READ infoText NOTIFY messagesChanged)

public:
    KCMIscsi(QObject *parent, const KPluginMetaData &metaData);

    QAbstractItemModel *targets();
    QAbstractItemModel *sessions();
    bool busy() const;
    QString busyText() const;
    bool demoMode() const;
    bool partitionManagerAvailable() const;
    bool dolphinAvailable() const;
    QString errorText() const;
    QString infoText() const;

    /// Ask the server which targets it offers and list them. Connects to nothing.
    Q_INVOKABLE void discoverTargets(const QString &portalText);
    /// Like discoverTargets(), but if the server offers exactly one target, connect to it.
    Q_INVOKABLE void quickConnect(const QString &portalText);
    Q_INVOKABLE void connectTarget(int row);
    /// Disconnect, unless a disk is in use (then diskInUse() is emitted instead).
    Q_INVOKABLE void disconnectSession(int row);
    /// Answer to diskInUse(): unmount what can be unmounted, then disconnect regardless.
    Q_INVOKABLE void disconnectAnyway();
    Q_INVOKABLE void removeTarget(int row);
    Q_INVOKABLE void openInPartitionManager(const QString &devicePath);
    /// Open the disk's file system in Dolphin, mounting it first if needed.
    Q_INVOKABLE void openInDolphin(const QString &devicePath);
    Q_INVOKABLE void clearMessages();

Q_SIGNALS:
    void busyChanged();
    void messagesChanged();
    /// A disk of this target is mounted; the page asks the user to unmount it first.
    void diskInUse(const QString &targetName, const QStringList &mountPoints);

private:
    void setBusy(const QString &text);
    void setIdle();
    void showError(const QString &text);
    void showInfo(const QString &text);
    void startDiscovery(const QString &portalText, bool connectIfOne);
    void onDiscovered(const QString &host, int port, const QList<KIscsi::NodeRef> &targets);
    void onFinished(KIscsi::IscsiClient::Operation operation, const KIscsi::NodeRef &node);
    void onFailed(KIscsi::IscsiClient::Operation operation, KIscsi::IscsiClient::Failure failure, int exitCode, const QString &details);
    bool isConnected(const KIscsi::NodeRef &node) const;
    void launchDolphin(const QString &folder);

    KIscsi::IscsiClient m_client;
    KIscsi::Unmounter m_unmounter;
    KIscsi::Mounter m_mounter;
    KIscsi::TargetsModel m_targets;
    KIscsi::SessionsModel m_sessions;

    QString m_busyText; ///< Empty when idle.
    QString m_errorText;
    QString m_infoText;
    // "Disconnect Anyway": the session the Disk in Use dialog is about, its mounted
    // volumes, and what could not be unmounted (reported once it is disconnected).
    KIscsi::SessionInfo m_inUse;
    QStringList m_inUseVolumes;
    QStringList m_stillMounted;
    bool m_quickConnect = false; ///< A Quick Connect is in progress: connect if exactly one target is found.
};
