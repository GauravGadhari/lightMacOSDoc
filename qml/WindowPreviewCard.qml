import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import MacDock.Windows 1.0

// Frameless Window Preview with sharp corners (no corner radius) and a smooth drop shadow
Item {
    id: root

    property string windowId: ""
    property string windowTitle: ""
    property bool windowMinimized: false
    property bool windowActive: false
    property string appIcon: ""
    property var dockManagerRef: null

    // Width provided by parent; height dynamically derived from window aspect ratio
    width: 360
    height: {
        if (pipeWireItem.streamSize.width > 0 && pipeWireItem.streamSize.height > 0) {
            var calcH = width * (pipeWireItem.streamSize.height / pipeWireItem.streamSize.width);
            return Math.min(240, Math.max(140, calcH));
        }
        if (previewImage.implicitWidth > 0 && previewImage.implicitHeight > 0) {
            var calcH = width * (previewImage.implicitHeight / previewImage.implicitWidth);
            return Math.min(240, Math.max(140, calcH));
        }
        return width * (10.0 / 16.0); // 225
    }

    // Hover state for subtle interactive feel
    property bool isHovered: cardMouse.containsMouse

    scale: isHovered ? 1.035 : 1.0
    Behavior on scale {
        NumberAnimation { duration: 200; easing.type: Easing.OutBack; easing.overshoot: 1.4 }
    }

    // ── Drop Shadow for Sharp Window ──
    Item {
        id: shadowContainer
        anchors.fill: parent
        z: -1
        visible: pipeWireItem.visible || previewImage.visible

        Rectangle {
            id: shadowSource
            anchors.fill: parent
            color: "#000000"
            visible: false
        }

        MultiEffect {
            anchors.fill: shadowSource
            source: shadowSource
            shadowEnabled: true
            autoPaddingEnabled: true
            shadowColor: Qt.rgba(0, 0, 0, 0.55)
            shadowBlur: 0.65
            shadowVerticalOffset: 6
            shadowHorizontalOffset: 0
        }
    }

    DwmThumbnailItem {
        id: pipeWireItem
        anchors.fill: parent
        windowId: root.windowId
        z: 2
    }

    // ── Pure Window Screenshot Fallback / Instant Underlay ──
    Image {
        id: previewImage
        anchors.fill: parent
        source: ""
        visible: false
        z: 1
    }

    // ── Minimal Loading / Uncached Fallback ──
    Item {
        anchors.fill: parent
        visible: !previewImage.visible && !pipeWireItem.visible
        z: 0

        Image {
            anchors.centerIn: parent
            width: 48
            height: 48
            source: root.appIcon
            fillMode: Image.PreserveAspectFit
            smooth: true
            opacity: 0.45
        }
    }

    // ── Click to Focus & Activate Window ──
    MouseArea {
        id: cardMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        z: 10

        onClicked: {
            var mgr = root.dockManagerRef || (typeof dockManager !== "undefined" ? dockManager : null);
            if (mgr) {
                mgr.activateWindow(root.windowId);
                mgr.dismissAllMenus();
            }
        }
    }
}
