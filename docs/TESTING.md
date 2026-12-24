> **⚠️ AI-generated prototype.** Claude (Anthropic's AI) wrote this code and this test plan,
> directed by a non-developer. It is **not for production use**. Install it only on a test machine,
> and only to try it out.

# Trying KDE-ISCSI against a real iSCSI server

This is the manual test that has never been run: the page and its root helper against real
storage. It takes about half an hour, including three restarts.

## Before you start: use a throwaway disk

iSCSI hands over a **raw disk**, not a shared folder. If two computers use the same iSCSI disk at
the same time, each overwrites the other's changes and the file system is **corrupted**.

- **On the storage server, create a new, empty test target** (on TrueNAS: a small zvol, an extent
  and a target, e.g. named `kiscsi-test`). Use only that one below.
- **Don't connect to targets another computer uses** (for example a Windows PC's drive). Discovering
  them is harmless; connecting is not.
- **Check Plasma's automatic mounting:** System Settings → Disks & Cameras → Device Auto-Mount. If
  it mounts new devices automatically, a connected disk is mounted (and used) straight away.

## 1. Build and install

In the project folder, build the package in the Fedora build box:

```bash
distrobox enter kiscsi-dev -- packaging/fedora/build-rpm.sh
```

Then install it on this computer (you will be asked for your password):

```bash
sudo dnf install ./build-rpm/RPMS/x86_64/kde-iscsi-0.1.0-0.9.prototype.fc45.x86_64.rpm
```

It installs the page, the helper (`/usr/libexec/kf6/kauth/kiscsi_helper`) and its polkit and
D-Bus files. To remove everything again: `sudo dnf remove kde-iscsi`.

## 2. Note what is saved before testing

These commands only read. Keep the output to compare later.

```bash
sudo iscsiadm -m node
```

```bash
sudo ls /var/lib/iscsi/send_targets
```

## 3. The test

Write down what happens at each step, especially anything that differs from "Expected".
Replace `192.0.2.50` with your server's address, and `kiscsi-test` with your test target's name.

| # | Do this | Expected |
|---|---|---|
| 1 | Open System Settings → Disks & Cameras | **iSCSI** is listed. |
| 2 | Type `192.0.2.50`, click **Discover Targets** | One password prompt. Then all of the server's targets are listed under "Discovered Targets". Nothing connects. |
| 3 | Run `sudo iscsiadm -m node` again | **Same list as in section 2.** Looking up must save nothing. (A new entry in `/var/lib/iscsi/send_targets` is expected and harmless.) |
| 4 | Restart the computer | Nothing new connects. |
| 5 | Look up the server again, click **Connect** on `kiscsi-test` | Usually no password prompt if within a few minutes of the last one. It moves to "Connected Targets" with its disk. The disk shows in Dolphin. |
| 6 | Run `sudo iscsiadm -m node -T kiscsi-test -o show \| grep node.startup` (use the full target name) | `node.startup = automatic` |
| 6b | Click **Open** on the disk, then **Open in Dolphin** (format it first in Partition Manager if it is new) | It is mounted (a password prompt may appear) and Dolphin opens it in a new window. If Filelight is installed, **Open in Filelight** shows what is using the disk's space. |
| 7 | Mount the disk in Dolphin (format it first if it is new), then click **Disconnect** | A "Disconnect Disk in Use?" dialog names where it is mounted. Click **Cancel**: nothing changes. |
| 8 | Eject it in Dolphin, then restart the computer | After the restart, `kiscsi-test` is connected again on its own. |
| 9 | Click **Disconnect** | It leaves "Connected Targets". Step 6's command now shows `manual`. |
| 10 | Restart the computer | It stays disconnected. |
| 11 | Look up the server, click **Forget this target** on `kiscsi-test` | It leaves the list. `sudo iscsiadm -m node` no longer shows it. |
| 12 | Type `192.0.2.99` (no server there), click **Discover Targets** | After up to a minute: "could not be reached". |
| 13 | Click **Discover Targets** again, then **Cancel** in the password prompt | "The password dialog was closed, so nothing was changed." (Wait at least 5 minutes after the last prompt, or polkit won't ask.) |
| 14 | On the throwaway target only: connect, mount it in Dolphin, click **Disconnect**, then **Disconnect Anyway** | It unmounts the disk (a password prompt may appear if it was mounted from `/etc/fstab`), then disconnects with the normal "Disconnected" message. If a program held a file open there, the message says it could not be unmounted first. |
| 15 | Look at the bottom of the page | "This computer's initiator name" shows, with no password prompt, and matches `sudo cat /etc/iscsi/initiatorname.iscsi`. **Copy** puts it on the clipboard. |
| 16 | Look at "Storage Servers" | `192.0.2.50` is listed (the first time the page opens, servers of already-connected targets are listed too) (and not `192.0.2.99`, which never answered). **Refresh** looks it up again; **Remove** takes it off the list and nothing else changes (`sudo iscsiadm -m node` is the same). It is still listed after closing and reopening System Settings. |
| 17 | Connect `kiscsi-test`, click its row (or its **Details** ⓘ button) | A sub-page shows the server, "Connected", the session, and the disk with its size and where it is mounted. Mounting or ejecting it in Dolphin updates the page within a few seconds. The back arrow returns to the main page. |

## 4. If something goes wrong

Start System Settings with the page's debug messages switched on:

```bash
QT_LOGGING_RULES="kiscsi.*=true" systemsettings kcm_iscsi
```

The helper's own messages, if any, are in the system log:

```bash
journalctl -b | grep -i -e kiscsi -e iscsi
```

Before sharing any output, check it for anything private (server names, addresses, user names).

## 5. Afterwards

- Remove the package: `sudo dnf remove kde-iscsi`. The saved record of anything still connected
  stays, like any `iscsiadm` record; forget or disconnect it first if you want it gone.
- Delete the test target on the server.
