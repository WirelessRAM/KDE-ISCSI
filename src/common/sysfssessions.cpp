// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "sysfssessions.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace KIscsi
{

SysfsSessionReader::SysfsSessionReader(const QString &sysfsRoot)
    : m_root(sysfsRoot)
{
}

QString SysfsSessionReader::readAttribute(const QString &path) const
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    // sysfs attributes are small; cap the read defensively.
    return QString::fromUtf8(file.read(4096)).trimmed();
}

QList<LunInfo> SysfsSessionReader::readLuns(const QString &sessionDir) const
{
    // Layout: sessionN/device/target<H>:<C>:<T>/<H>:<C>:<T>:<L>/block/<dev>
    static const QRegularExpression scsiAddress(u"^\\d+:\\d+:\\d+:(\\d+)$"_s);

    QList<LunInfo> luns;
    const QDir deviceDir(sessionDir + u"/device"_s);
    const auto targets = deviceDir.entryList({u"target*"_s}, QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &target : targets) {
        const QDir targetDir(deviceDir.filePath(target));
        const auto lunDirs = targetDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &lunDir : lunDirs) {
            const auto match = scsiAddress.match(lunDir);
            if (!match.hasMatch()) {
                continue;
            }
            const QString lunPath = targetDir.filePath(lunDir);
            const auto blocks = QDir(lunPath + u"/block"_s).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
            if (blocks.isEmpty()) {
                continue; // LUN without a block device (e.g. not a disk) – nothing to show.
            }
            LunInfo lun;
            lun.lun = match.captured(1).toInt();
            lun.device = blocks.constFirst();
            lun.vendor = readAttribute(lunPath + u"/vendor"_s);
            lun.model = readAttribute(lunPath + u"/model"_s);
            // /sys/class/block/<dev>/size is always in 512-byte sectors.
            lun.sizeBytes = readAttribute(m_root + u"/class/block/"_s + lun.device + u"/size"_s).toULongLong() * 512;
            luns.append(lun);
        }
    }
    std::sort(luns.begin(), luns.end(), [](const LunInfo &a, const LunInfo &b) {
        return a.lun < b.lun;
    });
    return luns;
}

QList<SessionInfo> SysfsSessionReader::sessions() const
{
    static const QRegularExpression sessionName(u"^session(\\d+)$"_s);

    QList<SessionInfo> result;
    const QDir classDir(m_root + u"/class/iscsi_session"_s);
    const auto entries = classDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &entry : entries) {
        const auto match = sessionName.match(entry);
        if (!match.hasMatch()) {
            continue;
        }
        const QString dir = classDir.filePath(entry);
        SessionInfo session;
        session.id = entry;
        session.state = readAttribute(dir + u"/state"_s);
        session.node.target = readAttribute(dir + u"/targetname"_s);
        session.node.tpgt = readAttribute(dir + u"/tpgt"_s).toInt();
        const QString iface = readAttribute(dir + u"/ifacename"_s);
        if (!iface.isEmpty()) {
            session.node.iface = iface;
        }
        // Connection 0 of session N is "connectionN:0".
        const QString conn = m_root + u"/class/iscsi_connection/connection"_s + match.captured(1) + u":0"_s;
        session.node.address = readAttribute(conn + u"/persistent_address"_s);
        const int port = readAttribute(conn + u"/persistent_port"_s).toInt();
        if (port > 0) {
            session.node.port = port;
        }
        session.luns = readLuns(dir);
        result.append(session);
    }
    return result;
}

bool SysfsSessionReader::hasActiveSession(const NodeRef &node) const
{
    const auto all = sessions();
    return std::any_of(all.cbegin(), all.cend(), [&node](const SessionInfo &s) {
        return s.node.target == node.target && s.node.address == node.address && s.node.port == node.port && s.state != QLatin1String("FREE");
    });
}

} // namespace KIscsi
