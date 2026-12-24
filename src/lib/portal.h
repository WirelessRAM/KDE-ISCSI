// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include <QString>

namespace KIscsi
{

/// What the user typed in the Quick Connect box, split into host and port.
struct PortalInput {
    QString host; ///< IPv4, IPv6 (without brackets) or a DNS name.
    int port = 3260; ///< iSCSI default port when none is given.
};

/**
 * Parse the text typed in the Quick Connect box.
 *
 * Accepted forms:
 *   192.168.1.50        192.168.1.50:3260
 *   fd00::5             [fd00::5]:3260
 *   nas.example.lan     nas.example.lan:3260
 *
 * Returns false and sets @p error (translated, for showing to the user) if
 * the text is not one of these.
 */
bool parsePortal(const QString &text, PortalInput *result, QString *error);

} // namespace KIscsi
