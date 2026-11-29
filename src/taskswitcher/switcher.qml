/*
    SPDX-FileCopyrightText: 2026 Plasma Windows contributors
    SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
*/

// Plasma "Thumbnail Grid" layout drawn with the KDE color scheme the user
// picked (Kirigami theme). The window is opaque and only as large as the
// grid: the software scene graph used on Windows cannot draw translucent
// full-screen windows reliably. DWM rounds its corners and paints the live
// window thumbnails into the slots.

import QtQuick
import QtQuick.Window
import org.kde.kirigami as Kirigami

Window {
    id: root
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus
    visible: false
    title: "Plasma Task Switcher"
    color: Kirigami.Theme.backgroundColor

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.inherit: false

    readonly property int padding: Kirigami.Units.largeSpacing * 2
    readonly property int cellWidth: Kirigami.Units.gridUnit * 14
    readonly property int cellHeight: Kirigami.Units.gridUnit * 11
    readonly property int maxColumns: Math.max(1, Math.floor((Screen.width * 0.85 - padding * 2) / cellWidth))
    readonly property int columns: Math.max(1, Math.min(grid.count, maxColumns))
    readonly property int rows: Math.max(1, Math.ceil(grid.count / columns))
    readonly property int maxRows: Math.max(1, Math.floor((Screen.height * 0.85 - padding * 2) / cellHeight))

    width: columns * cellWidth + padding * 2
    height: Math.min(rows, maxRows) * cellHeight + padding * 2

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.2)
        radius: Kirigami.Units.cornerRadius
    }

    GridView {
        id: grid
        anchors.fill: parent
        anchors.margins: root.padding
        cellWidth: root.cellWidth
        cellHeight: root.cellHeight
        interactive: false
        clip: true
        model: switcher
        currentIndex: switcher.currentIndex
        highlightMoveDuration: 0
        onCurrentIndexChanged: positionViewAtIndex(currentIndex, GridView.Contain)
        onContentYChanged: thumbnailsMoved()
        signal thumbnailsMoved()

        highlight: Rectangle {
            color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.25)
            border.width: 2
            border.color: Kirigami.Theme.highlightColor
            radius: Kirigami.Units.cornerRadius
        }

        delegate: Item {
            id: cell
            width: grid.cellWidth
            height: grid.cellHeight
            required property int index
            required property string title
            required property string appName
            required property string iconSource

            // DWM draws the live window thumbnail over this slot
            Item {
                id: slot
                anchors {
                    left: parent.left
                    right: parent.right
                    top: parent.top
                    margins: Kirigami.Units.largeSpacing
                }
                height: parent.height - label.height - Kirigami.Units.largeSpacing * 3

                // shown when DWM has no thumbnail (minimized windows)
                Image {
                    anchors.centerIn: parent
                    source: cell.iconSource
                    width: Kirigami.Units.iconSizes.huge
                    height: width
                    sourceSize: Qt.size(width, height)
                    opacity: 0.6
                }

                function report() {
                    if (!switcher.visible) {
                        return;
                    }
                    const p = slot.mapToItem(null, 0, 0);
                    switcher.setThumbnailRect(cell.index, p.x, p.y, slot.width, slot.height);
                }
                Component.onCompleted: Qt.callLater(report)
                onWidthChanged: Qt.callLater(report)
                onHeightChanged: Qt.callLater(report)
                Connections {
                    target: grid
                    function onThumbnailsMoved() { Qt.callLater(slot.report) }
                }
                Connections {
                    target: root
                    function onWidthChanged() { Qt.callLater(slot.report) }
                    function onHeightChanged() { Qt.callLater(slot.report) }
                }
            }

            Row {
                id: label
                anchors {
                    bottom: parent.bottom
                    bottomMargin: Kirigami.Units.largeSpacing
                    horizontalCenter: parent.horizontalCenter
                }
                spacing: Kirigami.Units.smallSpacing

                Image {
                    source: cell.iconSource
                    width: Kirigami.Units.iconSizes.small
                    height: width
                    sourceSize: Qt.size(width * 2, height * 2)
                    anchors.verticalCenter: parent.verticalCenter
                    smooth: true
                }
                Text {
                    text: cell.title
                    color: Kirigami.Theme.textColor
                    font.family: Kirigami.Theme.defaultFont.family
                    font.pointSize: Kirigami.Theme.defaultFont.pointSize
                    elide: Text.ElideRight
                    width: Math.min(implicitWidth, cell.width - Kirigami.Units.largeSpacing * 2 - Kirigami.Units.iconSizes.small - label.spacing)
                    font.weight: cell.index === grid.currentIndex ? Font.DemiBold : Font.Normal
                }
            }

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                onEntered: switcher.currentIndex = cell.index
                onClicked: switcher.activate(cell.index)
            }
        }
    }
}
