# SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
# SPDX-License-Identifier: BSD-3-Clause
# AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

add_subdirectory(common)   # shared by helper and client: types, validation, sysfs, iscsiadm calls
add_subdirectory(helper)   # root KAuth helper (two actions only)
add_subdirectory(lib)      # client library: helper client, list models, read-only checks
add_subdirectory(kcm)      # the System Settings page
