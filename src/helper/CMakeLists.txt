# SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
# SPDX-License-Identifier: BSD-3-Clause
# AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

# Root KAuth helper. Keep this target small: it links only kiscsi_common and KAuthCore.
add_executable(kiscsi_helper kiscsihelper.cpp kiscsihelper.h)
target_link_libraries(kiscsi_helper PRIVATE kiscsi_common KF6::AuthCore)

install(TARGETS kiscsi_helper DESTINATION ${KAUTH_HELPER_INSTALL_DIR})
kauth_install_helper_files(kiscsi_helper org.kde.kiscsi.helper root)
kauth_install_actions(org.kde.kiscsi.helper kiscsi-helper.actions)
