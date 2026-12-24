> **⚠️ AI-generated prototype.** Claude (Anthropic's AI) wrote the code, research notes and this
> proposal, directed by a KDE user who is not a developer. It is **not production code**. It is a
> worked example of a feature request, offered so KDE developers can judge the idea and reuse,
> rewrite or discard any part of it. Please review it as you would any untrusted contribution.

# Proposal: a native iSCSI initiator page for Plasma System Settings

## The request

Connecting Plasma to iSCSI storage today means using `iscsiadm` in a terminal.
Windows has offered the **iSCSI Initiator** control panel for 15+ years:
- type a portal address and click **Quick Connect**;
- see the targets you are connected to;
- disconnect;
- optionally reconnect at boot.

This proposes the same experience as a KCM in **System Settings → Connected Devices → Disks & Cameras**.

## Why it fits in Plasma

- **Solid and the Device Notifier already show iSCSI disks** once a session exists, so only the "connect" step is missing.
- **`iscsiadm` (open-iscsi) is packaged by every major distribution**, so one small KAuth helper around it works everywhere.
- **Home labs and small offices** increasingly run TrueNAS, Synology and similar boxes that offer iSCSI.

## What the prototype shows

| Area | State |
|---|---|
| KCM page: Discover Targets and Quick Connect, connected and discovered lists, safety dialogs, inline messages | Works end to end in demo mode (automated click-through, fails on any QML warning) |
| `KCModuleData::setRelevant()`: page hidden unless `iscsiadm` is installed | Done |
| KAuth helper: one action (`org.kde.kiscsi.helper.manage`) with four operations: discover, connect, disconnect, forget | Written and tested with a fake `iscsiadm` (exact command lines, exit-code handling, hostile discovery output); not yet run as root |
| Session and LUN listing from sysfs (no privileges), refreshed on Solid device events; mount check through Solid before disconnect | Written and tested on a fake tree; layout matched against a live Fedora 45 system |
| Against a real target | **Not yet run.** No test target is available, and the helper needs a system install first. |

## Design: helper-only, plain `iscsiadm`

An earlier version used UDisks2's iSCSI module plus a helper for what UDisks couldn't do. It was
replaced, because of the findings below. The helper now does everything:

| Operation | Commands |
|---|---|
| Discover | `iscsiadm -m discoverydb -t sendtargets -p HOST:PORT -o nonpersistent --discover` (lists targets, writes no node records) |
| Connect | `-m node -T … -p … -I …` to check for a record; `-o new` only if there is none (so existing settings such as CHAP survive); `--login` (exit 15 "already logged in" counts as success); then `-o update -n node.startup -v automatic`. A login failure deletes a record it just created. |
| Disconnect | `--logout`, then `-o update -n node.startup -v manual` |
| Forget | `-o delete`, refused while a session is active |

Hardening:
- Every input is re-validated in the helper. Each request must have exactly the expected keys.
- `iscsiadm` is found only in fixed paths and run with an argument list, never a shell.
- The environment is empty except `LC_ALL=C`, and every call has a timeout.
- The only setting ever written is `node.startup`, to a hardcoded value.
- `iscsiadm`'s output is discarded, except discovery's, which is parsed line by line; every field is validated and the list is capped.
- Results go back as data (a problem code plus `iscsiadm`'s exit code), never as raw output.
- One polkit action (`auth_admin_keep`), so a Quick Connect asks for the password once.

## Behaviour chosen to match Windows

- **Connect** means the target reconnects at every startup, like a Windows Favorite Target (`node.startup=automatic`, set only after a successful login).
- **Disconnect** means it stays off after a restart (`node.startup=manual`).
- **Discovered but never connected** means nothing is saved, so it never connects at startup.

## Findings developers will care about

Checked on Fedora 45 (udisks 2.12.0, iscsi-initiator-utils 6.2.1.12), in the udisks source and in
the `iscsiadm` documentation. The full list is in `PLAN.md`, section 1a.

1. **UDisks discovery is not read-only, and this decided the design.**
   - UDisks' `DiscoverSendTargets` writes an open-iscsi node record for *every* target it returns, overwriting any existing one and resetting its startup and CHAP settings.
   - Fedora patches `iscsid.conf` to `node.startup = automatic` (upstream's default is `manual`), and `iscsi-starter.service` logs into automatic records at boot.
   - So a UDisks-based client silently auto-connects every discovered target at the next boot, and UDisks has no call to update or delete a record afterwards.
   - `iscsiadm … -o nonpersistent` avoids all of this. That is why the prototype moved to helper-only.
2. **The UDisks iSCSI module is effectively Fedora/RHEL-only.** It links Red Hat's patched `libiscsi`; Debian, Ubuntu, Arch and openSUSE don't build it. Helper-only removes that limit.
3. **Sessions don't link to block devices** (in UDisks or anywhere obvious). Map them through sysfs (`/sys/class/iscsi_session/sessionN/device/target*/*/block/*`) or udev `ID_PATH`.
4. **Target names in the wild aren't always IQNs**, so validation must be lenient.
5. **Password-protected targets (CHAP) are not supported; left for KDE developers.** The page recognises the failure (exit 24) and says a password is needed. The main obstacle: `iscsiadm` only accepts a CHAP secret as a command-line argument, which any local user can read in `/proc` while it runs. Details in `PLAN.md`, section 6.
6. **Saved-but-disconnected targets can't be listed unprivileged.** `/var/lib/iscsi/nodes` can be listed, but the records are root-only. A future version could add a read-only "list saved targets" helper operation.

## Questions for KDE developers

1. Is a KCM the right home, or does this belong in KDE Partition Manager or a Plasma applet?
2. Is a KDE-owned KAuth helper around `iscsiadm` acceptable, or would you rather see a system service (for example, extending UDisks upstream with non-persistent discovery and node update/delete, or using `libopeniscsiusr`)?
3. Is one polkit action for all four operations right, or should look-up and connect be separate actions?
4. Would anyone sponsor this through KDE incubation?

## Inspiration

This prototype took inspiration from an earlier project on the KDE Store:
<https://store.kde.org/p/1128235/>. No code was copied from it.

## How to look at it

- **Plain-language tour of the code:** `docs/OVERVIEW.md`
- **Build and run all checks** (Fedora 45 distrobox): `tools/check.sh`
- **Open the page without installing:** `QT_PLUGIN_PATH=$PWD/build/bin kcmshell6 kcm_iscsi`
