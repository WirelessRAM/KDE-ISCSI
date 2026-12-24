// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigami.delegates as KD
import org.kde.kcmutils as KCM

// The iSCSI page. Layout, top to bottom (mirrors the Windows iSCSI Initiator):
//   messages · Quick Connect bar · Connected targets · Discovered targets
// All logic lives in C++ (kcm_iscsi.cpp); this file only shows state and forwards clicks.
KCM.SimpleKCM {
    id: root

    header: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: kcm.demoMode
            type: Kirigami.MessageType.Information
            text: i18nc("@info", "Demo mode: these targets and disks are made up. Nothing on this computer is changed.")
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: kcm.errorText !== ""
            type: Kirigami.MessageType.Error
            text: kcm.errorText
            // A Dismiss action rather than the built-in close button: the close button
            // hides the message for good, so a later message would never show.
            actions: Kirigami.Action {
                text: i18nc("@action:button", "Dismiss")
                icon.name: "dialog-close"
                onTriggered: kcm.clearMessages()
            }
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            visible: kcm.infoText !== ""
            type: Kirigami.MessageType.Positive
            text: kcm.infoText
            // A Dismiss action rather than the built-in close button: the close button
            // hides the message for good, so a later message would never show.
            actions: Kirigami.Action {
                text: i18nc("@action:button", "Dismiss")
                icon.name: "dialog-close"
                onTriggered: kcm.clearMessages()
            }
        }

        RowLayout {
            spacing: Kirigami.Units.smallSpacing

            QQC2.TextField {
                id: portalField
                Layout.fillWidth: true
                enabled: !kcm.busy
                placeholderText: i18nc("@info:placeholder", "Enter storage server address, e.g. 192.168.1.50")
                Accessible.name: i18nc("@label:textbox", "Storage server address")
                onAccepted: if (text.trim() !== "") kcm.quickConnect(text)
            }

            // Only look: list what the server offers, connect to nothing (Windows: Discovery tab).
            QQC2.Button {
                enabled: !kcm.busy && portalField.text.trim() !== ""
                icon.name: "edit-find"
                text: i18nc("@action:button", "Discover Targets")
                onClicked: kcm.discoverTargets(portalField.text)
            }

            // Look, and connect straight away if the server offers exactly one target.
            QQC2.Button {
                enabled: !kcm.busy && portalField.text.trim() !== ""
                icon.name: "network-connect"
                text: i18nc("@action:button", "Quick Connect")
                onClicked: kcm.quickConnect(portalField.text)
            }
        }

        RowLayout {
            visible: kcm.busy
            spacing: Kirigami.Units.smallSpacing

            QQC2.BusyIndicator {
                running: kcm.busy
                Layout.preferredHeight: Kirigami.Units.iconSizes.medium
                Layout.preferredWidth: Kirigami.Units.iconSizes.medium
            }
            QQC2.Label {
                Layout.fillWidth: true
                text: kcm.busyText
                wrapMode: Text.Wrap
            }
        }
    }

    ColumnLayout {
        spacing: 0

        // ---- Connected targets ------------------------------------------------
        Kirigami.ListSectionHeader {
            Layout.fillWidth: true
            visible: sessionsRepeater.count > 0
            text: i18nc("@title:group", "Connected Targets")
        }

        Repeater {
            id: sessionsRepeater
            model: kcm.sessions

            delegate: QQC2.ItemDelegate {
                id: sessionDelegate

                required property int index
                required property string targetName
                required property string portal
                required property string status
                required property var disks
                required property var devicePaths

                Layout.fillWidth: true
                Kirigami.StyleHints.useAlternateBackgroundColor: true
                Accessible.name: i18nc("@action:button %1 target name", "Show details of %1", targetName)
                // Clicking the row opens its Details page, like other System Settings lists.
                onClicked: openDetails()

                function openDetails() {
                    kcm.push("TargetDetails.qml", {
                        targetName: sessionDelegate.targetName,
                        portal: sessionDelegate.portal
                    });
                }

                contentItem: ColumnLayout {
                    spacing: Kirigami.Units.smallSpacing

                    RowLayout {
                        KD.IconTitleSubtitle {
                            Layout.fillWidth: true
                            icon.name: "network-server-database"
                            title: sessionDelegate.targetName
                            subtitle: i18nc("@info portal address · connection status", "%1 · %2", sessionDelegate.portal, sessionDelegate.status)
                        }
                        QQC2.ToolButton {
                            icon.name: "documentinfo"
                            text: i18nc("@action:button", "Details")
                            display: QQC2.AbstractButton.IconOnly
                            Accessible.name: i18nc("@action:button %1 target name", "Show details of %1", sessionDelegate.targetName)
                            QQC2.ToolTip.text: text
                            QQC2.ToolTip.visible: hovered || visualFocus
                            onClicked: sessionDelegate.openDetails()
                        }
                        QQC2.Button {
                            text: i18nc("@action:button", "Disconnect")
                            icon.name: "network-disconnect"
                            Accessible.name: i18nc("@action:button %1 target name", "Disconnect %1", sessionDelegate.targetName)
                            enabled: !kcm.busy
                            onClicked: kcm.disconnectSession(sessionDelegate.index)
                        }
                    }

                    // One line per disk this target provides.
                    Repeater {
                        model: sessionDelegate.disks

                        delegate: RowLayout {
                            id: diskRow
                            required property int index
                            required property string modelData

                            Layout.leftMargin: Kirigami.Units.iconSizes.medium + Kirigami.Units.largeSpacing
                            spacing: Kirigami.Units.smallSpacing

                            Kirigami.Icon {
                                source: "drive-harddisk"
                                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                                Layout.preferredHeight: Kirigami.Units.iconSizes.small
                            }
                            QQC2.Label {
                                Layout.fillWidth: true
                                text: diskRow.modelData
                                elide: Text.ElideRight
                            }
                            QQC2.ToolButton {
                                id: openButton
                                readonly property string devicePath: sessionDelegate.devicePaths[diskRow.index]
                                visible: kcm.dolphinAvailable || kcm.filelightAvailable || kcm.partitionManagerAvailable
                                enabled: !kcm.busy
                                icon.name: "document-open"
                                text: i18nc("@action:button opens a menu of apps", "Open")
                                Accessible.name: i18nc("@action:button %1 device path", "Open %1", devicePath)
                                // Makes the style draw the small "opens a menu" arrow.
                                Accessible.role: Accessible.ButtonMenu
                                down: pressed || openMenu.visible
                                onClicked: openMenu.popup(openButton, 0, openButton.height)

                                QQC2.Menu {
                                    id: openMenu
                                    QQC2.MenuItem {
                                        visible: kcm.dolphinAvailable
                                        height: visible ? implicitHeight : 0
                                        icon.name: "system-file-manager"
                                        text: i18nc("@action:inmenu", "Open in Dolphin")
                                        onTriggered: kcm.openInDolphin(openButton.devicePath)
                                    }
                                    QQC2.MenuItem {
                                        visible: kcm.filelightAvailable
                                        height: visible ? implicitHeight : 0
                                        icon.name: "filelight"
                                        text: i18nc("@action:inmenu shows what uses the disk's space", "Open in Filelight")
                                        onTriggered: kcm.openInFilelight(openButton.devicePath)
                                    }
                                    QQC2.MenuItem {
                                        visible: kcm.partitionManagerAvailable
                                        height: visible ? implicitHeight : 0
                                        icon.name: "partitionmanager"
                                        text: i18nc("@action:inmenu", "Open in Partition Manager")
                                        onTriggered: kcm.openInPartitionManager(openButton.devicePath)
                                    }
                                }
                            }
                        }
                    }

                    QQC2.Label {
                        visible: sessionDelegate.disks.length === 0
                        Layout.leftMargin: Kirigami.Units.iconSizes.medium + Kirigami.Units.largeSpacing
                        text: i18nc("@info", "No disks from this target yet.")
                        opacity: 0.7
                    }
                }
            }
        }

        // ---- Discovered targets -----------------------------------------------
        Kirigami.ListSectionHeader {
            Layout.fillWidth: true
            visible: targetsRepeater.count > 0
            text: i18nc("@title:group", "Discovered Targets")
        }

        Repeater {
            id: targetsRepeater
            model: kcm.targets

            delegate: QQC2.ItemDelegate {
                id: targetDelegate

                required property int index
                required property string targetName
                required property string portal
                required property bool connected

                Layout.fillWidth: true
                Kirigami.StyleHints.useAlternateBackgroundColor: true
                hoverEnabled: false
                down: false

                contentItem: RowLayout {
                    KD.IconTitleSubtitle {
                        Layout.fillWidth: true
                        icon.name: targetDelegate.connected ? "network-connect" : "network-disconnect"
                        title: targetDelegate.targetName
                        subtitle: targetDelegate.connected
                                  ? i18nc("@info portal address", "%1 · Connected", targetDelegate.portal)
                                  : i18nc("@info portal address", "%1 · Inactive", targetDelegate.portal)
                    }
                    QQC2.Button {
                        visible: !targetDelegate.connected
                        text: i18nc("@action:button", "Connect")
                        icon.name: "network-connect"
                        Accessible.name: i18nc("@action:button %1 target name", "Connect to %1", targetDelegate.targetName)
                        enabled: !kcm.busy
                        onClicked: kcm.connectTarget(targetDelegate.index)
                    }
                    QQC2.ToolButton {
                        visible: !targetDelegate.connected
                        icon.name: "edit-delete-remove"
                        text: i18nc("@action:button", "Forget this target")
                        Accessible.name: i18nc("@action:button %1 target name", "Forget %1", targetDelegate.targetName)
                        display: QQC2.AbstractButton.IconOnly
                        enabled: !kcm.busy
                        QQC2.ToolTip.text: text
                        QQC2.ToolTip.visible: hovered || visualFocus
                        onClicked: kcm.removeTarget(targetDelegate.index)
                    }
                }
            }
        }

        // ---- Remembered servers (Windows: "Target Portals") ---------------------
        Kirigami.ListSectionHeader {
            Layout.fillWidth: true
            visible: serversRepeater.count > 0
            text: i18nc("@title:group", "Storage Servers")
        }

        Repeater {
            id: serversRepeater
            model: kcm.servers

            delegate: QQC2.ItemDelegate {
                id: serverDelegate

                required property int index
                required property string modelData

                Layout.fillWidth: true
                Kirigami.StyleHints.useAlternateBackgroundColor: true
                hoverEnabled: false
                down: false

                contentItem: RowLayout {
                    KD.IconTitleSubtitle {
                        Layout.fillWidth: true
                        icon.name: "network-server"
                        title: serverDelegate.modelData
                    }
                    QQC2.Button {
                        text: i18nc("@action:button look up this server's targets again", "Refresh")
                        icon.name: "view-refresh"
                        Accessible.name: i18nc("@action:button %1 server address", "Refresh %1", serverDelegate.modelData)
                        enabled: !kcm.busy
                        onClicked: kcm.refreshServer(serverDelegate.index)
                    }
                    QQC2.ToolButton {
                        // HIG: a red X (edit-delete-remove) for removing an item that can be added back.
                        icon.name: "edit-delete-remove"
                        text: i18nc("@action:button", "Remove from list")
                        Accessible.name: i18nc("@action:button %1 server address", "Remove %1 from list", serverDelegate.modelData)
                        display: QQC2.AbstractButton.IconOnly
                        enabled: !kcm.busy
                        QQC2.ToolTip.text: i18nc("@info:tooltip", "Remove from this list. Nothing on the server or this computer changes.")
                        QQC2.ToolTip.visible: hovered || visualFocus
                        onClicked: kcm.removeServer(serverDelegate.index)
                    }
                }
            }
        }
    }

    // Shown when the page has nothing to list yet.
    Kirigami.PlaceholderMessage {
        parent: root
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: sessionsRepeater.count === 0 && targetsRepeater.count === 0 && serversRepeater.count === 0
        icon.name: "network-server-database"
        text: i18nc("@info:placeholder", "No iSCSI targets yet")
        explanation: i18nc("@info:usagetip", "Type the address of your storage server above. Discover Targets lists what it offers; Quick Connect also connects if it offers just one.")
    }

    footer: ColumnLayout {
        spacing: 0

        // This computer's iSCSI name, which storage servers use in their access rules
        // (Windows shows it on the Configuration tab). Hidden if it can't be read.
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Kirigami.Units.largeSpacing
            Layout.rightMargin: Kirigami.Units.largeSpacing
            visible: kcm.initiatorName !== ""
            spacing: Kirigami.Units.smallSpacing

            QQC2.Label {
                text: i18nc("@label", "This computer's initiator name:")
            }
            QQC2.Label {
                // Takes only the room it needs (shrinking if the window is narrow),
                // so the Copy button sits right next to the name.
                Layout.fillWidth: true
                Layout.maximumWidth: implicitWidth
                text: kcm.initiatorName
                elide: Text.ElideMiddle
                font.family: "monospace"
                Accessible.name: i18nc("@label", "Initiator name")
            }
            QQC2.ToolButton {
                icon.name: "edit-copy"
                text: i18nc("@action:button", "Copy")
                display: QQC2.AbstractButton.IconOnly
                Accessible.name: i18nc("@action:button", "Copy initiator name")
                QQC2.ToolTip.text: i18nc("@info:tooltip", "Copy the initiator name")
                QQC2.ToolTip.visible: hovered || visualFocus
                onClicked: kcm.copyInitiatorName()
            }
            Item {
                Layout.fillWidth: true
            }
        }

        QQC2.Label {
            // Transparency: this page is a prototype and says so.
            Layout.fillWidth: true
            padding: Kirigami.Units.smallSpacing
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            font: Kirigami.Theme.smallFont
            opacity: 0.7
            text: i18nc("@info", "AI-generated prototype (written with Claude). Not for production use.")
        }
    }

    Kirigami.PromptDialog {
        id: diskInUseDialog
        property string targetName
        property var mountPoints: []
        title: i18nc("@title:window", "Disconnect Disk in Use?")
        subtitle: i18nc("@info %1 target name, %2 list of folders",
                        "A disk from %1 is in use at:\n%2\n\nThe safest way is to close any open files, eject it in Dolphin or the Disks & Devices widget, and try again.\n\nDisconnect Anyway first tries to unmount it, which saves pending changes. If a program still has files open there, it may lose unsaved changes.",
                        targetName, mountPoints.join("\n"))
        // Cancel is the safe default; the risky choice is spelled out on its own button.
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: Kirigami.Action {
            text: i18nc("@action:button", "Disconnect Anyway")
            icon.name: "network-disconnect"
            onTriggered: {
                diskInUseDialog.close();
                kcm.disconnectAnyway();
            }
        }
    }

    Connections {
        target: kcm
        function onDiskInUse(targetName, mountPoints) {
            diskInUseDialog.targetName = targetName;
            diskInUseDialog.mountPoints = mountPoints;
            diskInUseDialog.open();
        }
    }
}
