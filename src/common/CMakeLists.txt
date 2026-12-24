# SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
# SPDX-License-Identifier: BSD-3-Clause
# AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

# Code shared by the root KAuth helper and the unprivileged client library.
# QtCore/QtNetwork only: keep the helper's dependency surface minimal.
add_library(kiscsi_common STATIC
    iscsitypes.cpp
    nodevalidation.cpp
    nodeoperations.cpp
    sysfssessions.cpp
)
set_target_properties(kiscsi_common PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(kiscsi_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(kiscsi_common PUBLIC Qt6::Core PRIVATE Qt6::Network)
