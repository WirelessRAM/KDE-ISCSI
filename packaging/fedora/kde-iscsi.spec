# SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
# SPDX-License-Identifier: CC0-1.0
# AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.
#
# Fedora package for the prototype, so the root helper can be installed and
# tried against a real iSCSI target. Build it with packaging/fedora/build-rpm.sh.
# Remove it again with: sudo dnf remove kde-iscsi

Name:           kde-iscsi
Version:        0.1.0
# "prototype" in the release so it is never mistaken for a real release.
Release:        0.9.prototype%{?dist}
# Earlier builds were called kiscsi; this package replaces them.
Obsoletes:      kiscsi < 0.1.0-0.9
Summary:        iSCSI page for Plasma System Settings (AI-generated prototype)

License:        GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
URL:            https://invent.kde.org/
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  ninja-build
BuildRequires:  gcc-c++
BuildRequires:  extra-cmake-modules
BuildRequires:  kf6-rpm-macros
BuildRequires:  cmake(Qt6Core)
BuildRequires:  cmake(Qt6Network)
BuildRequires:  cmake(Qt6Qml)
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  cmake(Qt6Test)
BuildRequires:  cmake(KF6Auth)
BuildRequires:  cmake(KF6Config)
BuildRequires:  cmake(KF6CoreAddons)
BuildRequires:  cmake(KF6I18n)
BuildRequires:  cmake(KF6KCMUtils)
BuildRequires:  cmake(KF6Solid)
BuildRequires:  cmake(KF6Kirigami)

# iscsiadm: the page is hidden in System Settings without it, and the helper runs it.
Requires:       iscsi-initiator-utils
# The page's QML needs these at runtime (not found automatically from libraries).
Requires:       kf6-kirigami
Requires:       kf6-kcmutils

%description
An iSCSI page for Plasma System Settings, modelled on the Windows iSCSI
Initiator: Discover Targets, Quick Connect, connected targets with their
disks, disconnect and forget.

AI-GENERATED PROTOTYPE, NOT FOR PRODUCTION USE. Claude (Anthropic's AI)
wrote this code to show KDE developers a feature request. It installs a small
helper that runs iscsiadm as root after an administrator password prompt.
Install it only on a test machine, and only to try it out.

%prep
%autosetup

%build
%cmake_kf6 -DBUILD_TESTING=ON
%cmake_build

%install
%cmake_install

%check
# The click-through test needs no display or storage server (demo mode).
export QT_QPA_PLATFORM=offscreen
%ctest

%files
%license LICENSES/*
%doc README.md PLAN.md docs/OVERVIEW.md docs/PROPOSAL.md docs/TESTING.md
# The System Settings page
%{_kf6_qtplugindir}/plasma/kcms/systemsettings/kcm_iscsi.so
%{_kf6_datadir}/applications/kcm_iscsi.desktop
%{_kf6_datadir}/qlogging-categories6/kiscsi.categories
# The root helper, and what lets KAuth/polkit start it
%{_kf6_libexecdir}/kauth/kiscsi_helper
%{_datadir}/dbus-1/system-services/org.kde.kiscsi.helper.service
%{_datadir}/dbus-1/system.d/org.kde.kiscsi.helper.conf
%{_datadir}/polkit-1/actions/org.kde.kiscsi.helper.policy

%changelog
* Thu Dec 24 2026 KDE-ISCSI Authors <noreply@example.invalid> - 0.1.0-0.9.prototype
- Rename the project to KDE-ISCSI (package kde-iscsi, replacing kiscsi)
- Credit the KDE Store project it took inspiration from
* Thu Dec 24 2026 KDE-ISCSI Authors <noreply@example.invalid> - 0.1.0-0.8.prototype
- Follow the KDE Human Interface Guidelines more closely: one "Open" menu per disk,
  click a connected target to see its details, screen-reader names, tooltips on focus
* Wed Dec 23 2026 KDE-ISCSI Authors <noreply@example.invalid> - 0.1.0-0.7.prototype
- Fix Open in Filelight: it opened Filelight without scanning the disk
* Wed Dec 23 2026 KDE-ISCSI Authors <noreply@example.invalid> - 0.1.0-0.6.prototype
- Start the Storage Servers list with the servers of already-connected targets
- Add "Open in Filelight" for each connected disk
* Wed Dec 23 2026 KDE-ISCSI Authors <noreply@example.invalid> - 0.1.0-0.5.prototype
- Show this computer's initiator name, with a Copy button (read without a password)
- Remember servers that were looked up, with Refresh and Remove
- Add a Details page for each connected target
* Wed Dec 23 2026 KDE-ISCSI Authors <noreply@example.invalid> - 0.1.0-0.4.prototype
- Add "Open in Dolphin" for each connected disk
* Wed Dec 23 2026 KDE-ISCSI Authors <noreply@example.invalid> - 0.1.0-0.3.prototype
- Rename the page to "iSCSI"
- Add "Disconnect Anyway" (unmounts first, then disconnects) to the Disk in Use dialog
* Wed Dec 23 2026 KDE-ISCSI Authors <noreply@example.invalid> - 0.1.0-0.2.prototype
- Fix the empty text in the administrator password dialog
* Wed Dec 23 2026 KDE-ISCSI Authors <noreply@example.invalid> - 0.1.0-0.1.prototype
- First test package of the AI-generated prototype
