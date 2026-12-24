// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "nodeoperations.h"
#include "nodevalidation.h"

#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>

using namespace Qt::StringLiterals;

namespace KIscsi::NodeOperations
{

namespace
{

/// Discovery output larger than this is cut off (256 targets need far less).
constexpr qsizetype MaxOutputBytes = 1024 * 1024;

/// "addr:port", IPv6 in brackets, as iscsiadm's -p expects.
QString hostPort(const QString &host, int port)
{
    const QString h = host.contains(u':') ? u'[' + host + u']' : host;
    return h + u':' + QString::number(port);
}

/**
 * Selects one saved record. The portal group tag is left out on purpose: a
 * record created with "-o new" has none, and target + portal + interface is
 * already unique. ("--" is not needed: no validated value can start with '-'.)
 */
QStringList nodeSelector(const NodeRef &node)
{
    return {u"-m"_s, u"node"_s, u"-T"_s, node.target, u"-p"_s, node.portal(), u"-I"_s, node.iface};
}

struct RunResult {
    bool started = false;
    bool timedOut = false;
    int exitCode = -1;
};

/// Run iscsiadm. Its output is thrown away unless @p output is given (discovery only).
RunResult runIscsiadm(const QString &program, const QStringList &arguments, int timeoutMs, QByteArray *output = nullptr)
{
    QProcess process;
    process.setProgram(program);
    process.setArguments(arguments);
    // Clean environment: nothing inherited from the (unprivileged) caller.
    QProcessEnvironment env;
    env.insert(u"LC_ALL"_s, u"C"_s);
    process.setProcessEnvironment(env);
    process.setStandardInputFile(QProcess::nullDevice());
    // Record output can contain settings such as CHAP passwords: never keep it.
    if (!output) {
        process.setStandardOutputFile(QProcess::nullDevice());
    }
    process.setStandardErrorFile(QProcess::nullDevice());

    RunResult result;
    process.start();
    if (!process.waitForStarted(RecordTimeoutMs)) {
        return result;
    }
    result.started = true;
    if (!process.waitForFinished(timeoutMs)) {
        result.timedOut = true;
        process.kill();
        process.waitForFinished(1000);
        return result;
    }
    if (process.exitStatus() == QProcess::NormalExit) {
        result.exitCode = process.exitCode();
    }
    if (output) {
        *output = process.readAllStandardOutput().left(MaxOutputBytes);
    }
    return result;
}

/// Turn a finished (or failed) iscsiadm run into a Result.
Result toResult(const RunResult &run)
{
    Result result;
    if (!run.started) {
        result.problem = Problem::CouldNotStart;
    } else if (run.timedOut) {
        result.problem = Problem::TimedOut;
    } else if (run.exitCode != 0) {
        result.problem = Problem::ExitCode;
        result.exitCode = run.exitCode;
    }
    return result;
}

bool finishedWith(const RunResult &run, int exitCode)
{
    return run.started && !run.timedOut && run.exitCode == exitCode;
}

bool isUsableProgram(const QString &program)
{
    const QFileInfo info(program);
    return info.isAbsolute() && info.isFile() && info.isExecutable();
}

/// Checks shared by every operation: valid input, and iscsiadm present.
bool checkInput(bool inputValid, const QString &iscsiadm, Result *result)
{
    if (!inputValid) {
        result->problem = Problem::InvalidRequest;
        return false;
    }
    if (!isUsableProgram(iscsiadm)) {
        result->problem = Problem::NotInstalled;
        return false;
    }
    return true;
}

} // namespace

// ---- Result <-> KAuth reply data ------------------------------------------------

QVariantMap Result::toVariantMap() const
{
    QVariantList targets;
    for (const NodeRef &node : found) {
        targets.append(node.toVariantMap());
    }
    return {{u"problem"_s, int(problem)}, {u"exitCode"_s, exitCode}, {u"found"_s, targets}};
}

Result Result::fromVariantMap(const QVariantMap &map)
{
    Result result;
    bool ok = false;
    const int problem = map.value(u"problem"_s).toInt(&ok);
    result.problem = (ok && problem >= int(Problem::None) && problem <= int(Problem::StillConnected)) ? Problem(problem) : Problem::InvalidRequest;
    result.exitCode = map.value(u"exitCode"_s).toInt();
    const QVariantList targets = map.value(u"found"_s).toList();
    for (const QVariant &entry : targets) {
        const NodeRef node = NodeRef::fromVariantMap(entry.toMap());
        if (Validation::isValidNode(node)) {
            result.found.append(node);
        }
    }
    return result;
}

// ---- Argument lists ---------------------------------------------------------------

QString findIscsiadm()
{
    // Fixed list only: the helper must not consult the caller's PATH.
    const QStringList candidates = {u"/usr/sbin/iscsiadm"_s, u"/usr/bin/iscsiadm"_s, u"/sbin/iscsiadm"_s};
    for (const QString &candidate : candidates) {
        if (isUsableProgram(candidate)) {
            return candidate;
        }
    }
    return {};
}

QStringList discoverArguments(const QString &host, int port)
{
    return {u"-m"_s, u"discoverydb"_s, u"-t"_s, u"sendtargets"_s, u"-p"_s, hostPort(host, port), u"-o"_s, u"nonpersistent"_s, u"--discover"_s};
}

QStringList showArguments(const NodeRef &node)
{
    return nodeSelector(node);
}

QStringList createArguments(const NodeRef &node)
{
    return nodeSelector(node) + QStringList{u"-o"_s, u"new"_s};
}

QStringList loginArguments(const NodeRef &node)
{
    return nodeSelector(node) + QStringList{u"--login"_s};
}

QStringList logoutArguments(const NodeRef &node)
{
    return nodeSelector(node) + QStringList{u"--logout"_s};
}

QStringList startupArguments(const NodeRef &node, bool automatic)
{
    return nodeSelector(node) + QStringList{u"-o"_s, u"update"_s, u"-n"_s, u"node.startup"_s, u"-v"_s, automatic ? u"automatic"_s : u"manual"_s};
}

QStringList deleteArguments(const NodeRef &node)
{
    return nodeSelector(node) + QStringList{u"-o"_s, u"delete"_s};
}

// ---- Discovery output -------------------------------------------------------------

QList<NodeRef> parseDiscoveryOutput(const QByteArray &output)
{
    QList<NodeRef> found;
    const QList<QByteArray> lines = output.split('\n');
    for (const QByteArray &rawLine : lines) {
        if (found.size() >= MaxFoundTargets) {
            break;
        }
        // "10.0.0.5:3260,1 iqn.2005-10.org.example:disk1" or "[fd00::5]:3260,1 iqn...".
        const QString line = QString::fromLatin1(rawLine).trimmed();
        const qsizetype space = line.indexOf(u' ');
        const qsizetype comma = line.lastIndexOf(u',', space);
        if (space < 0 || comma < 0) {
            continue;
        }
        const QString hostAndPort = line.left(comma);
        NodeRef node;
        node.target = line.mid(space + 1).trimmed();

        bool tpgtOk = false;
        node.tpgt = line.mid(comma + 1, space - comma - 1).toInt(&tpgtOk);

        qsizetype portColon = -1;
        if (hostAndPort.startsWith(u'[')) {
            const qsizetype close = hostAndPort.indexOf(u']');
            node.address = close < 0 ? QString() : hostAndPort.mid(1, close - 1);
            portColon = close + 1;
        } else {
            portColon = hostAndPort.lastIndexOf(u':');
            node.address = hostAndPort.left(portColon);
        }
        if (portColon <= 0 || portColon >= hostAndPort.size() || hostAndPort.at(portColon) != u':') {
            continue;
        }
        bool portOk = false;
        node.port = hostAndPort.mid(portColon + 1).toInt(&portOk);

        // Validation rejects anything odd: hostnames, control characters, out-of-range numbers.
        if (tpgtOk && portOk && Validation::isValidNode(node) && !found.contains(node)) {
            found.append(node);
        }
    }
    return found;
}

// ---- Initiator name -----------------------------------------------------------------

QString readInitiatorName(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    // The file is a few lines: comments, and "InitiatorName=iqn....". Read at most 64 KiB.
    const QList<QByteArray> lines = file.read(64 * 1024).split('\n');
    for (const QByteArray &rawLine : lines) {
        const QString line = QString::fromLatin1(rawLine).trimmed();
        if (line.startsWith(u"InitiatorName="_s)) {
            const QString name = line.mid(QStringLiteral("InitiatorName=").size()).trimmed();
            return Validation::isValidTargetName(name) ? name : QString();
        }
    }
    return {};
}

// ---- The four operations ------------------------------------------------------------

Result discover(const QString &host, int port, const QString &iscsiadm)
{
    Result result;
    const bool valid = Validation::isValidHost(host) && port >= 1 && port <= 65535;
    if (!checkInput(valid, iscsiadm, &result)) {
        return result;
    }
    QByteArray output;
    const RunResult run = runIscsiadm(iscsiadm, discoverArguments(host, port), DiscoveryTimeoutMs, &output);
    if (finishedWith(run, ExitCode::NoRecords)) {
        return {}; // the server answered but offers no targets to this computer
    }
    result = toResult(run);
    if (result.ok()) {
        result.found = parseDiscoveryOutput(output);
    }
    return result;
}

Result connectNode(const NodeRef &node, const QString &iscsiadm)
{
    Result result;
    if (!checkInput(Validation::isValidNode(node), iscsiadm, &result)) {
        return result;
    }

    // 1. Create the saved record, but only if it does not exist yet: "-o new"
    //    would overwrite an existing record's settings (such as a CHAP password).
    const RunResult show = runIscsiadm(iscsiadm, showArguments(node), RecordTimeoutMs);
    const bool created = finishedWith(show, ExitCode::NoRecords);
    if (created) {
        const RunResult create = runIscsiadm(iscsiadm, createArguments(node), RecordTimeoutMs);
        if (!finishedWith(create, 0)) {
            return toResult(create);
        }
    } else if (!finishedWith(show, 0)) {
        return toResult(show);
    }

    // 2. Log in. "Already logged in" counts as success.
    const RunResult login = runIscsiadm(iscsiadm, loginArguments(node), LoginTimeoutMs);
    if (!finishedWith(login, 0) && !finishedWith(login, ExitCode::SessionExists)) {
        if (created) {
            // Don't leave a record behind that would try to connect at every startup.
            runIscsiadm(iscsiadm, deleteArguments(node), RecordTimeoutMs);
        }
        return toResult(login);
    }

    // 3. Only now that it works: reconnect at every startup (like Windows Favorite Targets).
    return toResult(runIscsiadm(iscsiadm, startupArguments(node, true), RecordTimeoutMs));
}

Result disconnectNode(const NodeRef &node, const QString &iscsiadm)
{
    Result result;
    if (!checkInput(Validation::isValidNode(node), iscsiadm, &result)) {
        return result;
    }
    // 1. Log out. "No such session" counts as success: it is already disconnected.
    const RunResult logout = runIscsiadm(iscsiadm, logoutArguments(node), RecordTimeoutMs);
    if (!finishedWith(logout, 0) && !finishedWith(logout, ExitCode::NoRecords)) {
        return toResult(logout);
    }
    // 2. Stay disconnected after a restart. A missing record is fine too.
    const RunResult startup = runIscsiadm(iscsiadm, startupArguments(node, false), RecordTimeoutMs);
    if (finishedWith(startup, ExitCode::NoRecords)) {
        return {};
    }
    return toResult(startup);
}

Result forgetNode(const NodeRef &node, const QString &iscsiadm, const SysfsSessionReader &sysfs)
{
    Result result;
    if (!checkInput(Validation::isValidNode(node), iscsiadm, &result)) {
        return result;
    }
    // iscsiadm would log out first; we refuse instead, so a disk is never pulled away by "Forget".
    if (sysfs.hasActiveSession(node)) {
        result.problem = Problem::StillConnected;
        return result;
    }
    const RunResult run = runIscsiadm(iscsiadm, deleteArguments(node), RecordTimeoutMs);
    if (finishedWith(run, ExitCode::NoRecords)) {
        return {}; // already gone
    }
    return toResult(run);
}

} // namespace KIscsi::NodeOperations
