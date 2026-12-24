// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include "kcmiscsidata.h"

#include "iscsiclient.h"
#include "kiscsi_kcm_debug.h"
#include "systemstate.h"

KCMIscsiData::KCMIscsiData(QObject *parent, const KPluginMetaData &metaData)
    : KCModuleData(parent)
{
    Q_UNUSED(metaData)
    // Show the page only if iscsiadm is installed. A quick file check only:
    // nothing is started just to build the settings list.
    const bool relevant = KIscsi::IscsiClient::isDemoMode() || KIscsi::SystemState::iscsiSupportInstalled();
    qCDebug(KISCSI_KCM) << "Show iSCSI page in System Settings:" << relevant;
    setRelevant(relevant);
}

#include "moc_kcmiscsidata.cpp"
