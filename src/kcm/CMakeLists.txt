# SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
# SPDX-License-Identifier: BSD-3-Clause
# AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

# Builds the System Settings module. kcmutils_add_qml_kcm() bundles every file
# under ui/ into the plugin's resources and installs it into
# plasma/kcms/systemsettings, where System Settings and kcmshell6 find it.
kcmutils_add_qml_kcm(kcm_iscsi SOURCES
    kcm_iscsi.cpp
    kcm_iscsi.h
    kcmiscsidata.cpp
    kcmiscsidata.h
)

ecm_qt_declare_logging_category(kcm_iscsi
    HEADER kiscsi_kcm_debug.h
    IDENTIFIER KISCSI_KCM
    CATEGORY_NAME kiscsi.kcm
    DESCRIPTION "KDE-ISCSI System Settings module"
    EXPORT KISCSI
)

target_link_libraries(kcm_iscsi PRIVATE
    kiscsi
    Qt6::Core
    Qt6::Qml
    KF6::ConfigCore
    KF6::CoreAddons
    KF6::I18n
    KF6::KCMUtilsCore
    KF6::KCMUtilsQuick
    Qt6::Quick
)

ecm_qt_install_logging_categories(
    EXPORT KISCSI
    FILE kiscsi.categories
    DESTINATION ${KDE_INSTALL_LOGGINGCATEGORIESDIR}
)
