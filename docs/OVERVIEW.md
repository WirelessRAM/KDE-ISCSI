> **⚠️ AI-generated prototype.** Claude (Anthropic's AI) wrote all of this code and documentation,
> working from the requests of a non-developer. It is **not for production use**. It exists only to
> show KDE developers what is being asked for. Review everything before reusing any of it.

# How KDE-ISCSI works, in plain language

## What it is for

On Windows, connecting a computer to network storage (an "iSCSI target") takes one panel:
type the storage server's address, click **Quick Connect**, and a new disk appears.
KDE Plasma has no equivalent. KDE-ISCSI is a prototype of that panel as a page in **System Settings**.

## The four parts

```
 System Settings page  ──►  client library  ──►  small root helper  ──►  iscsiadm
   (src/kcm)                 (src/lib)            (src/helper)          (the standard Linux iSCSI tool)
                                   both use  ──►  shared checks (src/common)
```

### 1. The System Settings page (`src/kcm/`)
This is what the user sees. It is built only from KDE's standard components, so it looks
and behaves like every other System Settings page.

| File | What it does |
|---|---|
| `ui/main.qml` | The screen: message banners, the address bar with **Discover Targets** and **Quick Connect**, "Connected Targets" (each with its disks), "Discovered Targets", "Storage Servers" (servers looked up before, with **Refresh** and **Remove**) and, at the bottom, this computer's initiator name with a **Copy** button. It contains no logic of its own; it only shows state and passes clicks on. |
| `ui/TargetDetails.qml` | The **Details** sub-page of a connected target (Windows: its Properties and Devices dialogs): server, status, kernel session, and each disk with its size, model and where it is mounted. Read-only. |
| `kcm_iscsi.cpp` | Runs the Quick Connect steps in order and turns failures into short messages a non-expert can act on. It does one thing at a time, so it is easy to follow. |
| `kcmiscsidata.cpp` | Tells System Settings whether to **show the page at all**. It is hidden unless the iSCSI tools (`iscsiadm`) are installed, so people who don't use iSCSI never see it. |

**Safety built into the page:**
- **Disconnecting a disk that is in use stops and asks first,** in a "Disconnect Disk in Use?" dialog that says where it is mounted. Cancel is the default. **Disconnect Anyway** first unmounts it through Solid, the same as Eject in Dolphin, so pending changes are saved, then disconnects even if that didn't work and says so. If Solid can't see the computer's volumes at all, the page can't tell, so it refuses too.
- **Open** (a button on each disk) offers the apps that are installed: Dolphin, Filelight and Partition Manager. **Open in Dolphin** opens the disk's files. If it isn't mounted yet, it is mounted first through Solid, exactly as clicking it in Dolphin's Devices panel would (usually at `/run/media/<user>/<label>`). Locked encrypted disks must be unlocked in Dolphin. **Open in Filelight** (when Filelight is installed) works the same way and shows what is using the disk's space.
- **Remembered servers** are kept in the user's own settings file (`~/.config/kcm_iscsirc`), not in the system, so remembering or removing one needs no password and changes nothing else. A server is remembered once it has answered a look-up. The very first time the page opens, the list starts with the servers of targets that are already connected, so it isn't empty until the next look-up; after that a removed server stays removed. Demo mode keeps them in memory only.
- **A small line at the bottom of the page** says it is an AI-generated prototype.

### 2. The client library (`src/lib/`)
This part runs as the logged-in user, with no special rights.

| File | What it does |
|---|---|
| `portal.cpp` | Checks what the user typed ("192.168.1.50", "[fd00::5]:3260", "nas.local") and explains mistakes in plain words. |
| `iscsiclient.cpp` | Sends each request (look up, connect, disconnect, forget) to the root helper through **KAuth**, KDE's standard way to run something as administrator. KAuth shows the familiar administrator-password dialog, so we write no password handling of our own. It also reads which targets are connected, again whenever **Solid** (KDE's device library, which Dolphin also uses) reports a disk appearing or disappearing, plus a slow check every 10 seconds for a dropped connection, which changes no disk. |
| `targetsmodel.cpp` | The "Discovered Targets" list on screen. |
| `sessionsmodel.cpp` | The "Connected Targets" list on screen, with each target's disks. |
| `systemstate.cpp` | Read-only questions about the computer: where a disk, its partitions and any encrypted or LVM volumes on it are mounted (the volumes come from `/sys`, the mount state from Solid), and whether `iscsiadm` is installed. |
| `iscsiclient_demo.cpp` | **Demo mode** (see below). |

### 3. The root helper (`src/helper/`)
This is the **only** code that runs with administrator rights, so it is deliberately small.
It runs the standard `iscsiadm` tool, and it can do exactly four things, plus one read:

| Request | What it runs |
|---|---|
| **Look up** a server | `iscsiadm -m discoverydb -t sendtargets -p SERVER -o nonpersistent --discover`. "nonpersistent" means: only list what the server offers, **save nothing**. |
| **Connect** | Create the target's saved record if there is none yet (an existing one is left as it is, so a saved password is kept), log in, and only if that worked, set it to **reconnect at startup**. If the login fails, a record it just created is deleted again. |
| **Disconnect** | Log out, then set it to **stay disconnected after a restart**. |
| **Forget** | Delete the saved record. Refused while the target is connected. |
| **Read the initiator name** | Reads the one `InitiatorName=` line of `/etc/iscsi/initiatorname.iscsi` (a file only the administrator can read) and checks it looks like an iSCSI name. This is a separate permission that asks **no password**, because the name is not secret: storage servers see it on every connection. |

It has no "run any command" feature. Every value it receives is checked again on its own side,
even though the page already checked it, and anything a server sends back is checked too. It never
uses a shell, it throws away `iscsiadm`'s output (which can contain saved passwords) except the list
of targets, and it never logs what it is working on.

The four changes share **one** permission ("Manage iSCSI storage connections"), so a Quick Connect asks
for the administrator password once, and not again for a few minutes.

### 4. Shared checks (`src/common/`)
This code is used by both the helper and the client library:
- **Input checks:** what counts as a valid target name, IP address, server name or port.
- **Session reading:** which targets are connected right now, and which disks they provide. This is read from files the Linux kernel already publishes to every user (`/sys`), so it needs no password.
- **The helper's work:** the exact `iscsiadm` command lines, in order, and reading the list of targets a server returns.

## Discover Targets and Quick Connect

Like the Windows iSCSI Initiator, there are two ways to start:
- **Discover Targets** only asks the server what it offers and lists it under "Discovered Targets". Nothing is connected; the user clicks **Connect** on the one they want.
- **Quick Connect** does the same, and if the server offers exactly one target, connects to it straight away.

Step by step:

1. The user types an address and clicks one of the two buttons.
2. The page checks the address. If it is wrong, it says why in plain words.
3. The helper asks the server which targets it offers. A password dialog appears the first time.
   **Nothing is saved on the computer** by looking.
4. With Quick Connect, if the server offers exactly one target, it connects right away, as on Windows. Otherwise (and always with Discover Targets) the user picks from the list.
   - **A target you connect to reconnects automatically every time the computer starts,** like a Windows "Favorite Target". This is iSCSI storage, not a casual shared folder, so staying connected is the expected behaviour.
   - **Disconnecting turns that off again,** so Connected means "comes back after a restart" and Disconnected means "stays off". Windows would also need you to remove it from the Favorites tab.
5. The new disk appears in Dolphin and the Device Notifier without any extra step.

## Demo mode

Start the page with `KISCSI_DEMO=1` and it shows made-up targets and disks, so anyone can click
through it without a storage server.
- **Nothing on the computer is read or changed**, and a banner on the page says so.
- The server 192.0.2.11 offers one target (to show Quick Connect connecting by itself); any other address offers two.
- The automatic tests use demo mode too.

```bash
KISCSI_DEMO=1 QT_PLUGIN_PATH=$PWD/build/bin kcmshell6 kcm_iscsi
```

## How it is checked

`tools/check.sh` builds everything, then:
- runs **9 automatic tests**: input checks fed deliberately hostile values, the helper's commands run against a fake `iscsiadm`, session reading from a fake `/sys`, the read-only system checks, the on-screen lists, whether System Settings shows the page, and a **full click-through of the page in demo mode** that fails on any warning;
- opens the page invisibly, normally and in demo mode, and fails on any error;
- checks code formatting and license labels.

## Known gaps (to be honest about)

- **Not tested against real storage.** No real connect or disconnect has run yet, because there is no test server. The full flow has only run in demo mode.
- **The helper has never run as root.** Its logic is tested against a fake `iscsiadm`. A Fedora test package now installs it (`packaging/fedora/`); `docs/TESTING.md` is the step-by-step test to run with it. Without the package, the page can't change anything outside demo mode, and says the administrator part is not installed.
- **Looking up a server may leave a small "discovery record"** in `/var/lib/iscsi/send_targets`, according to the `iscsiadm` documentation. It holds only the server's address and does not connect anything at startup.
- **Targets saved earlier but not connected** are not listed when the page opens, because their records can only be read as administrator. Look the server up again to see them.
- **Swap is not checked.** A disk used as swap space is not reported as "in use" (Solid lists only mounted file systems).
- **Servers aren't remembered.** Unlike Windows' Discovery tab, the page doesn't keep a list of servers between visits; type the address again.
- **No passwords (CHAP).** Targets that need a password can't be connected yet.
- The copyright holder is a placeholder ("KDE-ISCSI Authors").
