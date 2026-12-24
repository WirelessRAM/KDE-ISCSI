// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

#include <KCModuleData>
#include <KPluginFactory>
#include <KPluginMetaData>
#include <KQuickConfigModule>

#include <QTest>

/**
 * Checks the KCM plugin straight from the build tree, so a broken JSON file
 * or a plugin that fails to load is caught in CI before anyone opens
 * System Settings.
 */
class KcmPluginTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void metadataIsValid()
    {
        const KPluginMetaData md(QStringLiteral(KCM_PLUGIN_FILE));
        QVERIFY2(md.isValid(), qPrintable(QStringLiteral("Invalid plugin metadata in ") + QStringLiteral(KCM_PLUGIN_FILE)));
        QCOMPARE(md.pluginId(), QStringLiteral("kcm_iscsi"));
        QVERIFY(!md.name().isEmpty());
        QVERIFY(!md.description().isEmpty());
        QVERIFY(!md.iconName().isEmpty());
        // Listed under System Settings > Disks & Cameras.
        QCOMPARE(md.value(QStringLiteral("X-KDE-System-Settings-Parent-Category")), QStringLiteral("removable-storage"));
    }

    void pluginInstantiates()
    {
        const KPluginMetaData md(QStringLiteral(KCM_PLUGIN_FILE));
        const auto result = KPluginFactory::instantiatePlugin<KQuickConfigModule>(md, this);
        QVERIFY2(result.plugin, qPrintable(result.errorString));
        // Connect/disconnect apply immediately, so no Apply/Defaults buttons.
        QCOMPARE(result.plugin->buttons(), KQuickConfigModule::NoAdditionalButton);
        delete result.plugin;
    }

    void moduleDataDecidesVisibility()
    {
        // System Settings asks this object whether to show the page at all.
        // In demo mode it must always say yes; otherwise it depends on what is
        // installed, which differs between machines, so only check it loads.
        qputenv("KISCSI_DEMO", "1");
        const KPluginMetaData md(QStringLiteral(KCM_PLUGIN_FILE));
        const auto result = KPluginFactory::instantiatePlugin<KCModuleData>(md, this);
        QVERIFY2(result.plugin, qPrintable(result.errorString));
        QVERIFY(result.plugin->isRelevant());
        delete result.plugin;
        qunsetenv("KISCSI_DEMO");
    }
};

QTEST_GUILESS_MAIN(KcmPluginTest)

#include "kcmplugintest.moc"
