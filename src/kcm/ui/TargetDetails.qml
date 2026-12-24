// SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
// AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.

// Details of one connected target (Windows: the Properties and Devices dialogs).
// Opened from a row in "Connected Targets"; read-only.

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kcmutils as KCM

KCM.SimpleKCM {
    id: page

    required property string targetName
    required property string portal

    // Read again whenever the connected targets change, so the page never shows stale facts.
    property var details: kcm.sessionDetails(targetName, portal)

    title: targetName

    Connections {
        target: kcm
        function onSessionsUpdated() {
            page.details = kcm.sessionDetails(page.targetName, page.portal);
        }
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        visible: page.details.targetName === undefined
        icon.name: "network-disconnect"
        text: i18nc("@info:placeholder", "No longer connected")
    }

    Kirigami.FormLayout {
        visible: page.details.targetName !== undefined

        QQC2.Label {
            Kirigami.FormData.label: i18nc("@label", "Target:")
            text: page.details.targetName ?? ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
        QQC2.Label {
            Kirigami.FormData.label: i18nc("@label storage server address", "Server:")
            text: page.details.portal ?? ""
            textFormat: Text.PlainText
        }
        QQC2.Label {
            Kirigami.FormData.label: i18nc("@label", "Status:")
            text: page.details.state ?? ""
        }
        QQC2.Label {
            Kirigami.FormData.label: i18nc("@label kernel session name and open-iscsi interface", "Session:")
            text: i18nc("@info session name, interface name", "%1 (interface %2)", page.details.sessionId ?? "", page.details.iface ?? "")
            textFormat: Text.PlainText
        }

        // One section per disk this target provides.
        Repeater {
            model: page.details.disks ?? []

            delegate: ColumnLayout {
                id: disk
                required property var modelData

                Kirigami.FormData.label: i18nc("@title:group iSCSI LUN number", "Disk (LUN %1):", disk.modelData.lun)
                Kirigami.FormData.labelAlignment: Qt.AlignTop
                spacing: Kirigami.Units.smallSpacing

                QQC2.Label {
                    text: disk.modelData.product === ""
                        ? i18nc("@info device path, size", "%1, %2", disk.modelData.device, disk.modelData.size)
                        : i18nc("@info device path, size, vendor and model", "%1, %2 (%3)", disk.modelData.device, disk.modelData.size, disk.modelData.product)
                    textFormat: Text.PlainText
                }
                QQC2.Label {
                    text: !disk.modelData.mountsKnown
                        ? i18nc("@info", "Could not check where it is mounted.")
                        : disk.modelData.mountPoints.length === 0
                            ? i18nc("@info", "Not mounted")
                            : i18nc("@info list of folders", "Mounted at %1", disk.modelData.mountPoints.join(", "))
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                RowLayout {
                    QQC2.Button {
                        visible: kcm.dolphinAvailable
                        enabled: !kcm.busy
                        icon.name: "system-file-manager"
                        text: i18nc("@action:button", "Open in Dolphin")
                        onClicked: kcm.openInDolphin(disk.modelData.device)
                    }
                    QQC2.Button {
                        visible: kcm.filelightAvailable
                        enabled: !kcm.busy
                        icon.name: "filelight"
                        text: i18nc("@action:button", "Open in Filelight")
                        onClicked: kcm.openInFilelight(disk.modelData.device)
                    }
                    QQC2.Button {
                        visible: kcm.partitionManagerAvailable
                        icon.name: "partitionmanager"
                        text: i18nc("@action:button", "Open in Partition Manager")
                        onClicked: kcm.openInPartitionManager(disk.modelData.device)
                    }
                }
            }
        }
    }
}
