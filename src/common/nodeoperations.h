// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include "iscsitypes.h"
#include "sysfssessions.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

/**
 * Everything the root KAuth helper does, as plain `iscsiadm` commands.
 *
 * Kept out of the helper's main file so it can be unit-tested with a fake
 * iscsiadm and a fake sysfs tree. The helper passes the real paths.
 *
 * The four operations, and the exact commands they run (PLAN.md section 3a):
 *
 *   discover    iscsiadm -m discoverydb -t sendtargets -p HOST:PORT -o nonpersistent --discover
 *               ("nonpersistent": only list the targets, save nothing)
 *   connect     iscsiadm -m node -T TARGET -p ADDR:PORT -I IFACE            (does a record exist?)
 *               iscsiadm -m node -T TARGET -p ADDR:PORT -I IFACE -o new     (only if it does not)
 *               iscsiadm -m node -T TARGET -p ADDR:PORT -I IFACE --login
 *               iscsiadm -m node ... -o update -n node.startup -v automatic (reconnect at startup)
 *   disconnect  iscsiadm -m node ... --logout
 *               iscsiadm -m node ... -o update -n node.startup -v manual    (stay off after restart)
 *   forget      iscsiadm -m node ... -o delete                              (refused while connected)
 *
 * Security rules:
 *  - every input is validated before anything runs
 *  - iscsiadm is run by absolute path with an argument list (never a shell)
 *  - the environment is cleared, each call has a timeout
 *  - the only setting ever written is node.startup, to a hardcoded value
 *  - iscsiadm's output is never logged or passed on, except discovery's
 *    target list, which is parsed and validated line by line
 */
namespace KIscsi::NodeOperations
{

/// Most targets one discovery may return; the rest are ignored.
constexpr int MaxFoundTargets = 256;

// Timeouts per kind of call. Logging in can take long: Fedora's defaults retry
// a failed login 8 times with a 15 second timeout each.
constexpr int RecordTimeoutMs = 15000; ///< reading or changing a saved record, logging out
constexpr int DiscoveryTimeoutMs = 60000;
constexpr int LoginTimeoutMs = 150000;

/// open-iscsi exit codes we act on (see "EXIT STATUS" in `man iscsiadm`).
namespace ExitCode
{
constexpr int SessionExists = 15; ///< ISCSI_ERR_SESS_EXISTS: already logged in
constexpr int NoRecords = 21; ///< ISCSI_ERR_NO_OBJS_FOUND: no such record or session
}

/// Why an operation did not succeed. The client turns this into a translated message.
enum class Problem {
    None = 0,
    InvalidRequest = 1, ///< bad input; nothing was run
    NotInstalled = 2, ///< iscsiadm was not found
    CouldNotStart = 3, ///< iscsiadm could not be started
    TimedOut = 4, ///< iscsiadm did not finish in time and was stopped
    ExitCode = 5, ///< iscsiadm failed; see Result::exitCode
    StillConnected = 6, ///< forget was refused because the target is connected
};

struct Result {
    Problem problem = Problem::None;
    int exitCode = 0; ///< iscsiadm's exit code when problem == ExitCode
    QList<NodeRef> found; ///< discover only: the targets the server offers

    bool ok() const
    {
        return problem == Problem::None;
    }

    /// How a Result travels from the helper back to the page (KAuth reply data).
    QVariantMap toVariantMap() const;
    static Result fromVariantMap(const QVariantMap &map);
};

/// Locate iscsiadm in the fixed list of system locations. Empty if not found.
QString findIscsiadm();

// The exact argument lists, public so the tests can check them.
QStringList discoverArguments(const QString &host, int port);
QStringList showArguments(const NodeRef &node);
QStringList createArguments(const NodeRef &node);
QStringList loginArguments(const NodeRef &node);
QStringList logoutArguments(const NodeRef &node);
QStringList startupArguments(const NodeRef &node, bool automatic);
QStringList deleteArguments(const NodeRef &node);

/**
 * Read discovery output: one "ADDR:PORT,TPGT TARGET" per line, IPv6 in brackets.
 * Lines that do not parse or fail validation are skipped; duplicates are dropped.
 */
QList<NodeRef> parseDiscoveryOutput(const QByteArray &output);

/**
 * This computer's iSCSI name (the "initiator name" servers use in their access
 * rules), read from open-iscsi's file. Empty if the file is missing, unreadable
 * or holds nothing valid. The file is root-only, so only the helper can call this.
 */
QString readInitiatorName(const QString &path = QStringLiteral("/etc/iscsi/initiatorname.iscsi"));

/// @p host is an IP address or a DNS name, as typed by the user.
Result discover(const QString &host, int port, const QString &iscsiadm);
Result connectNode(const NodeRef &node, const QString &iscsiadm);
Result disconnectNode(const NodeRef &node, const QString &iscsiadm);
Result forgetNode(const NodeRef &node, const QString &iscsiadm, const SysfsSessionReader &sysfs);

} // namespace KIscsi::NodeOperations
