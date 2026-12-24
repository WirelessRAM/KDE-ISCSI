// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

/**
 * Demo mode for IscsiClient (KISCSI_DEMO=1).
 *
 * Lets anyone click through the whole page without a storage server, and lets
 * screenshots be taken without showing real machine details. It never runs
 * the helper, never reads /sys and never changes anything on the computer.
 * All names and addresses are made up; 192.0.2.0/24 is reserved for examples.
 */

#include "iscsiclient.h"

#include <QHostAddress>

using namespace Qt::StringLiterals;

namespace KIscsi
{

namespace
{
/// Pretend network delay, so busy indicators can be seen.
constexpr int DemoDelayMs = 800;

/// One made-up 100 GiB disk for a demo session.
LunInfo demoDisk(int index)
{
    return {0, u"sd"_s + QChar(u'x' + index), 100ull * 1024 * 1024 * 1024, u"DEMO"_s, u"Virtual Disk"_s};
}
} // namespace

QStringList IscsiClient::demoMountPoints(const NodeRef &node)
{
    return node.target == u"iqn.2026-12.org.example.demo:single" ? QStringList{u"/mnt/demo"_s} : QStringList{};
}

void IscsiClient::demoDiscover(const QString &host, int port)
{
    // Real discovery returns IP addresses; use the typed one if it is an IP, else an example address.
    const QString address = QHostAddress(host).isNull() ? u"192.0.2.10"_s : host;
    QTimer::singleShot(DemoDelayMs, this, [this, host, port, address]() {
        // 192.0.2.11 offers a single target, to show Quick Connect connecting straight away.
        // Any other server offers two, so the user has to choose.
        const QList<NodeRef> targets = address == u"192.0.2.11" ? QList<NodeRef>{{u"iqn.2026-12.org.example.demo:single"_s, address, port, 1, u"default"_s}}
                                                                : QList<NodeRef>{
                                                                      {u"iqn.2026-12.org.example.demo:vm-storage"_s, address, port, 1, u"default"_s},
                                                                      {u"iqn.2026-12.org.example.demo:backups"_s, address, port, 1, u"default"_s},
                                                                  };
        Q_EMIT discovered(host, port, targets);
    });
}

void IscsiClient::demoRun(Operation operation, const NodeRef &node)
{
    QTimer::singleShot(DemoDelayMs, this, [this, operation, node]() {
        if (operation == Operation::Connect) {
            SessionInfo session;
            session.id = u"session"_s + QString::number(m_sessions.size() + 1);
            session.node = node;
            session.state = u"LOGGED_IN"_s;
            session.luns = {demoDisk(int(m_sessions.size()))};
            m_sessions.append(session);
            Q_EMIT sessionsChanged();
        } else if (operation == Operation::Disconnect) {
            m_sessions.removeIf([&node](const SessionInfo &s) {
                return s.node.target == node.target && s.node.address == node.address && s.node.port == node.port;
            });
            Q_EMIT sessionsChanged();
        }
        Q_EMIT finished(operation, node);
    });
}

} // namespace KIscsi
