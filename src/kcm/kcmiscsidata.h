// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#pragma once

#include <KCModuleData>
#include <KPluginMetaData>

/**
 * Tells System Settings whether the iSCSI page applies to this computer.
 *
 * System Settings creates this small object before showing its list of
 * pages, and hides pages that report "not relevant". Here, relevant means
 * the iSCSI tools are installed (see SystemState::iscsiSupportInstalled()),
 * so people who don't use iSCSI never see the page.
 *
 * Demo mode (KISCSI_DEMO=1) always shows the page.
 */
class KCMIscsiData : public KCModuleData
{
    Q_OBJECT

public:
    KCMIscsiData(QObject *parent, const KPluginMetaData &metaData);
};
