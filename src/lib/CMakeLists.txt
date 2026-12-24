# SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
# SPDX-License-Identifier: BSD-3-Clause
# AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

# Unprivileged client code used by the System Settings module.
add_library(kiscsi STATIC
    portal.cpp
    iscsiclient.cpp
    iscsiclient_demo.cpp
    systemstate.cpp
    unmounter.cpp
    mounter.cpp
    targetsmodel.cpp
    sessionsmodel.cpp
)
set_target_properties(kiscsi PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(kiscsi PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(kiscsi
    PUBLIC kiscsi_common Qt6::Core KF6::Solid
    PRIVATE Qt6::Network KF6::AuthCore KF6::CoreAddons KF6::I18n
)
