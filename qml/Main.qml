import QtQuick
import QtQuick.Window
import org.kde.layershell as LayerShell

Window {
    id: root
    visible: true
    title: "macOS Dock"

    flags: isWayland ? Qt.FramelessWindowHint : (Qt.FramelessWindowHint | Qt.BypassWindowManagerHint)
    color: "transparent"

    LayerShell.Window.anchors: LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight
    LayerShell.Window.layer: LayerShell.Window.LayerOverlay
    LayerShell.Window.scope: "dock"
    LayerShell.Window.exclusionZone: 0
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    // Track pointer leaving the window completely
    HoverHandler {
        id: windowHoverHandler
        onHoveredChanged: {
            if (!hovered && !dockManager.isMenuOpen) {
                dockContainer.isMouseInside = false;
                dockContainer.dockMouseX = null;
                if (root.dockVisible) {
                    autoHideTimer.interval = 500;
                    autoHideTimer.restart();
                }
            }
        }
    }

    // ── NEVER RESIZE ──
    // Window is ALWAYS 220px × fullWidth. We MOVE it up/down instead.
    // Moving = no GPU buffer realloc = no black square flicker.
    width: realScreenWidth
    height: 380
    x: 0
    y: realScreenHeight - 380  // starts fully visible

    // ── Auto-Hide State ──
    property bool dockVisible: true
    property real dockSlideOffset: 0       // 0 = visible, slideDistance = hidden
    readonly property int slideDistance: 210

    // ═══════════════════════════════════════════════════════════════
    // HIDE: Slide content below window with gentle deceleration,
    // then move window down so only the top 6px remains as trigger.
    // ═══════════════════════════════════════════════════════════════
    NumberAnimation {
        id: slideHideAnim
        target: root
        property: "dockSlideOffset"
        to: root.slideDistance
        duration: 260
        easing.type: Easing.InQuad

        onStarted: {
            dockManager.dismissAllMenus();
        }

        onFinished: {
            dockManager.dismissAllMenus();
            if (root.dockVisible) return;
            dockManager.setAutoHidden(true);
            if (!isWayland) {
                root.y = realScreenHeight - 6;
            }
            dockManager.resetMask();
        }
    }

    // ═══════════════════════════════════════════════════════════════
    // SHOW: Spring-reveal with slight overshoot for a physical feel.
    // ═══════════════════════════════════════════════════════════════
    NumberAnimation {
        id: slideShowAnim
        target: root
        property: "dockSlideOffset"
        to: 0
        duration: 380
        easing.type: Easing.OutBack
        easing.overshoot: 0.65

        onStarted: {
            dockManager.dismissAllMenus();
        }

        onFinished: {
            dockContainer.syncPillBlur();
            dockContainer.requestMaskUpdate();
            if (!dockContainer.isMouseInside && !dockManager.isDockPinned) {
                autoHideTimer.restart();
            }
        }
    }

    // ── Auto-Hide Timer ──
    Timer {
        id: autoHideTimer
        interval: 650
        repeat: false
        onTriggered: {
            if (dockManager.isDockPinned) return;
            // Auto-hide when mouse is outside the dock and no menu is open
            if (!dockContainer.isMouseInside && !dockManager.isMenuOpen) {
                root.dockVisible = false;
            } else if (root.dockVisible && !dockContainer.isMouseInside) {
                // If blocked by menu, retry in 400ms so it doesn't stay stuck
                autoHideTimer.interval = 400;
                autoHideTimer.restart();
            }
        }
    }

    // ── Watchdog Timer: Guarantees dock never stays stuck open when cursor is away ──
    Timer {
        id: autoHideWatchdog
        interval: 800
        repeat: true
        running: root.dockVisible && !slideHideAnim.running && !dockManager.isDockPinned
        onTriggered: {
            if (dockManager.isDockPinned) return;
            if (!dockContainer.isMouseInside && !dockManager.isMenuOpen && root.dockVisible) {
                if (!autoHideTimer.running) {
                    autoHideTimer.interval = 400;
                    autoHideTimer.restart();
                }
            }
        }
    }

    // ── Reveal Settle Timer ──
    // Wait ~2 frames for compositor to process the window move
    // before making content visible and starting the slide animation.
    Timer {
        id: revealSettleTimer
        interval: 34
        repeat: false
        onTriggered: {
            dockManager.dismissAllMenus();
            dockContainer.opacity = 1;
            dockContainer.forceMaskUpdate();
            slideShowAnim.restart();
        }
    }


    // ── State Transitions ──
    onDockVisibleChanged: {
        dockManager.dismissAllMenus();
        if (dockVisible) {
            // ── REVEAL ──
            var wasMidHide = slideHideAnim.running;
            slideHideAnim.stop();
            revealSettleTimer.stop();
            dockManager.setAutoHidden(false);

            if (isWayland || wasMidHide) {
                // Smoothly reverse from the current dockSlideOffset with zero opacity flash
                dockContainer.opacity = 1;
                dockContainer.forceMaskUpdate();
                slideShowAnim.restart();
            } else {
                // X11 window was parked at screenH-6: hide content during window move
                dockContainer.opacity = 0;
                root.y = realScreenHeight - 380;
                revealSettleTimer.restart();
            }
        } else {
            // ── HIDE ──
            slideShowAnim.stop();
            revealSettleTimer.stop();
            slideHideAnim.restart();
        }
    }

    Component.onCompleted: {
        dockManager.setWindow(root);
        dockContainer.requestMaskUpdate();
    }

    // ═══════════════════════════════════════════════════════════════
    // EDGE TRIGGER at TOP of window (y=0).
    // When hidden: window at y=screenH-6, so this is the bottom
    //   6px of the physical screen → cursor hits it to reveal.
    // When visible: this is above the dock content. z:-1 puts it
    //   behind DockContainer, and the guard prevents any action.
    // ═══════════════════════════════════════════════════════════════
    MouseArea {
        id: edgeTrigger
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 6
        hoverEnabled: true
        z: -1

        onEntered: {
            if (!root.dockVisible) {
                root.dockVisible = true;
            }
        }
        onPositionChanged: {
            if (!root.dockVisible) {
                root.dockVisible = true;
            }
        }

        DropArea {
            anchors.fill: parent
            onEntered: (drag) => {
                drag.accept();
                dockContainer.isMouseInside = true;
                if (!root.dockVisible) {
                    root.dockVisible = true;
                }
            }
            onPositionChanged: (drag) => {
                drag.accept();
                dockContainer.isMouseInside = true;
                if (!root.dockVisible) {
                    root.dockVisible = true;
                }
            }
        }
    }

    // ── Dock Content ──
    DockContainer {
        id: dockContainer
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: -root.dockSlideOffset

        onIsMouseInsideChanged: {
            if (isMouseInside) {
                autoHideTimer.stop();
                if (!root.dockVisible) {
                    root.dockVisible = true;
                }
            } else {
                if (!dockManager.isMenuOpen && root.dockVisible) {
                    autoHideTimer.restart();
                }
            }
        }
    }

    SettingsDialog {
        id: settingsDialog
        visible: false
    }

    // ── Dock Manager Signals Connection ──
    Connections {
        target: dockManager
        function onSettingsRequested() {
            settingsDialog.show();
            settingsDialog.raise();
            settingsDialog.requestActivate();
        }
        function onIsDockPinnedChanged() {
            if (dockManager.isDockPinned) {
                autoHideTimer.stop();
                root.dockVisible = true;
            } else if (!dockContainer.isMouseInside) {
                autoHideTimer.interval = 500;
                autoHideTimer.restart();
            }
        }
        function onMouseLeftWindow() {
            if (dockManager.isMenuOpen) return;
            dockContainer.isMouseInside = false;
            dockContainer.dockMouseX = null;
            if (root.dockVisible) {
                autoHideTimer.interval = 400;
                autoHideTimer.restart();
            }
        }
        function onIsMenuOpenChanged() {
            if (dockManager.isMenuOpen) {
                dockContainer.dockMouseX = null;
            } else {
                if (!windowHoverHandler.hovered) {
                    dockContainer.isMouseInside = false;
                    dockContainer.dockMouseX = null;
                }
                if (!dockContainer.isMouseInside && root.dockVisible) {
                    autoHideTimer.interval = 500;
                    autoHideTimer.restart();
                }
            }
        }
        function onHasLaunchingAppChanged() {
            if (!dockManager.hasLaunchingApp && !dockContainer.isMouseInside && root.dockVisible) {
                autoHideTimer.interval = 600;
                autoHideTimer.restart();
            }
        }
    }
}
