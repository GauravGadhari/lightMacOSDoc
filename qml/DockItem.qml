import QtQuick
import QtQuick.Controls

Item {
    id: root

    required property var appData
    property int itemIndex: 0
    property var dockContainerRef: null
    
    // Spring state (driven by DockContainer's physicsTicker)
    property real lastWidth: 57.6
    property real currentWidth: 57.6

    // ── Morph Progress: 0.0 = collapsed/invisible, 1.0 = fully expanded ──
    // Items start at 1.0. Dynamically added items set to 0.0 and animate in onCompleted.
    property real morphProgress: 1.0

    // Hovered = dockMouseX is within this item's horizontal span (disabled on other items while dragging)
    property bool isHovered: {
        if (!dockContainerRef || dockContainerRef.dockMouseX === null) return false;
        if (dockContainerRef.isAnyDragging && !root.isDragging) return false;
        var center = mapToItem(null, width / 2, 0).x;
        return Math.abs(dockContainerRef.dockMouseX - center) < (width / 2);
    }
    property bool isDragging: false
    property bool isMarkedForRemoval: false

    // ── Smooth Drag & Neighbor Swap Glide Offsets ──
    property real dragOffsetX: 0.0
    property real dragOffsetY: 0.0
    property real dragTargetCenterWinX: 0.0
    property real swapSlideX: 0.0

    NumberAnimation {
        id: swapSlideAnim
        target: root
        property: "swapSlideX"
        to: 0.0
        duration: 280
        easing.type: Easing.OutBack
        easing.overshoot: 1.08
    }

    // Spring-based snap-back after drag release — overshoots slightly then settles
    ParallelAnimation {
        id: snapBackAnim
        NumberAnimation {
            target: root
            property: "dragOffsetX"
            to: 0.0
            duration: 300
            easing.type: Easing.OutBack
            easing.overshoot: 1.2
        }
        NumberAnimation {
            target: root
            property: "dragOffsetY"
            to: 0.0
            duration: 280
            easing.type: Easing.OutBack
            easing.overshoot: 0.8
        }
    }

    function triggerSwapGlide(initialOffset) {
        swapSlideAnim.stop();
        swapSlideX = initialOffset;
        swapSlideAnim.restart();
    }

    function syncDragPosition() {
        if (!isDragging) return;
        var slotCenterWinX = root.mapToItem(null, root.width / 2, 0).x;
        root.dragOffsetX = root.dragTargetCenterWinX - slotCenterWinX;
    }

    width: currentWidth * morphProgress
    height: currentWidth
    clip: false

    onWidthChanged: {
        if (dockContainerRef && dockContainerRef.itemsRowRef) {
            dockContainerRef.itemsRowRef.forceLayout();
        }
    }

    property bool isLaunching: false

    // ── Single jump (loops: 1) for switching / focusing an already running app ──
    // Uses OutBack for the ascent (spring overshoot) and InBounce decay on landing
    SequentialAnimation {
        id: singleJumpAnim
        running: false
        loops: 1

        NumberAnimation {
            target: bounceTranslate
            property: "y"
            from: 0; to: -dockManager.bounceHeight; duration: 170
            easing.type: Easing.OutBack
            easing.overshoot: 1.4
        }
        NumberAnimation {
            target: bounceTranslate
            property: "y"
            from: -dockManager.bounceHeight; to: 0; duration: 200
            easing.type: Easing.OutBounce
        }
    }

    // ── Continuous jump (loops: Animation.Infinite) while opening an app until window appears ──
    // Softer, more rhythmic cadence with a breathing pause
    SequentialAnimation {
        id: continuousJumpAnim
        running: false
        loops: Animation.Infinite

        NumberAnimation {
            target: bounceTranslate
            property: "y"
            from: 0; to: -30; duration: 200
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: bounceTranslate
            property: "y"
            from: -30; to: 0; duration: 220
            easing.type: Easing.OutBounce
        }
        PauseAnimation { duration: 80 }
    }

    // Smooth return to ground when stopping continuous jump — spring settle
    NumberAnimation {
        id: returnToGroundAnim
        target: bounceTranslate
        property: "y"
        to: 0
        duration: 180
        easing.type: Easing.OutBack
        easing.overshoot: 0.6
    }

    function jumpOnce() {
        if (!dockManager.bounceEnabled) return;
        if (!isLaunching) {
            singleJumpAnim.restart();
        }
    }

    function startContinuousJump() {
        if (!dockManager.bounceEnabled) return;
        singleJumpAnim.stop();
        isLaunching = true;
        launchTimeoutTimer.restart();
        continuousJumpAnim.restart();
    }

    function stopContinuousJump() {
        launchTimeoutTimer.stop();
        if (isLaunching || continuousJumpAnim.running) {
            isLaunching = false;
            continuousJumpAnim.stop();
            returnToGroundAnim.restart();
        }
    }

    Timer {
        id: launchTimeoutTimer
        interval: 15000 // 15 seconds safety timeout
        repeat: false
        onTriggered: stopContinuousJump()
    }

    // ── Morph-In Animation (entry: 0.0 → 1.0) — spring overshoot for lively pop-in ──
    NumberAnimation {
        id: morphInAnim
        target: root
        property: "morphProgress"
        from: 0.0; to: 1.0
        duration: 340
        easing.type: Easing.OutBack
        easing.overshoot: 1.15
    }

    // ── Morph-Out Animation (exit: current → 0.0) — gentle deceleration ──
    NumberAnimation {
        id: morphOutAnim
        target: root
        property: "morphProgress"
        to: 0.0
        duration: 280
        easing.type: Easing.InOutQuad
        onFinished: {
            if (appData && appData.isRemoving) {
                dockManager.finalizeRemoveApp(appData.id);
            }
        }
    }

    Component.onCompleted: {
        // If the dock is ready (not initial startup), this is a dynamically added app — morph in
        if (dockContainerRef && dockContainerRef.isReady) {
            morphProgress = 0.0;
            morphInAnim.restart();
        }
    }

    Connections {
        target: appData ? appData : null
        function onIsRemovingChanged() {
            if (appData && appData.isRemoving) {
                // Start morph-out animation
                morphInAnim.stop();
                morphOutAnim.restart();
            } else if (appData && !appData.isRemoving) {
                // Removal was cancelled (app regained windows) — morph back in
                morphOutAnim.stop();
                morphInAnim.restart();
            }
        }
        function onWindowCountChanged() {
            if (appData && appData.windowCount > 0) {
                stopContinuousJump();
            }
        }
        function onWindowsChanged() {
            if (appData && appData.windowCount > 0) {
                stopContinuousJump();
            }
        }
        function onIsRunningChanged() {
            if (appData && appData.isRunning) {
                stopContinuousJump();
            }
        }
    }

    Connections {
        target: dockManager
        function onAppLaunchStarted(id) {
            if (appData && appData.id === id) {
                startContinuousJump();
            }
        }
        function onAppSwitched(id) {
            if (appData && appData.id === id) {
                jumpOnce();
            }
        }
        function onAppLaunchFinished(id) {
            if (appData && appData.id === id) {
                stopContinuousJump();
            }
        }
    }

    // ── Hover Debounce for Preview ──
    // Prevents flickering when rapidly scanning across dock icons
    Timer {
        id: previewDebounce
        property bool showIt: false
        interval: 200
        repeat: false
        onTriggered: showIt = true
    }

    // ── Preview Popup Hover Synchronization ──
    property bool isPopupHovered: (windowPreviewLoader.item && windowPreviewLoader.item.isHovered) ? true : false

    onIsPopupHoveredChanged: {
        if (dockContainerRef) {
            dockContainerRef.isPreviewHovered = isPopupHovered;
        }
        updatePreviewState();
    }

    onIsHoveredChanged: {
        updatePreviewState();
    }

    Timer {
        id: closeDebounceTimer
        interval: 350 // 350ms grace window to move cursor from icon to preview cards
        repeat: false
        onTriggered: {
            if (!root.isHovered && !root.isPopupHovered) {
                previewDebounce.showIt = false;
                if (dockContainerRef) {
                    dockContainerRef.isPreviewHovered = false;
                }
            }
        }
    }

    function updatePreviewState() {
        if ((isHovered || isPopupHovered) && appData && appData.windowCount > 0 && !isDragging) {
            closeDebounceTimer.stop();
            if (!previewDebounce.showIt && !previewDebounce.running) {
                previewDebounce.restart();
            }
        } else {
            previewDebounce.stop();
            if (previewDebounce.showIt) {
                closeDebounceTimer.restart();
            }
        }
    }

    // ── Window Preview Popup (lazy loaded only when hovered) ──
    Loader {
        id: windowPreviewLoader
        anchors.bottom: parent.top
        active: previewDebounce.showIt
                && !contextMenu.visible
                && !dockManager.isMenuOpen
                && !root.isDragging
                && !root.isMarkedForRemoval
                && root.appData
                && root.appData.windowCount > 0
        z: 300

        sourceComponent: WindowPreviewPopup {
            appData: root.appData
            appIcon: root.appData ? root.appData.icon : ""
            showPreview: windowPreviewLoader.active
            dockManagerRef: dockManager
        }
    }

    // ── Simple Tooltip (for non-running apps, or while dragging) ──
    Tooltip {
        id: tooltip
        anchors.horizontalCenter: parent.horizontalCenter
        text: root.isMarkedForRemoval ? "Remove from Dock" : (appData ? appData.title : "")
        visibleTooltip: (root.isHovered || root.isDragging)
                        && !contextMenu.visible
                        && !dockManager.isMenuOpen
                        && (root.isDragging || root.isMarkedForRemoval || !appData || appData.windowCount === 0)
        z: 300

        transform: Translate {
            x: root.dragOffsetX + root.swapSlideX
            y: root.dragOffsetY
        }
    }

    // Icon Container
    Item {
        id: iconVisual
        width: root.currentWidth
        height: root.currentWidth
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        clip: false
        transformOrigin: Item.Bottom

        property real removalScale: root.isMarkedForRemoval ? 0.82 : (root.isDragging ? 1.05 : 1.0)
        property real removalOpacity: root.isMarkedForRemoval ? 0.5 : 1.0
        Behavior on removalScale { NumberAnimation { duration: 200; easing.type: Easing.OutBack; easing.overshoot: 1.1 } }
        Behavior on removalOpacity { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }

        opacity: Math.max(0.0, root.morphProgress * removalOpacity)
        scale: Math.max(0.01, root.morphProgress * removalScale)
        rotation: {
            if (Math.abs(dockManager.zoomTiltDegrees) < 0.01 || dockManager.maxMagnification <= 1.01) return 0;
            var denom = Math.max(1.0, dockManager.baseIconWidth * (dockManager.maxMagnification - 1.0));
            var t = Math.max(0.0, Math.min(1.0, (root.currentWidth - dockManager.baseIconWidth) / denom));
            return t * dockManager.zoomTiltDegrees;
        }

        transform: [
            Translate {
                id: bounceTranslate
                y: 0
            },
            Translate {
                id: dragTranslate
                x: root.dragOffsetX + root.swapSlideX
                y: root.dragOffsetY
            }
        ]

        Image {
            id: iconImage
            anchors.fill: parent
            source: appData ? appData.icon : ""
            sourceSize.width: 256
            sourceSize.height: 256
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
        }

        // Notification Badge
        Rectangle {
            id: badge
            visible: appData ? (appData.badgeCount > 0) : false
            width: Math.max(18, badgeText.implicitWidth + 8)
            height: 18
            radius: 9
            color: "#FF3B30"
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.topMargin: -2
            anchors.rightMargin: -2
            border.color: "#FFFFFF"
            border.width: 1

            Text {
                id: badgeText
                anchors.centerIn: parent
                text: appData ? appData.badgeCount.toString() : ""
                color: "#FFFFFF"
                font.pixelSize: 11
                font.weight: Font.Bold
            }
        }
    }

    // Running / Active Indicator Dot
    Rectangle {
        id: runningDot
        property bool isActiveApp: appData ? appData.isActive : false
        width: isActiveApp ? 5 : 4
        height: isActiveApp ? 5 : 4
        radius: width / 2
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.bottom
        anchors.topMargin: 2

        transform: Translate {
            x: root.swapSlideX
        }

        color: {
            if (isActiveApp) {
                // Vibrant Apple Blue for the active focused app window
                return dockManager.isDarkTheme ? "#0A84FF" : "#007AFF";
            }
            // Neutral translucent dot for inactive background running apps
            return dockManager.isDarkTheme ? Qt.rgba(1, 1, 1, 0.65) : Qt.rgba(0.2, 0.2, 0.2, 0.65);
        }

        opacity: (appData && appData.isRunning && !root.isDragging && !appData.isRemoving) ? root.morphProgress : 0.0

        Behavior on opacity { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
        Behavior on color { ColorAnimation { duration: 250; easing.type: Easing.InOutQuad } }
        Behavior on width { NumberAnimation { duration: 250; easing.type: Easing.OutBack; easing.overshoot: 1.3 } }
        Behavior on height { NumberAnimation { duration: 250; easing.type: Easing.OutBack; easing.overshoot: 1.3 } }
    }

    // Mouse Interaction & Drag-to-Rearrange / Remove
    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        enabled: !(appData && appData.isRemoving)
        cursorShape: root.isDragging ? Qt.ClosedHandCursor : Qt.PointingHandCursor

        property real pressWinX: 0
        property real pressWinY: 0
        property real grabOffsetX: 0
        property bool dragTriggered: false

        onPressed: (mouse) => {
            if (mouse.button === Qt.LeftButton) {
                var winPt = root.mapToItem(null, mouse.x, mouse.y);
                var slotCenterWin = root.mapToItem(null, root.width / 2, root.height / 2);
                pressWinX = winPt.x;
                pressWinY = winPt.y;
                grabOffsetX = winPt.x - slotCenterWin.x;
                dragTriggered = false;
                snapBackAnim.stop();
            }
        }

        onPositionChanged: (mouse) => {
            var winPt = root.mapToItem(null, mouse.x, mouse.y);

            // Forward mouse X to container for magnification
            if (dockContainerRef) {
                dockContainerRef.dockMouseX = winPt.x;
                dockContainerRef.isMouseInside = true;
            }

            if (pressedButtons & Qt.LeftButton) {
                var dx = winPt.x - pressWinX;
                var dy = winPt.y - pressWinY;

                if (!dragTriggered && (Math.abs(dx) > 5 || Math.abs(dy) > 5)) {
                    dragTriggered = true;
                    root.isDragging = true;
                    if (dockContainerRef) {
                        dockContainerRef.isAnyDragging = true;
                        dockContainerRef.wakePhysicsTicker();
                    }
                    swapSlideAnim.stop();
                    root.swapSlideX = 0.0;
                }

                if (dragTriggered) {
                    root.dragTargetCenterWinX = winPt.x - grabOffsetX;

                    // Tactile rail damping when sliding along dock, 1:1 vertical lift when pulling up to remove
                    if (dy < -30) {
                        root.dragOffsetY = dy + 18;
                    } else {
                        root.dragOffsetY = Math.max(-12, Math.min(6, dy * 0.35));
                    }

                    root.isMarkedForRemoval = (dy < -75);

                    if (!root.isMarkedForRemoval && dockContainerRef) {
                        dockContainerRef.checkDragSwap(root, root.dragTargetCenterWinX);
                    }

                    root.syncDragPosition();
                }
            }
        }

        onReleased: (mouse) => {
            if (mouse.button === Qt.LeftButton) {
                if (dragTriggered) {
                    var wasMarkedForRemoval = root.isMarkedForRemoval;
                    root.isDragging = false;
                    root.isMarkedForRemoval = false;
                    dragTriggered = false;
                    if (dockContainerRef) {
                        dockContainerRef.isAnyDragging = false;
                    }

                    if (wasMarkedForRemoval) {
                        if (appData) dockManager.removeAppById(appData.id);
                    } else {
                        snapBackAnim.restart();
                    }
                } else {
                    if (appData) {
                        dockManager.launchOrToggleApp(appData.id);
                    }
                }
            }
        }

        onCanceled: {
            root.isDragging = false;
            root.isMarkedForRemoval = false;
            dragTriggered = false;
            if (dockContainerRef) {
                dockContainerRef.isAnyDragging = false;
            }
            snapBackAnim.restart();
        }

        onClicked: (mouse) => {
            if (mouse.button === Qt.RightButton) {
                dockManager.dismissAllMenus();
                var win = root.Window.window;
                if (win && win.contentItem) {
                    var pt = mapToItem(win.contentItem, mouse.x, mouse.y);
                    contextMenu.popup(win.contentItem, pt.x, pt.y);
                } else {
                    contextMenu.popup(mouse.x, mouse.y);
                }
            }
        }
    }

    function closeAllMenus() {
        if (contextMenu.visible) {
            contextMenu.close();
        }
        if (optionsMenu.visible) {
            optionsMenu.close();
        }
        if (dockSettingsMenu.visible) {
            dockSettingsMenu.close();
        }
    }

    Connections {
        target: dockManager
        function onDismissPopupsRequested() {
            closeAllMenus();
        }
    }

    Connections {
        target: root.Window.window ? root.Window.window : null
        function onDockSlideOffsetChanged() {
            if (root.Window.window && root.Window.window.dockSlideOffset > 0) {
                closeAllMenus();
            }
        }
        function onDockVisibleChanged() {
            closeAllMenus();
        }
    }

    // ── Apple-grade Native Context Menu Components ──
    component MacMenuItem: MenuItem {
        id: itemControl
        implicitWidth: 220
        implicitHeight: visible ? 26 : 0

        contentItem: Item {
            anchors.fill: parent
            visible: itemControl.visible

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.right: (itemControl.subMenu !== null) ? arrowText.left : parent.right
                anchors.rightMargin: (itemControl.subMenu !== null) ? 4 : 10
                anchors.verticalCenter: parent.verticalCenter
                text: itemControl.text
                font.pixelSize: 13
                font.family: "system-ui, -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif"
                color: !itemControl.enabled 
                    ? (dockManager.isDarkTheme ? Qt.rgba(1, 1, 1, 0.35) : Qt.rgba(0, 0, 0, 0.32))
                    : (itemControl.highlighted ? "#FFFFFF" : (dockManager.isDarkTheme ? "#ECECED" : "#1D1D1F"))
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }

            Text {
                id: arrowText
                visible: itemControl.subMenu !== null
                anchors.right: parent.right
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                text: "›"
                font.pixelSize: 16
                font.bold: true
                color: itemControl.highlighted ? "#FFFFFF" : (dockManager.isDarkTheme ? Qt.rgba(1, 1, 1, 0.5) : Qt.rgba(0, 0, 0, 0.4))
            }
        }

        background: Rectangle {
            visible: itemControl.visible && itemControl.highlighted
            radius: 5
            color: dockManager.isDarkTheme ? "#0A84FF" : "#007AFF"
            anchors.fill: parent
            anchors.leftMargin: 4
            anchors.rightMargin: 4
        }
    }

    component MacMenuSeparator: MenuSeparator {
        id: sepControl
        implicitWidth: 220
        implicitHeight: visible ? 7 : 0
        topPadding: visible ? 3 : 0
        bottomPadding: visible ? 3 : 0
        leftPadding: 10
        rightPadding: 10

        contentItem: Rectangle {
            visible: sepControl.visible
            implicitHeight: visible ? 1 : 0
            height: visible ? 1 : 0
            color: dockManager.isDarkTheme ? Qt.rgba(1, 1, 1, 0.15) : Qt.rgba(0, 0, 0, 0.12)
        }

        background: Item {
            visible: false
        }
    }

    component MacMenu: Menu {
        id: menuControl
        popupType: Popup.Window
        delegate: MacMenuItem {}

        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside | Popup.CloseOnPressOutsideParent

        topPadding: 5
        bottomPadding: 5
        leftPadding: 5
        rightPadding: 5

        background: Rectangle {
            implicitWidth: 220
            radius: 8
            color: dockManager.isDarkTheme 
                ? Qt.rgba(0.14, 0.14, 0.16, 0.96) 
                : Qt.rgba(0.96, 0.96, 0.98, 0.96)
            border.color: dockManager.isDarkTheme 
                ? Qt.rgba(1, 1, 1, 0.18) 
                : Qt.rgba(0, 0, 0, 0.15)
            border.width: 1
        }

        contentItem: ListView {
            implicitHeight: contentHeight
            model: menuControl.contentModel
            currentIndex: menuControl.currentIndex
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AlwaysOff
                visible: false
            }
        }
    }

    // macOS Context Menu
    MacMenu {
        id: contextMenu

        onOpened: dockManager.setIsMenuOpen(true)
        onClosed: dockManager.setIsMenuOpen(false)

        // 0. App Header (Small Icon + App Name)
        MenuItem {
            id: menuHeader
            enabled: false
            implicitWidth: 220
            implicitHeight: 30

            contentItem: Row {
                spacing: 8
                leftPadding: 10
                rightPadding: 10

                Image {
                    width: 18
                    height: 18
                    anchors.verticalCenter: parent.verticalCenter
                    source: appData ? appData.icon : ""
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: true
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: menuHeader.implicitWidth - 46
                    text: appData ? appData.title : ""
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    color: dockManager.isDarkTheme ? "#FFFFFF" : "#1D1D1F"
                }
            }

            background: Item {}
        }

        MacMenuSeparator {}

        // 1. Open Windows List
        Repeater {
            model: (appData && appData.windows) ? appData.windows : []
            MacMenuItem {
                required property var modelData
                text: (modelData.active ? "✓ " : "   ") + (modelData.title ? (modelData.title.length > 35 ? modelData.title.substring(0, 32) + "..." : modelData.title) : "Window")
                onTriggered: {
                    dockManager.dismissAllMenus();
                    dockManager.activateWindow(modelData.id);
                }
            }
        }

        MacMenuSeparator {
            visible: appData ? (appData.windowCount > 0) : false
        }

        // 2. Open / Show
        MacMenuItem {
            visible: appData ? (!appData.isRunning || appData.windowCount === 0) : true
            text: (appData && appData.isRunning) ? ("Show " + appData.title) : ("Open " + (appData ? appData.title : ""))
            onTriggered: {
                dockManager.dismissAllMenus();
                if (appData) {
                    dockManager.launchOrToggleApp(appData.id);
                }
            }
        }

        // 3. New Window
        MacMenuItem {
            text: "New Window"
            onTriggered: {
                dockManager.dismissAllMenus();
                if (appData) {
                    startContinuousJump();
                    dockManager.launchNewInstance(appData.id);
                }
            }
        }

        // 4. Close Window (Single window open)
        MacMenuItem {
            visible: appData ? (appData.windowCount === 1) : false
            text: "Close Window"
            onTriggered: {
                dockManager.dismissAllMenus();
                if (appData) dockManager.closeApp(appData.id);
            }
        }

        // 5. Close All Windows (Multiple windows open)
        MacMenuItem {
            visible: appData ? (appData.windowCount > 1) : false
            text: "Close All Windows"
            onTriggered: {
                dockManager.dismissAllMenus();
                if (appData) dockManager.closeApp(appData.id);
            }
        }

        // 6. Show All Windows (App Exposé)
        MacMenuItem {
            visible: appData ? (appData.windowCount > 0) : false
            text: "Show All Windows"
            onTriggered: {
                dockManager.dismissAllMenus();
                if (appData) dockManager.showAllWindows(appData.id);
            }
        }

        MacMenuSeparator {
            visible: appData ? appData.isRunning : false
        }

        // 7. Options Submenu
        MacMenu {
            id: optionsMenu
            title: "Options"

            MacMenuItem {
                text: (appData && appData.isPinned ? "✓ " : "   ") + "Keep in Dock"
                onTriggered: {
                    if (appData) {
                        if (appData.isPinned) {
                            dockManager.unpinApp(appData.id);
                        } else {
                            dockManager.pinApp(appData.id);
                        }
                    }
                }
            }

            MacMenuItem {
                visible: appData ? appData.isPinned : false
                text: "Remove from Dock"
                onTriggered: {
                    if (appData) dockManager.unpinApp(appData.id);
                }
            }

            MacMenuItem {
                text: (dockManager.isAutostartEnabled ? "✓ " : "   ") + "Open at Login"
                onTriggered: dockManager.toggleAutostart()
            }

            MacMenuSeparator {}

            MacMenuItem {
                text: "Move Left"
                enabled: root.itemIndex > 0
                onTriggered: dockManager.moveApp(root.itemIndex, root.itemIndex - 1)
            }

            MacMenuItem {
                text: "Move Right"
                enabled: root.itemIndex < (dockManager.appCount - 1)
                onTriggered: dockManager.moveApp(root.itemIndex, root.itemIndex + 1)
            }

            MacMenuItem {
                text: (appData && appData.dockBreaksBefore) ? "Remove Divider Before" : "Add Divider Before"
                onTriggered: { if (appData) dockManager.toggleDividerBefore(appData.id); }
            }
        }

        MacMenuSeparator {
            visible: appData ? appData.isRunning : false
        }

        // 8. Hide
        MacMenuItem {
            visible: appData ? appData.isRunning : false
            text: "Hide"
            onTriggered: {
                dockManager.dismissAllMenus();
                if (appData) dockManager.minimizeApp(appData.id);
            }
        }

        // 9. Quit App
        MacMenuItem {
            visible: appData ? appData.isRunning : false
            text: "Quit " + (appData ? appData.title : "")
            onTriggered: {
                dockManager.dismissAllMenus();
                if (appData) dockManager.closeApp(appData.id);
            }
        }

        MacMenuSeparator {}

        // 10. Dock Settings Submenu
        MacMenu {
            id: dockSettingsMenu
            title: "Dock Settings"

            MacMenuItem {
                text: "Dock Preferences & Physics..."
                onTriggered: {
                    dockManager.dismissAllMenus();
                    dockManager.openSettings();
                }
            }

            MacMenuSeparator {}

            MacMenuItem {
                text: dockManager.isDarkTheme ? "Switch to Light Theme" : "Switch to Dark Theme"
                onTriggered: dockManager.isDarkTheme = !dockManager.isDarkTheme
            }

            MacMenuItem {
                text: "Reset All Apps to Default"
                onTriggered: dockManager.resetToDefaultApps()
            }

            MacMenuSeparator {}

            MacMenuItem {
                text: "Quit macOS Dock"
                onTriggered: dockManager.quitDock()
            }
        }
    }
}
