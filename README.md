> **⚠️ AI-generated prototype.** Claude (Anthropic's AI) wrote this code and documentation, directed by
> a non-developer. It is **not for production use**. It is an example made to show KDE developers
> the requested feature. See [docs/PROPOSAL.md](docs/PROPOSAL.md) and [docs/OVERVIEW.md](docs/OVERVIEW.md).

# KDE-ISCSI

An iSCSI initiator module for KDE Plasma System Settings. The goal is to make connecting
to iSCSI storage on Plasma as easy as the Windows iSCSI Initiator.

![The iSCSI page in System Settings: a connected target with its disk and the Open menu (Dolphin, Filelight, Partition Manager), a remembered storage server, and this computer's initiator name with a Copy button](docs/images/page.png)

*The iSCSI page in System Settings → Disks & Cameras. The server address, target name and
initiator name are blurred.*

![Searching System Settings for "iSCSI" finds the page](docs/images/search.png)

*It shows up when you search System Settings for "iSCSI". It only appears if the iSCSI tools
(`iscsiadm`) are installed.*

**Status:** Phase 4 started: there is now a Fedora test package, so the root helper can be installed.
The page works end to end in **demo mode**, and its requester uses it day to day with one real
TrueNAS iSCSI target. The full real-server test list in [docs/TESTING.md](docs/TESTING.md) has not
been worked through yet, so try it on a test machine with a throwaway target first.
[PLAN.md](PLAN.md) has the design, the Phase 0 findings and the roadmap.

## Build (Fedora 45 distrobox)

```bash
distrobox enter kiscsi-dev -- tools/check.sh
```

`tools/check.sh` configures and builds the project into `build/`. It then runs the unit tests,
loads the module offscreen, and checks clang-format and REUSE.

## Test package (Fedora)

```bash
distrobox enter kiscsi-dev -- packaging/fedora/build-rpm.sh
```

This builds `build-rpm/RPMS/x86_64/kde-iscsi-*.rpm`. Installing it puts a helper on the system that
runs `iscsiadm` as root after a password prompt, so read [docs/TESTING.md](docs/TESTING.md) first.
Remove it with `sudo dnf remove kde-iscsi`.

## Try it without installing

Demo mode uses made-up targets and changes nothing on the computer:

```bash
KISCSI_DEMO=1 QT_PLUGIN_PATH=$PWD/build/bin kcmshell6 kcm_iscsi
```

To see it listed in System Settings under **Connected Devices → Disks & Cameras** (it only appears when the iSCSI tools are installed, or in demo mode):

```bash
QT_PLUGIN_PATH=$PWD/build/bin systemsettings
```

## Credits

KDE-ISCSI took inspiration from an earlier project on the KDE Store:
<https://store.kde.org/p/1128235/>. No code was copied from it; this prototype was written from
scratch.
