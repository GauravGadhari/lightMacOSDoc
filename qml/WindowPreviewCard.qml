import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import org.kde.taskmanager as TaskManager
import org.kde.pipewire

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
    property bool isHovered: cardMouse.containsMouse || closeMouse.containsMouse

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

    readonly property string cleanUuid: root.windowId.replace("{", "").replace("}", "")

    TaskManager.ScreencastingRequest {
        id: screencastingRequest
        uuid: root.cleanUuid
        onNodeIdChanged: (id) => {
            console.log("[PipeWire] Got screencast nodeId:", id, "for uuid:", root.cleanUuid);
        }
    }

    PipeWireSourceItem {
        id: pipeWireItem
        anchors.fill: parent
        nodeId: screencastingRequest.nodeId
        allowDmaBuf: true
        z: 2

        onReadyChanged: console.log("[PipeWire] pipeWireItem ready:", ready, "nodeId:", nodeId, "streamSize:", streamSize.width, "x", streamSize.height)
        onStateChanged: console.log("[PipeWire] pipeWireItem state:", state, "error:", error())
    }

    // ── Pure Window Screenshot Fallback / Instant Underlay ──
    Image {
        id: previewImage
        anchors.fill: parent
        source: root.windowId !== "" ? ("image://windowpreview/" + root.windowId) : ""
        asynchronous: true
        cache: false
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
        visible: !pipeWireItem.ready && (status === Image.Ready || implicitWidth > 0)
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

    // ── Top-Right Close (×) Button ──
    Rectangle {
        id: closeBtn
        width: 24
        height: 24
        radius: 12
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 8
        anchors.rightMargin: 8
        z: 20

        opacity: root.isHovered ? 1.0 : 0.0
        visible: opacity > 0.01
        Behavior on opacity { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }

        color: closeMouse.containsMouse ? "#FF3B30" : Qt.rgba(0.12, 0.12, 0.14, 0.85)
        border.color: Qt.rgba(1, 1, 1, closeMouse.containsMouse ? 0.4 : 0.25)
        border.width: 1
        Behavior on color { ColorAnimation { duration: 120 } }

        scale: closeMouse.pressed ? 0.9 : (closeMouse.containsMouse ? 1.08 : 1.0)
        Behavior on scale { NumberAnimation { duration: 140; easing.type: Easing.OutBack } }

        // Crisp vector '×'
        Item {
            anchors.centerIn: parent
            width: 10
            height: 10
            Rectangle {
                anchors.centerIn: parent
                width: 10
                height: 1.6
                radius: 0.8
                color: "#FFFFFF"
                rotation: 45
                antialiasing: true
            }
            Rectangle {
                anchors.centerIn: parent
                width: 10
                height: 1.6
                radius: 0.8
                color: "#FFFFFF"
                rotation: -45
                antialiasing: true
            }
        }

        MouseArea {
            id: closeMouse
            anchors.fill: parent
            anchors.margins: -4
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: (mouse) => {
                mouse.accepted = true;
                var mgr = root.dockManagerRef || (typeof dockManager !== "undefined" ? dockManager : null);
                if (mgr) {
                    mgr.closeWindowById(root.windowId);
                }
            }
        }
    }
}
