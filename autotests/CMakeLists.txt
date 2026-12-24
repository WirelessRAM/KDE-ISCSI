# SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
# SPDX-License-Identifier: BSD-3-Clause
# AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

include(ECMAddTests)

# Smoke test: the built KCM plugin has valid metadata and can be instantiated.
ecm_add_test(kcmplugintest.cpp
    TEST_NAME kcmplugintest
    LINK_LIBRARIES Qt6::Test KF6::CoreAddons KF6::KCMUtilsCore KF6::KCMUtilsQuick
)
# Point the test at the plugin file in the build tree (no install needed).
target_compile_definitions(kcmplugintest PRIVATE KCM_PLUGIN_FILE="$<TARGET_FILE:kcm_iscsi>")
add_dependencies(kcmplugintest kcm_iscsi)

# Code the root helper relies on: input validation, iscsiadm calls (with a fake iscsiadm), sysfs reading.
ecm_add_tests(validationtest.cpp nodeoperationstest.cpp sysfstest.cpp
    LINK_LIBRARIES Qt6::Test kiscsi_common
)

# Client side: Quick Connect input parsing, the two UI lists, sorting the helper's answers, read-only system checks.
ecm_add_tests(portaltest.cpp modelstest.cpp systemstatetest.cpp
    LINK_LIBRARIES Qt6::Test kiscsi KF6::AuthCore
)

# End-to-end click-through of the page in demo mode (QML loaded, fails on any warning).
ecm_add_test(flowtest.cpp
    TEST_NAME flowtest
    LINK_LIBRARIES Qt6::Test Qt6::Qml Qt6::Quick KF6::CoreAddons KF6::KCMUtilsQuick
)
target_compile_definitions(flowtest PRIVATE KCM_PLUGIN_FILE="$<TARGET_FILE:kcm_iscsi>")
add_dependencies(flowtest kcm_iscsi)
set_tests_properties(flowtest PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KISCSI_DEMO=1")
