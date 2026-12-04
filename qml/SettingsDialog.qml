import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

Window {
    id: settingsWindow
    title: "Dock Preferences & Physics"
    width: 520
    height: 620
    minimumWidth: 460
    minimumHeight: 500
    flags: Qt.Window | Qt.FramelessWindowHint
    color: "transparent"

    property point dragPosition: Qt.point(0, 0)

    Shortcut {
        sequence: "Escape"
        onActivated: settingsWindow.close()
    }
    Shortcut {
        sequence: "Ctrl+W"
        onActivated: settingsWindow.close()
    }

    Rectangle {
        id: bgBox
        anchors.fill: parent
        radius: 14
        color: dockManager.isDarkTheme ? Qt.rgba(0.12, 0.12, 0.14, 0.96) : Qt.rgba(0.96, 0.96, 0.98, 0.96)
        border.color: dockManager.isDarkTheme ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.14)
        border.width: 1

        // ── Draggable Title Bar ──
        Item {
            id: header
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 44

            MouseArea {
                anchors.fill: parent
                onPressed: (mouse) => {
                    settingsWindow.dragPosition = Qt.point(mouse.x, mouse.y);
                }
                onPositionChanged: (mouse) => {
                    var delta = Qt.point(mouse.x - settingsWindow.dragPosition.x, mouse.y - settingsWindow.dragPosition.y);
                    settingsWindow.x += delta.x;
                    settingsWindow.y += delta.y;
                }
            }

            Row {
                anchors.left: parent.left
                anchors.leftMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                spacing: 7

                Rectangle {
                    width: 12; height: 12; radius: 6
                    color: closeHover.containsMouse ? "#FF453A" : "#FF5F56"
                    border.color: "#E0443E"; border.width: 0.5
                    MouseArea {
                        id: closeHover; anchors.fill: parent; hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: settingsWindow.close()
                    }
                }
                Rectangle {
                    width: 12; height: 12; radius: 6
                    color: "#FFBD2E"
                    border.color: "#DEA123"; border.width: 0.5
                }
                Rectangle {
                    width: 12; height: 12; radius: 6
                    color: "#27C93F"
                    border.color: "#1AAB29"; border.width: 0.5
                }
            }

            Text {
                anchors.centerIn: parent
                text: "Dock Preferences & Physics"
                color: dockManager.isDarkTheme ? "#FFFFFF" : "#1A1A1A"
                font.pixelSize: 13
                font.weight: Font.DemiBold
                font.family: "SF Pro Display, Inter, Helvetica, sans-serif"
            }

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: dockManager.isDarkTheme ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.08)
            }
        }

        // ── Scrollable Controls Body ──
        ScrollView {
            id: scrollArea
            anchors.top: header.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: footerBar.top
            anchors.margins: 18
            clip: true
            contentWidth: availableWidth

            ColumnLayout {
                width: scrollArea.availableWidth
                spacing: 16

                // ── Section 1: Size & Zoom ──
                Text {
                    text: "Size & Magnification"
                    font.pixelSize: 13
                    font.weight: Font.Bold
                    color: dockManager.isDarkTheme ? "#FFFFFF" : "#1A1A1A"
                }

                // Base Icon Size
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Base Icon Size"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                        Item { Layout.fillWidth: true }
                        Text { text: Math.round(dockManager.baseIconWidth) + " px"; font.pixelSize: 12; font.weight: Font.DemiBold; color: "#0A84FF" }
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 36; to: 84; stepSize: 1
                        value: dockManager.baseIconWidth
                        onMoved: dockManager.baseIconWidth = value
                    }
                }

                // Max Magnification
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Zoom Effect Scale"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                        Item { Layout.fillWidth: true }
                        Text { text: dockManager.maxMagnification.toFixed(2) + "x"; font.pixelSize: 12; font.weight: Font.DemiBold; color: "#0A84FF" }
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 1.0; to: 2.6; stepSize: 0.05
                        value: dockManager.maxMagnification
                        onMoved: dockManager.maxMagnification = value
                    }
                }

                // Zoom Spread (Wave Width)
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Zoom Wave Spread"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                        Item { Layout.fillWidth: true }
                        Text { text: dockManager.zoomSpread.toFixed(1) + " icons"; font.pixelSize: 12; font.weight: Font.DemiBold; color: "#0A84FF" }
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 2.5; to: 9.0; stepSize: 0.5
                        value: dockManager.zoomSpread
                        onMoved: dockManager.zoomSpread = value
                    }
                }

                // Rotate / Tilt While Zoomed
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Tilt / Rotate While Zooming"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                        Item { Layout.fillWidth: true }
                        Text { text: dockManager.zoomTiltDegrees.toFixed(0) + "°"; font.pixelSize: 12; font.weight: Font.DemiBold; color: "#0A84FF" }
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: -18; to: 18; stepSize: 1
                        value: dockManager.zoomTiltDegrees
                        onMoved: dockManager.zoomTiltDegrees = value
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: dockManager.isDarkTheme ? Qt.rgba(1,1,1,0.08) : Qt.rgba(0,0,0,0.08) }

                // ── Section 2: Smoothness & Bouncing Physics ──
                Text {
                    text: "Smoothness & Bounce Physics"
                    font.pixelSize: 13
                    font.weight: Font.Bold
                    color: dockManager.isDarkTheme ? "#FFFFFF" : "#1A1A1A"
                }

                // Spring Stiffness (Responsiveness / Smoothness)
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Zoom Smoothness (Spring Stiffness)"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                        Item { Layout.fillWidth: true }
                        Text { text: dockManager.springStiffness.toFixed(2); font.pixelSize: 12; font.weight: Font.DemiBold; color: "#0A84FF" }
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 0.04; to: 0.30; stepSize: 0.01
                        value: dockManager.springStiffness
                        onMoved: dockManager.springStiffness = value
                    }
                }

                // Spring Damping (Silkiness vs Bouncy)
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Zoom Damping (Lower = Bouncier)"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                        Item { Layout.fillWidth: true }
                        Text { text: dockManager.springDamping.toFixed(2); font.pixelSize: 12; font.weight: Font.DemiBold; color: "#0A84FF" }
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 0.25; to: 0.85; stepSize: 0.01
                        value: dockManager.springDamping
                        onMoved: dockManager.springDamping = value
                    }
                }

                // Bounce on Click / Launch
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: "Bounce Icons on Click / Launch"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                    Item { Layout.fillWidth: true }
                    Switch {
                        checked: dockManager.bounceEnabled
                        onToggled: dockManager.bounceEnabled = checked
                    }
                }

                // Bounce Height
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    enabled: dockManager.bounceEnabled
                    opacity: enabled ? 1.0 : 0.45
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Bounce Height"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                        Item { Layout.fillWidth: true }
                        Text { text: Math.round(dockManager.bounceHeight) + " px"; font.pixelSize: 12; font.weight: Font.DemiBold; color: "#0A84FF" }
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 8; to: 42; stepSize: 1
                        value: dockManager.bounceHeight
                        onMoved: dockManager.bounceHeight = value
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: dockManager.isDarkTheme ? Qt.rgba(1,1,1,0.08) : Qt.rgba(0,0,0,0.08) }

                // ── Section 3: Glass, Blur & Behavior ──
                Text {
                    text: "Appearance & Behavior"
                    font.pixelSize: 13
                    font.weight: Font.Bold
                    color: dockManager.isDarkTheme ? "#FFFFFF" : "#1A1A1A"
                }

                // Glass Opacity
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Glass Background Opacity"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                        Item { Layout.fillWidth: true }
                        Text { text: Math.round(dockManager.glassOpacity * 100) + "%"; font.pixelSize: 12; font.weight: Font.DemiBold; color: "#0A84FF" }
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 0.10; to: 0.85; stepSize: 0.02
                        value: dockManager.glassOpacity
                        onMoved: dockManager.glassOpacity = value
                    }
                }

                // Corner Radius
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: "Dock Corner Radius"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                        Item { Layout.fillWidth: true }
                        Text { text: Math.round(dockManager.dockRadius) + " px"; font.pixelSize: 12; font.weight: Font.DemiBold; color: "#0A84FF" }
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 4; to: 28; stepSize: 1
                        value: dockManager.dockRadius
                        onMoved: dockManager.dockRadius = value
                    }
                }

                // Pin Dock
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: "Pin Dock (Keep Always Visible)"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                    Item { Layout.fillWidth: true }
                    Switch {
                        checked: dockManager.isDockPinned
                        onToggled: dockManager.isDockPinned = checked
                    }
                }

                // Dark / Light Theme
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: "Frosted Glass Theme"; font.pixelSize: 12; color: dockManager.isDarkTheme ? "#C8C8CE" : "#444" }
                    Item { Layout.fillWidth: true }
                    Button {
                        text: dockManager.isDarkTheme ? "Dark Glass" : "Light Glass"
                        onClicked: dockManager.isDarkTheme = !dockManager.isDarkTheme
                    }
                }
            }
        }

        // ── Footer Bar ──
        Rectangle {
            id: footerBar
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 54
            color: "transparent"

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: dockManager.isDarkTheme ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.08)
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 18

                Button {
                    text: "Reset Defaults"
                    onClicked: dockManager.resetPhysicsDefaults()
                }
                Item { Layout.fillWidth: true }
                Button {
                    text: "Done"
                    highlighted: true
                    onClicked: settingsWindow.close()
                }
            }
        }
    }
}
