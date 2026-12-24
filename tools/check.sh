#!/bin/sh
# SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
# SPDX-License-Identifier: BSD-3-Clause
# AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.
#
# Local equivalent of the KDE CI pipeline. Run inside the kiscsi-dev
# Fedora 45 distrobox from the project root:
#
#   distrobox enter kiscsi-dev -- tools/check.sh
#
# Steps: configure, build, unit tests, KCM offscreen load, clang-format, REUSE.
set -eu

BUILD_DIR=${BUILD_DIR:-build}

echo "== Configure"
cmake -S . -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON >/dev/null

echo "== Build"
cmake --build "$BUILD_DIR"

echo "== Password dialog text (polkit policy must have a description and a message)"
policy=$(find build -name 'org.kde.kiscsi.helper.policy' | head -n 1)
if [ -z "$policy" ] || grep -q -e '<message></message>' -e '<description></description>' "$policy"; then
    echo "FAIL: empty or missing text in $policy (a comma in kiscsi-helper.actions empties a value)"
    exit 1
fi
echo "Policy text OK"

echo "== Unit tests"
# Tests are independent, so run them on all cores.
QT_QPA_PLATFORM=offscreen ctest --test-dir "$BUILD_DIR" --output-on-failure -j"$(nproc)"

echo "== KCM offscreen load (fails on any QML warning or error)"
# kcmshell6 has no "load and exit" mode: run it briefly, then inspect its output.
log=$(mktemp)
# A throwaway settings folder, so the check never changes the user's own settings
# (the page saves its "Storage Servers" list in ~/.config/kcm_iscsirc).
XDG_CONFIG_HOME=$(mktemp -d)
trap 'rm -rf "$XDG_CONFIG_HOME"' EXIT
export XDG_CONFIG_HOME
# QT_FORCE_STDERR_LOGGING: without a terminal, Qt logs to journald instead of stderr.
# The offscreen platform always prints a harmless propagateSizeHints() notice; drop it.
QT_PLUGIN_PATH="$PWD/$BUILD_DIR/bin" QT_QPA_PLATFORM=offscreen QT_FORCE_STDERR_LOGGING=1 \
    QT_LOGGING_RULES="kiscsi.*=true" \
    timeout 8 kcmshell6 kcm_iscsi 2>&1 | grep -v 'does not support propagateSizeHints' >"$log" || true
if grep -qiE 'qml|error|warning|not found|could not' "$log"; then
    cat "$log"
    rm -f "$log"
    echo "KCM load produced warnings or errors" >&2
    exit 1
fi
if ! grep -q 'KCM loaded' "$log"; then
    cat "$log"
    rm -f "$log"
    echo "KCM did not load" >&2
    exit 1
fi
rm -f "$log"
echo "KCM loaded cleanly"

echo "== KCM offscreen load in demo mode"
QT_PLUGIN_PATH="$PWD/$BUILD_DIR/bin" QT_QPA_PLATFORM=offscreen QT_FORCE_STDERR_LOGGING=1 KISCSI_DEMO=1 \
    QT_LOGGING_RULES="kiscsi.*=true" \
    timeout 8 kcmshell6 kcm_iscsi 2>&1 | grep -v 'does not support propagateSizeHints' >"$log" || true
if grep -qiE 'qml|error|warning|not found|could not' "$log" || ! grep -q 'demo mode' "$log"; then
    cat "$log"
    rm -f "$log"
    echo "KCM demo mode load failed" >&2
    exit 1
fi
rm -f "$log"
echo "KCM (demo mode) loaded cleanly"

echo "== clang-format"
# .clang-format is generated in the source root by ECM's KDEClangFormat at configure time.
find src autotests -name '*.cpp' -o -name '*.h' | xargs clang-format --dry-run --Werror
echo "Formatting OK"

echo "== REUSE"
reuse lint -q && echo "REUSE compliant"

echo "All checks passed."
