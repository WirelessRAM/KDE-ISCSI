// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include "iscsitypes.h"

#include <QString>

/**
 * Input validation for node references.
 *
 * This code runs in the root KAuth helper, so it is deliberately strict and
 * has no dependencies beyond QtCore/QtNetwork. It is also used on the client
 * side to fail early with a clear message. See PLAN.md section 3a.
 */
namespace KIscsi::Validation
{

/// RFC 3720 maximum length of an iSCSI name, in bytes.
constexpr int MaxTargetNameBytes = 223;
constexpr int MaxIfaceNameLength = 64;

/**
 * Target names: 1–223 bytes of [A-Za-z0-9._:-], not starting with '-'.
 * Looser than strict IQN/EUI syntax (real targets don't always comply),
 * but blocks option injection and shell/control characters.
 */
bool isValidTargetName(const QString &name, QString *error = nullptr);

/// IPv4 or IPv6 *literal* only (no hostnames, no brackets, no scope IDs).
bool isValidIpLiteral(const QString &address, QString *error = nullptr);

/// A DNS name (RFC 1123): dot-separated labels of letters, digits and '-', at most 253 characters.
bool isValidHostName(const QString &name, QString *error = nullptr);

/// What may be looked up with discovery: an IP literal or a DNS name.
bool isValidHost(const QString &host, QString *error = nullptr);

/// [A-Za-z0-9._-], 1–64 characters, not starting with '-'.
bool isValidIfaceName(const QString &iface, QString *error = nullptr);

/// All fields of a node: target, address, port 1–65535, tpgt 0–65535, iface.
bool isValidNode(const NodeRef &node, QString *error = nullptr);

} // namespace KIscsi::Validation
