> **⚠️ AI-generated prototype.** Claude (Anthropic's AI) wrote this code and documentation, directed by
> a non-developer. It is **not for production use**. It is an example made to show KDE developers
> the requested feature. See [docs/PROPOSAL.md](docs/PROPOSAL.md) and [docs/OVERVIEW.md](docs/OVERVIEW.md).

# KDE-ISCSI — plan for a native iSCSI manager in KDE Plasma

**Goal:** Make connecting to iSCSI storage on KDE Plasma as easy as the Windows iSCSI Initiator.
Type a portal address, pick a target, click Connect, and the disk shows up in Dolphin and the
Device Notifier. No terminal and no `iscsiadm`.

**Decisions so far (2026-12-23)**

| Topic | Decision |
|---|---|
| Audience | Built to upstream KDE standards so it could go to KDE Invent and Fedora later. Packaged as an RPM first. |
| Backend (changed 2026-12-23) | **Helper-only.** A KAuth root helper runs plain `iscsiadm` for discovery, connect, disconnect and forget. UDisks is not used. (First version: hybrid UDisks2 plus a small helper; replaced for the reasons in section 1a.) |
| v1 scope | Quick Connect, discovery, login/logout, and a list of connected sessions with their disks |
| UI surface | A single module (KCM) in System Settings. No tray applet and no standalone app. |
| Startup behaviour (decided 2026-12-23) | **Like Windows Favorites:** a target you connect to reconnects at every startup (`node.startup=automatic`, set after a successful login). Disconnecting sets `manual`, so a disconnected target stays off after a restart. Targets that were only discovered are never saved, so they never reconnect. |
| v1 helper | **One KAuth action, `org.kde.kiscsi.helper.manage`, with four fixed operations** (section 3a). One action means one password prompt per Quick Connect. |
| Page visibility | Shown in System Settings only when `iscsiadm` is installed (`KCModuleData::setRelevant()`). |

Result for v1: all privileged work goes through the helper in section 3a, which runs `iscsiadm`
with fixed arguments. It works on any distribution that packages open-iscsi, not only Fedora/RHEL.
CHAP (v2) would add narrow new operations to the same helper.

---

## 1. Environment findings

| Item | Finding | Impact |
|---|---|---|
| Host | Fedora 45 KDE, Plasma 6.8.4, KF6 6.33 | This is the target platform. |
| Dev container | Debian 13 (trixie) distrobox with KF6 **6.13** | Too old to build against, and the ABI does not match the host. Build in a **Fedora 45** distrobox instead (section 7). |
| open-iscsi | `iscsi-initiator-utils` 6.2.1.12; `iscsid` is active; `iscsi_tcp` is loaded | The kernel and daemon side is ready. |
| UDisks2 | 2.12.0 with `udisks2-iscsi` installed, polkit policy present | The backend we chose is available. |
| UDisks iSCSI module | **Not loaded** right now. The Manager shows only the `NVMe` sub-interface. | The KCM must call `Manager.EnableModule("iscsi", true)` first. Check whether that call needs authorization (spike). |
| Unprivileged `iscsiadm -m session` | Fails because it cannot read `/sys/class/iscsi_session/*/username` | List sessions from sysfs and UDisks ourselves. Never shell out to `iscsiadm` as the user. |

---

## 1a. Phase 0 findings (2026-12-23)

Checked live on the Fedora 45 host with `busctl`, and against the udisks 2.12.0 source and Fedora dist-git.
No test target was used, so login and logout are **not yet exercised end to end** (see "Still unverified").

### UDisks2 iSCSI API, as it actually behaves

| Call | Auth | Notes |
|---|---|---|
| `Manager.EnableModule("iscsi", true)` | **None** | Succeeds silently. Then `Manager.ISCSI.Initiator` appears with `SessionsSupported = true`. |
| `Initiator.GetInitiatorName` | None | Returns the IQN. Fine for the read-only Configuration display. |
| `Initiator.DiscoverSendTargets(s addr, q port, a{sv})` → `a(sisis)` (name, tpgt, address, port, iface) | `manage-iscsi` | Unauthorized calls return `NotAuthorized`. |
| `Initiator.Login(s name, i tpgt, s addr, i port, s iface, a{sv})` | `manage-iscsi` | See the rules below. |
| `ISCSI.Session.Logout(a{sv})` / `LogoutInterface` | `manage-iscsi` | Leaves the node record in place. |

- **polkit:** `org.freedesktop.udisks2.iscsi.manage-iscsi` is `auth_admin_keep` for active sessions. That means one admin prompt, cached for a few minutes, which is close to how Windows UAC feels.
- **`ISCSI.Session` objects** live at `/org/freedesktop/UDisks2/iscsi/sessionN`. They expose `target_name`, `tpgt`, `address`, `port`, `persistent_address`, `persistent_port` and the timeouts. **`port` reads 0 on a live session,** so use `persistent_*`.
- **No link from a session to its disks** exists in UDisks. `Drive.ConnectionBus` is empty for iSCSI disks. Map them through sysfs instead: `/sys/class/iscsi_session/sessionN/device/target*/*/block/<dev>`. Then match `<dev>` to the UDisks `Block` object, or use the udev `ID_PATH=ip-<addr>:<port>-iscsi-<target>-lun-<n>`.
- **sysfs is readable without privileges** for `state`, `targetname`, `tpgt` and the timeouts, plus `iscsi_connection/*/persistent_{address,port}`. That is enough for a live session list without any polkit prompt.
- **The node record directory** `/var/lib/iscsi/nodes/` can be listed by a normal user, so target names are visible. Each record inside is root-only.
- **Target names are not always IQNs.** A real TrueNAS target on this host is named `<name>:<lun-name>` with no `iqn.` prefix. **Do not enforce RFC 3720 IQN format.** Only reject empty names and control characters.

### Login and discovery rules (from udisks 2.12.0 source)

- **Login options:**
  - `username`, `password`, `reverse-username` and `reverse-password` are taken out and used as CHAP.
  - **Every other key becomes a node parameter that is saved to the record.** So `{"node.startup": "manual"}` works.
  - **Values must be strings,** and an unknown key makes the call fail.
  - Don't pass `auth.no_user_interaction` to Login. It is not filtered out.
- **Login without `username` clears any stored CHAP settings** on that node.
- **Login needs an existing node record,** so discovery has to run first. It then **waits up to 20 s for a block device.** A target with no LUNs is reported as a failure.
- **`DiscoverSendTargets` writes a node record for every target it finds** and overwrites any existing one. Each new record takes the `iscsid.conf` defaults.

### Fedora boot-time trap (confirmed)

- Fedora's packaged `iscsid.conf` sets `node.startup = automatic`.
- `iscsi-starter.service` is enabled by preset and starts `iscsi.service` when `/var/lib/iscsi/nodes` is not empty. That service runs `iscsiadm -m node --loginall=automatic`.
- **Consequence:** a Quick Connect to a portal that offers 5 targets writes 5 automatic records. **All 5 would log in at the next boot,** including targets the user never clicked. Passing `node.startup=manual` on Login fixes only the target that was connected.

**v1 needs one of these:**
1. **After discovery, set `node.startup=manual` on every target the user does not connect to.** UDisks has no "update node" call. `Logout(options)` applies its options before it attempts the logout, so it might work as a setter on a node that isn't logged in. This is unverified and hacky.
2. **Bring a minimal KAuth helper into v1.** It would allow only two actions: `set-startup-manual` and `delete-node` for a validated target and portal. It is small, it is the same helper v2 needs anyway, and it is the clean option.
3. **Delete the records of targets that were discovered but not connected.** This also needs the helper.

**Decided 2026-12-23: option 2.** The design is in section 3a.

### Why Fedora connects at startup, and a simpler way to stay temporary (from the iscsiadm docs, 2026-12-23)

- **Upstream open-iscsi defaults to `node.startup = manual`.** Fedora's `iscsid.conf` still carries the upstream comment "The default is manual."
- **Fedora flips it.** Patch `0006-iscsid.conf-Fedora-Red-Hat-defaults.patch` in the iscsi-initiator-utils source RPM changes it to `automatic`. The patch gives no reason; it is a Red Hat server-oriented default. Debian and SUSE keep upstream's `manual`.
- **The man page and README offer options UDisks does not use:**
  - `iscsiadm -m discoverydb -t st -p IP -o nonpersistent --discover` finds targets **without writing any node records**.
  - `-o new --discover` writes records **only for targets not already saved**, so existing ones are never overwritten.
  - (UDisks' libiscsi discovery always overwrites.)
- **A target's record must exist while it is connected.** The docs say `-o delete` on a running session logs it out first.
- **So "temporary" is possible with plain iscsiadm:**
  1. find targets with `nonpersistent` discovery;
  2. to connect: `-m node -o new -T … -p …`, then `-o update -n node.startup -v manual`, then `--login`;
  3. to disconnect: `--logout`, then `-o delete`.

  Only the connected target ever has a record, it is always manual, and nothing is left behind.
- **Decided 2026-12-23: helper-only.** The user chose it after reading this. A helper-only backend built this way would:
  - remove the rediscovery-reset problem, the saved-names snapshot, the startup warning banner and the extra password prompt;
  - work on every distro (not only where UDisks has iSCSI);
  - cost more root code: about four fixed operations instead of two. They could share one polkit action, so there is one password prompt.

### Distro availability of the UDisks iSCSI module

| Distro | Available? |
|---|---|
| Fedora 45 / rawhide | ✅ `udisks2-iscsi` |
| RHEL 10 / CentOS Stream 10 | ✅ |
| Debian 13 / sid, Ubuntu 24.04 / 26.04 | ❌ not built |
| Arch | ❌ PKGBUILD comment: it relies on Fedora-only patched open-iscsi |
| openSUSE Tumbleweed | ❌ not built |

- The module links Red Hat's **patched `libiscsi`**, which comes from Fedora's iscsi-initiator-utils patches 0101–0104. That library is deprecated, and Fedora's own spec says it is kept only until UDisks moves to `libopeniscsiusr`.
- **Consequence for upstreaming:** UDisks-only would work on Fedora and RHEL and nowhere else. A KDE upstream release needs `HelperBackend` (KAuth + `iscsiadm`, or `libopeniscsiusr`) as a **first-class backend.** Plan for one of these:
  - keep UDisks as the preferred backend where it exists, or
  - make the helper the only backend and drop UDisks.

### Build environment

- The `kiscsi-dev` distrobox (Fedora 45 toolbox) exists, with cmake 4.3, ECM, Qt 6.12.1 and KF6 6.33 devel packages (KCMUtils, Kirigami, I18n, CoreAddons, Solid, Auth), plus ninja and clang-tools-extra.

### Still unverified (needs a test target, before Phase 3)

- [ ] A real discover → login (`node.startup=manual`) → logout cycle, and a reboot check
- [ ] Whether `Logout(options)` on a node that isn't logged in still saves the options (option 1 above)
- [ ] `DiscoverSendTargets` with IPv6 literals and DNS names
- [ ] Whether `DiscoverFirmware` also writes node records
- [ ] How long `InterfacesAdded` for `ISCSI.Session` takes compared with the Block device appearing

---

## 2. Feature map: Windows → KDE-ISCSI

| Windows iSCSI Initiator | KDE-ISCSI v1 | Later |
|---|---|---|
| Targets tab → Quick Connect | ✅ Portal field and **Quick Connect** button at the top of the page | |
| Targets tab → discovered list, Connect/Disconnect | ✅ | |
| Discovery tab (portals) | ✅ Portals you have used are listed and can be removed | iSNS (v3) |
| Volumes and Devices | ✅ Each session shows its LUNs: block device, size, model, and mount state through Solid | Partition Manager hand-off |
| Favorite Targets (reconnect at boot) | ❌ v1 sets `node.startup=manual` explicitly | v2 |
| CHAP / mutual CHAP | ❌ | v2 |
| Configuration tab (initiator IQN) | Read-only display | v2: edit it through the KAuth helper |
| MPIO | ❌ | v3 (dm-multipath) |
| Disk Management "bring online" | Not needed. Linux shows the block device right away, and Solid/Device Notifier picks it up. | |

---

## 3. Architecture (helper-only, 2026-12-23)

```
┌──────────── System Settings (kcmshell6 / systemsettings) ────────────┐
│ kcm_iscsi (src/kcm)   KQuickConfigModule + ui/main.qml (Kirigami)    │
│                       KCMIscsiData: page shown only if iscsiadm      │
└──────────────┬───────────────────────────────────────────────────────┘
               │ Q_PROPERTY / Q_INVOKABLE, two list models
┌──────────────▼───────────────────────────────────────────────────────┐
│ libkiscsi (src/lib, runs as the user)                                │
│   parsePortal · IscsiClient (KAuth client; sessions on Solid events) │
│   TargetsModel · SessionsModel · SystemState (mounts via Solid)      │
└──────────────┬───────────────────────────────────────────────────────┘
               │ KAuth → polkit password dialog → system D-Bus
┌──────────────▼───────────────────────────────────────────────────────┐
│ kiscsi_helper (src/helper, runs as root)                             │
│   one action: org.kde.kiscsi.helper.manage                           │
│   discover · connect · disconnect · forget  → NodeOperations         │
└──────────────┬───────────────────────────────────────────────────────┘
               │ iscsiadm, argument list, no shell, empty environment
        iscsid · /var/lib/iscsi/nodes · /sys/class/iscsi_session
```

`src/common/` (validation, sysfs reader, `NodeOperations`) is shared by the helper and the
library, and depends only on QtCore and QtNetwork.

### Key flows

**Quick Connect** (same steps as Windows):
1. The user enters `10.0.0.50`, `[fd00::5]:3260` or `nas.local` and clicks **Quick Connect** (or **Discover Targets**, which stops after step 2). `parsePortal` checks it first.
2. Helper `discover`: `iscsiadm -m discoverydb -t sendtargets -p HOST:PORT -o nonpersistent --discover`. Nothing is saved. The output is parsed and validated line by line.
3. If exactly one target comes back, connect right away, as Windows does. Otherwise list them, each with a Connect button.
4. Helper `connect`: create the record only if missing, log in, then set `node.startup=automatic`.
5. Solid reports the new disk, the page re-reads the sessions from sysfs and shows it. Device Notifier and Dolphin show the disk without extra work.

**Disconnect:** refused while any filesystem on the disk is mounted (the disk, its partitions and LUKS/LVM volumes, checked through Solid). Otherwise helper `disconnect`: log out, then `node.startup=manual`.

**Forget** (Windows: Discovery → Remove): helper `forget` deletes the record; it refuses while the target is connected.

### Design rules
- **All privileged calls are async.** A login against a dead server can take over two minutes (Fedora: 8 retries × 15 s), so the UI must never wait.
- **We never run `iscsiadm` from the UI process.** Only the helper runs it, as root.
- **Errors in plain language.** `iscsiadm` exit codes map to messages such as "could not be reached", "asks for a password (CHAP)" and "refused the connection". Raw details go only to the debug log.

---

## 3a. The KAuth helper: `org.kde.kiscsi.helper`

The helper is deliberately small. Every line of it runs as root, so it has to be easy to review in one sitting.
The logic is in `src/common/nodeoperations.cpp`, so it can be tested with a fake `iscsiadm`.

**One action**, `org.kde.kiscsi.helper.manage` (polkit `auth_admin_keep`). Requests carry an `operation`
and exactly the keys listed; anything else is refused as malformed.

| Operation | Keys | What it runs (selector = `-m node -T <target> -p <addr>:<port> -I <iface>`) |
|---|---|---|
| `discover` | `host`, `port` | `iscsiadm -m discoverydb -t sendtargets -p <host>:<port> -o nonpersistent --discover`. Exit 21 ("no portals found") = no targets. |
| `connect` | `target`, `address`, `port`, `tpgt`, `iface` | selector (show; exit 21 = no record) → selector `-o new` only if missing → selector `--login` (exit 15 = already logged in, fine) → selector `-o update -n node.startup -v automatic`. If the login fails and the record was just created, selector `-o delete`. |
| `disconnect` | same | selector `--logout` (exit 21 = not connected, fine) → selector `-o update -n node.startup -v manual` |
| `forget` | same | selector `-o delete`. Refused while `/sys/class/iscsi_session/*` shows a session for that target and portal. |

There is **no generic "run iscsiadm" operation, no parameter names or values that the caller picks, and no file writes.**
The only setting written is `node.startup`, to `automatic` or `manual`, both hardcoded.
The portal group tag is not part of the selector: records created with `-o new` have none, and target + portal + interface is unique.

**Validation, done on the root side again even though the page already checked:**
- **`target`:** 1–223 bytes (the RFC 3720 maximum), characters limited to `[A-Za-z0-9._:-]`, must not start with `-`. Looser than IQN format (see section 1a) but blocks option injection.
- **`address`:** an IPv4 or IPv6 **literal** (`QHostAddress`, after a character allowlist). IPv6 is wrapped in `[...]`.
- **`host`** (discover only): an IP literal or an RFC 1123 DNS name (anchored with `\A…\z`, so a trailing newline is rejected).
- **`port`:** 1–65535. **`tpgt`:** 0–65535. **`iface`:** `[A-Za-z0-9._-]{1,64}`.
- **Discovery output** from the server is untrusted: each `ADDR:PORT,TPGT TARGET` line must pass the same checks, duplicates are dropped, at most 256 targets, at most 1 MiB read.

**Execution:**
- `QProcess` with an argument list and an absolute `iscsiadm` path from a fixed list (`/usr/sbin`, `/usr/bin`, `/sbin`). The environment is empty except `LC_ALL=C`; stdin is `/dev/null`.
- Timeouts: 15 s for record changes and logout, 60 s for discovery, 150 s for login.
- Output is discarded (records can hold CHAP secrets), except discovery's target list.
- The reply is always data: a problem code (`None`, `InvalidRequest`, `NotInstalled`, `CouldNotStart`, `TimedOut`, `ExitCode`, `StillConnected`) plus the `iscsiadm` exit code and, for discovery, the targets.

**Build and install:** `kauth_install_actions(org.kde.kiscsi.helper kiscsi-helper.actions)` and `kauth_install_helper_files(kiscsi_helper org.kde.kiscsi.helper root)`.

**Tests** (`autotests/nodeoperationstest.cpp`, 20 cases): exact command lines; the order of calls for new and saved targets; failed login cleanup; "already connected/disconnected" exit codes; forget refused while connected; hostile discovery output; the 256-target cap; bad input runs nothing; the reply round-trip. A fake `iscsiadm` shell script (builtins only, because the helper clears `PATH`) logs each call and returns a per-call exit code.

---

## 4. Tech stack and repository layout

C++20, Qt 6, KF6 (KCMUtils `kcmutils_add_qml_kcm`, Kirigami, KI18n, KCoreAddons, **KAuth**), CMake + ECM.

```
KDE-ISCSI/
├── CMakeLists.txt           # ECM, KDE compiler settings
├── LICENSES/  REUSE.toml    # REUSE-compliant
├── src/
│   ├── common/              # shared with the root helper; QtCore/QtNetwork only
│   │   ├── iscsitypes       # NodeRef, LunInfo, SessionInfo
│   │   ├── nodevalidation   # strict input checks
│   │   ├── nodeoperations   # the iscsiadm commands the helper runs
│   │   └── sysfssessions    # live sessions and disks from /sys
│   ├── helper/              # KAuth helper, runs as root (one action)
│   ├── lib/                 # runs as the user
│   │   ├── portal           # Quick Connect input
│   │   ├── iscsiclient      # KAuth client + demo mode (iscsiclient_demo.cpp)
│   │   ├── targetsmodel  sessionsmodel  systemstate
│   └── kcm/                 # kcm_iscsi.{h,cpp}, kcmiscsidata.{h,cpp}, kcm_iscsi.json, ui/main.qml
├── autotests/               # 9 QTest suites, including a demo-mode click-through
├── docs/                    # OVERVIEW.md (plain language), PROPOSAL.md (for KDE developers)
├── tools/check.sh           # build + tests + offscreen load + format + REUSE
└── .gitlab-ci.yml  .kde-ci.yml
```

---

## 5. Phases

### Phase 0: Spike and verification ✅ mostly done (findings in section 1a)
- [x] Create the Fedora 45 build distrobox (`kiscsi-dev`)
- [ ] Set up a **disposable test target**. Deferred, but required before Phase 3.
- [x] `EnableModule` needs no auth. Discovery, login and logout use `manage-iscsi` (`auth_admin_keep`).
- [x] `Login` passes `node.startup` through `options`. Fedora's default is `automatic`, and **discovery itself** writes automatic records.
- [x] `ISCSI.Session` objects exist but don't link to disks, so map them through sysfs.
- [x] Distro check: only Fedora and RHEL ship the module, so `HelperBackend` is required for upstream.
- [x] Findings recorded in section 1a.

### Phase 1: Skeleton ✅ (2026-12-23)
- [x] `git init` (nothing committed yet), CMake/ECM project, REUSE (`reuse lint` passes), clang-format generated by ECM, pre-commit hook
- [x] An empty KCM (`kcm_iscsi`) that loads in `kcmshell6`. It is listed under **Connected Devices → Disks & Cameras** (`removable-storage`). Agree the final category with KDE's design group during incubation.
- [x] CI: `.gitlab-ci.yml` and `.kde-ci.yml` with the KDE templates, plus `tools/check.sh` as the local equivalent. That script builds, runs the autotests, loads the KCM offscreen and fails on any QML error (tested with a broken import), then checks format and REUSE.
- [ ] **Open:** the copyright holder. The placeholder is `KDE-ISCSI Authors`. Confirm with CCISD who owns the copyright before publishing.

### Phase 2: Building blocks ✅ (2026-12-23, rescoped)
Rescoped mid-phase. The user is not a developer, and this is a **prototype for KDE developers**,
so the code must be small, plainly commented and easy to audit. Every file is marked as AI-generated.
Compared with the original design:
- **No KJob framework or backend interface hierarchy.** There is one plain class per job.
- **No in-process mock UDisks service.** UDisks is exercised against the real system in Phase 3.

Done:
- [x] `src/common/` (QtCore/QtNetwork only, shared with the helper):
  - node types, lenient-but-strict validation, the sysfs session/LUN reader;
  - `iscsiadm` operations: argv only, cleared environment, timeouts, whole-batch validation.
- [x] `src/helper/`: the KAuth helper with exactly two actions. KAuth spells polkit's `auth_admin_keep` as `Policy=auth_admin` plus `Persistence=session`.
- [x] `src/lib/`:
  - `parsePortal` for Quick Connect input;
  - `UDisksIscsi` (EnableModule, discover, login with `node.startup=manual`, logout, error classification, sessions refreshed on UDisks signals);
  - `NodeSettings` (KAuth client);
  - `TargetsModel` and `SessionsModel`.
- [x] 7 tests, all passing and run in parallel: validation with hostile input, `iscsiadm` operations with a fake `iscsiadm`, sysfs reading from a fake tree, portal parsing, models and error classification, plus the KCM plugin test.
- [x] Plain-language `docs/OVERVIEW.md` and `docs/PROPOSAL.md` for KDE developers.

Not verified yet:
- [ ] `UDisksIscsi` against a real target
- [ ] The helper running as root through KAuth (needs a system install)

### Phase 3: KCM page ✅ (2026-12-23), except testing against a real target
- [x] Quick Connect bar, "Connected Targets" with disks, and "Discovered Targets" with Connect and Forget. No separate details page: the disks are shown inline, which keeps the page simpler.
- [x] Busy, empty, error, info and boot-warning states as Kirigami inline messages, with a Dismiss action (the built-in close button stops later messages from showing)
- [x] Disconnect refused while a disk is mounted (checked with `lsblk`, which also covers LUKS and LVM). No unmount button yet.
- [x] "Search again?" confirmation when the portal already has live sessions
- [x] **Rediscovery handling:** saved target names are recorded before the search, and only **new** records go to `setstartupmanual` automatically.
  - For records that already existed, a warning names them, explains the reset in plain words, and offers **Don't Connect at Startup** or **Leave As Is**.
  - Reworded on 2026-12-23 after user feedback: the first version said "searching again", which didn't make sense to someone searching for the first time in this page. It also used a green "success" banner for what is really a warning.
- [x] "Open in Partition Manager" per disk, when `partitionmanager` is installed
- [x] **Page visibility:** a `KCModuleData` plugin calls `setRelevant()` (KF ≥ 6.18), so the page is hidden unless `iscsiadm` and the UDisks iSCSI module are installed
- [x] **Demo mode** (`KISCSI_DEMO=1`): made-up data, changes nothing, says so on screen
- [x] Strings translatable; "AI-generated prototype" footer on the page
- [x] `flowtest`: a full demo-mode click-through with the QML loaded that fails on any warning. It is proven to catch a broken list row, and it found and fixed a real banner bug.
- [ ] **Run against a real target.** Needs a disposable target, and the helper installed for the boot-time fix.
- [ ] Cancel for a slow discovery (not done; the busy indicator shows instead)

### Phase 3b: Helper-only backend ✅ (2026-12-23), except running it as root
Decided by the user after reading the `iscsiadm` documentation (section 1a).
- [x] One KAuth action with four operations: discover (non-persistent), connect, disconnect, forget (section 3a)
- [x] `IscsiClient` replaces the UDisks client and the old two-action KAuth client; sessions are polled from sysfs every 2 s
- [x] Removed what non-persistent discovery makes unnecessary: the saved-names snapshot, the startup warning banner with "Don't Connect at Startup / Leave As Is", and the "Look Up Again?" dialog
- [x] Page visibility now needs only `iscsiadm` (works on every distribution, not just Fedora/RHEL)
- [x] `iscsiadm` exit codes turned into plain messages (unreachable, needs CHAP, refused, iscsid not running)
- [x] Tests updated: 20 helper-logic cases against a fake `iscsiadm`, helper-answer classification, hostname validation; `tools/check.sh` passes
- [ ] Run the helper as root through KAuth (needs a system install, Phase 4)
- [ ] Confirm on a real target that `-o nonpersistent` writes no node records, and whether it leaves a discovery record

### Phase 3c: Solid and separate discovery ✅ (2026-12-23)
- [x] Session list refreshed on Solid `deviceAdded` / `deviceRemoved` (grouped, 300 ms) instead of a 2 s poll; a 10 s check remains for connection-state changes, which have no device event
- [x] Mount check before disconnect: disk + partitions + holders (LUKS, LVM) from `/sys`, mount state from Solid, instead of a blocking `lsblk` call. Checked on the host against its real disk. Fails safe: if Solid sees no mounted volume at all, disconnect is refused.
- [x] KAuth requests carry the page's window (`setParentWindow`), so the password dialog belongs to System Settings
- [x] **Discover Targets** button beside Quick Connect (user feedback: discovery must be its own step, as in Windows). Quick Connect still connects by itself when there is exactly one target.
- [ ] Remember looked-up servers between visits (Windows Discovery tab "Target portals"), if wanted

### Phase 4: Release readiness
- [ ] Handbook page, AppStream metainfo, screenshots (after the real test, so screenshots show real behaviour)
- [x] RPM spec (`packaging/fedora/kiscsi.spec`) and `packaging/fedora/build-rpm.sh`. Builds in `kiscsi-dev`, runs the 9 tests during the build, and installs the page, the helper (`/usr/libexec/kf6/kauth/kiscsi_helper`), its D-Bus service and policy, and the polkit action. Requires `iscsi-initiator-utils`.
- [ ] Install and run on a real machine (the user's host, with a throwaway target)
- [x] End-to-end manual test plan written: `docs/TESTING.md` (discover → reboot (nothing connects) → connect → reboot (it reconnects) → disconnect → reboot (it stays off) → forget, plus error cases)
- [ ] Run that test plan and record the results
- [x] "Disk in Use" dialog: Cancel (default) or **Disconnect Anyway**, which unmounts through Solid (`StorageAccess::teardown`, like Dolphin's Eject) and then disconnects regardless, reporting anything it could not unmount (user request, 2026-12-23)
- [x] Page renamed from "iSCSI Initiator" to "iSCSI" (user request)
- [x] **Open in Dolphin** button per disk, beside Open in Partition Manager (user request): opens the mounted file system, or mounts it first through Solid (`StorageAccess::setup`, like Dolphin's Devices panel). `fileSystemsOf()` checked read-only on the host's own disk.

### Roadmap after v1
- **v2:** CHAP and mutual CHAP, editable initiator name, listing saved-but-disconnected targets. Each one is a **new, narrow operation** on the existing helper, not a generic one. (Reconnect at startup is already in v1.)
- **v3:** MPIO (dm-multipath), iSNS discovery, optionally a tray applet and notifications for dropped sessions.
- **Upstream:** personal repo on KDE Invent → KDE incubator (needs a sponsor) → release.

### KDE integration ideas (brainstorm, 2026-12-23)
Things to make the page feel at home in Plasma. The user chose 1–3 to build first; **1–3 are done** (0.5.prototype): the initiator name with Copy (a password-free helper read), "Storage Servers" kept in `~/.config/kcm_iscsirc`, and a Details sub-page. All three are covered by `flowtest`; still to check on a real server (docs/TESTING.md steps 15–17). 0.6.prototype: the server list starts with the servers of already-connected targets on first run (it was invisible to anyone already connected), and **Open in Filelight** joins Open in Dolphin (user request).

### KDE HIG review (2026-12-24, 0.8.prototype)
Checked against https://develop.kde.org/hig/ and changed:
- Disk rows had three icon-only app buttons. The HIG allows at most two inline buttons, and icon-only only with universal icons. Now one **Open** button with text and a menu (Dolphin, Filelight, Partition Manager).
- Clicking a connected target's row opens its Details page (HIG: push a sub-page when a list item is clicked). The ⓘ button stays (documentinfo is on the HIG's universal-icon list).
- Remove from list uses `edit-delete-remove` (HIG: red X for removing something that can be added back).
- Icon-only buttons show their tooltip on keyboard focus too, and every repeated button has a unique screen-reader name ("Disconnect <target>", "Refresh <server>", …).
- Rows with buttons on the right use alternating background colours.
- The address placeholder starts with an imperative verb ("Enter storage server address, e.g. …").
- The dialog title is imperative and echoes the button: "Disconnect Disk in Use?".
- The Copy button sits right next to the initiator name.
Not changed: the KCM-specific layout (header field and buttons, footer) has no HIG page; it follows other System Settings pages.

| # | Idea | Notes |
|---|---|---|
| 1 | **Show this computer's initiator name, with a Copy button** | Needed to set up access rules on the server; Windows shows it on its Configuration tab. `/etc/iscsi/initiatorname.iscsi` is root-only (0600 on Fedora), so it needs a read-only helper operation that asks no password. |
| 2 | **Remember looked-up servers** (Windows "Target Portals") | A list with Refresh and Remove, stored in the user's own KDE settings (no administrator rights). Removing a server from the list changes nothing on the system. |
| 3 | **Details sub-page for each connected target** | Full name, server, state, each disk with size, model and where it is mounted. Uses the KCM's standard sub-page (`push`). |
| 4 | Notifications when a connection drops or comes back | KNotification from a small background service (KDED module), because the page only runs while open. |
| 5 | Dolphin right-click menu on an iSCSI drive | "Disconnect iSCSI Target", "Open iSCSI Settings" (a Dolphin service menu). |
| 6 | Disks & Devices widget | Check how iSCSI disks look there; ideally shown as network storage, not a local disk. |
| 7 | Warn or inhibit sleep while an iSCSI disk is mounted | Suspending with network storage mounted can corrupt data if the connection times out (PowerDevil inhibition or a warning). |
| 8 | Translations | `Messages.sh` so KDE's translation teams pick up the strings. Small. |
| 9 | Handbook page, AppStream metainfo, screenshots | Phase 4; after the real-server test so screenshots show real behaviour. |
| 10 | Accessibility pass | Keyboard-only use, screen-reader names on the icon-only buttons. |

---

## 6. Security notes

- **All privileged code is the one-action KAuth helper** (section 3a), gated by polkit admin authentication (`auth_admin_keep`), which matches Windows needing admin rights. One action for all four operations means one password prompt; the trade-off is that, for a few minutes after a look-up, connect and forget need no further prompt.
- **Helper hardening:** arguments come from a fixed allowlist, checked again on the root side, passed as an argv list with no shell, with a cleared environment, an absolute binary path and a timeout. The helper has no generic `iscsiadm` passthrough, and it never logs target data. It needs a separate security review before any release (`/security-review` and KDE review during incubation).
- **Input validation:** checked in the page first, then **again** in the helper; user strings never reach a shell. Discovery output from the server is treated as untrusted input too.
- **CHAP secrets (v2, left to KDE developers; decided 2026-12-23):** the prototype stays unauthenticated-only. Notes for whoever builds it:
  - open-iscsi keeps secrets in root-only node records under `/var/lib/iscsi/nodes`. Leave them there (that is what makes reconnect-at-startup work) rather than copying them to KWallet, and never log them. Secrets go only over the system bus to the helper.
  - The helper would set `node.session.auth.authmethod=CHAP`, `node.session.auth.username` / `password` (and `username_in` / `password_in` for mutual CHAP) before `--login`. Discovery CHAP (`discovery.sendtargets.auth.*`) needs a saved discovery record, which conflicts with non-persistent discovery.
  - **Open problem:** `iscsiadm -o update -v <secret>` puts the secret on the command line, readable by any local user in `/proc/<pid>/cmdline` while it runs. iscsiadm has no way to read a value from stdin or a file. Options: accept it, have the helper edit the record file directly (depends on an internal format), or ask open-iscsi upstream for a safe way.
  - The page already recognises exit code 24 (login authentication failed), the natural place to offer a password dialog.
- **Transport:** iSCSI is not encrypted. The handbook should say to use it only on trusted or isolated storage networks.
- **No telemetry, and no personal data in logs.** Use `QLoggingCategory` (`kiscsi.backend`, `kiscsi.kcm`), off by default.

---

## 7. Development environment

The Debian distrobox ships KF6 6.13, but the host runs 6.33. Build in a Fedora 45 box that matches the host:

```bash
distrobox create -n kiscsi-dev -i registry.fedoraproject.org/fedora-toolbox:45
```

```bash
distrobox enter kiscsi-dev -- sudo dnf install -y cmake extra-cmake-modules gcc-c++ qt6-qtbase-devel qt6-qtdeclarative-devel kf6-kcmutils-devel kf6-kirigami-devel kf6-ki18n-devel kf6-kcoreaddons-devel kf6-solid-devel clang-tools-extra
```

Build inside the box. Run `kcmshell6` on the host (or from the box, since it shares the session and system bus). Outside demo mode the page needs the helper installed system-wide.

---

## 8. Risks and open questions

| Risk | Mitigation |
|---|---|
| **Confirmed:** the UDisks iSCSI module ships only on Fedora and RHEL, and it depends on a deprecated patched `libiscsi` | **Resolved:** helper-only, plain `iscsiadm`, which every distribution packages |
| **Confirmed:** Fedora defaults to `node.startup=automatic`, and UDisks discovery writes records for **every** target it finds | **Resolved:** discovery is `-o nonpersistent`; only connected targets get a record, and the helper sets its startup mode explicitly |
| A custom root helper needs a security review, and KDE may prefer a system service | Keep it small and table-driven (section 3a); ask KDE (docs/PROPOSAL.md, question 2) |
| `-o nonpersistent` may still create a discovery record (per the `iscsiadm` README) | Harmless (address only, no auto-login); confirm on a real target |
| A target name may not be an IQN (seen live) | Validate loosely: reject only empty names and control characters |
| A slow or dead portal blocks discovery | Async calls, timeouts, and a cancel button |
| Disconnecting while a filesystem is mounted risks data loss | Refused while mounted (checked through Solid; refused too if Solid sees nothing); the user ejects in Dolphin first |

**Open:** final project and package name (`kiscsi` / `kcm_iscsi`?) and the license (GPL-2.0-or-later is the KDE default).
