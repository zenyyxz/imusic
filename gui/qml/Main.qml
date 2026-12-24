import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    width: 1180
    height: 760
    minimumWidth: 940
    minimumHeight: 640
    title: "Music Transfer"
    color: "#1C1C1E"

    // Apple macOS / Apple Music Dark HIG Tokens
    readonly property color bgWindow: "#1C1C1E"
    readonly property color bgSidebar: "#252527"
    readonly property color bgGrouped: "#2C2C2E"
    readonly property color bgGroupedHover: "#343437"
    readonly property color bgField: "#1F1F21"
    readonly property color bgSheet: "#262629"
    readonly property color separator: "#38383A"
    readonly property color separatorSoft: "#2F2F32"

    readonly property color labelPrimary: "#F5F5F7"
    readonly property color labelSecondary: "#AEAEB2"
    readonly property color labelTertiary: "#8E8E93"

    readonly property color applePink: "#FA243C"
    readonly property color applePinkHover: "#FF3B53"
    readonly property color applePinkPressed: "#D91C32"
    readonly property color applePinkSoft: "#3A1820"
    readonly property color appleGreen: "#30D158"
    readonly property color appleRed: "#FF453A"

    property int currentTab: 0
    property bool showLog: true
    property string pendingDeleteName: ""

    // Reusable Apple-style Button
    component MacButton: Button {
        property bool primary: false
        property bool destructive: false
        implicitHeight: 30
        leftPadding: 14
        rightPadding: 14
        font.pixelSize: 12
        font.weight: primary ? Font.DemiBold : Font.Medium
        opacity: enabled ? 1.0 : 0.42
        Behavior on opacity { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }

        background: Rectangle {
            radius: 7
            color: {
                if (primary) return parent.down ? applePinkPressed : (parent.hovered ? applePinkHover : applePink)
                if (destructive) return parent.hovered ? "#442022" : "#32191B"
                return parent.down ? "#2C2C2E" : (parent.hovered ? "#3E3E41" : "#323235")
            }
            border.width: primary ? 0 : 1
            border.color: destructive ? "#6B2A2C" : "#444447"
            Behavior on color { ColorAnimation { duration: 100 } }
        }
        contentItem: Text {
            text: parent.text
            font: parent.font
            color: primary ? "#FFFFFF" : (destructive ? "#FF8A85" : labelPrimary)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component MacTextField: TextField {
        implicitHeight: 30
        leftPadding: 10
        rightPadding: 10
        color: labelPrimary
        placeholderTextColor: labelTertiary
        selectionColor: applePink
        selectedTextColor: "#FFFFFF"
        font.pixelSize: 12
        background: Rectangle {
            radius: 7
            color: bgField
            border.width: parent.activeFocus ? 1.5 : 1
            border.color: parent.activeFocus ? applePink : separator
            Behavior on border.color { ColorAnimation { duration: 100 } }
        }
    }

    component MacSwitchRow: RowLayout {
        property string label: ""
        property bool checked: false
        property bool showDivider: true
        signal toggled(bool value)
        Layout.fillWidth: true
        spacing: 10

        Label {
            text: label
            color: labelPrimary
            font.pixelSize: 12
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
        Switch {
            id: sw
            checked: parent.checked
            onToggled: parent.toggled(sw.checked)
            implicitWidth: 36
            implicitHeight: 20
            indicator: Rectangle {
                implicitWidth: 36
                implicitHeight: 20
                radius: 10
                color: sw.checked ? applePink : "#48484A"
                Behavior on color { ColorAnimation { duration: 130 } }
                Rectangle {
                    width: 16
                    height: 16
                    radius: 8
                    y: 2
                    x: sw.checked ? parent.width - width - 2 : 2
                    color: "#FFFFFF"
                    Behavior on x { NumberAnimation { duration: 130; easing.type: Easing.OutCubic } }
                }
            }
        }
    }

    component SidebarNavItem: Rectangle {
        property string label: ""
        property string icon: ""
        property bool active: false
        signal clicked()
        Layout.fillWidth: true
        height: 32
        radius: 7
        color: active ? applePinkSoft : (navHover.hovered ? "#2F2F32" : "transparent")
        Behavior on color { ColorAnimation { duration: 100 } }

        HoverHandler { id: navHover }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            spacing: 9
            Text {
                text: icon
                color: active ? applePink : labelSecondary
                font.pixelSize: 13
                font.weight: Font.Medium
            }
            Label {
                text: label
                color: active ? "#FFFFFF" : labelPrimary
                font.pixelSize: 13
                font.weight: active ? Font.DemiBold : Font.Normal
                Layout.fillWidth: true
            }
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
        }
    }

    // Native File / Folder Pickers
    FileDialog {
        id: fileDialog
        title: "Choose Audio Files"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["Audio files (*.mp3 *.m4a *.flac *.wav *.aac *.ogg *.opus *.aiff *.alac *.m4b)", "All files (*)"]
        onAccepted: backend.addUrls(selectedFiles)
    }

    FolderDialog {
        id: folderDialog
        title: "Choose Music Folder"
        onAccepted: backend.addUrls([selectedFolder])
    }

    // macOS Sheet-style Delete Confirmation
    Dialog {
        id: deleteConfirm
        anchors.centerIn: parent
        modal: true
        width: 340
        padding: 20
        enter: Transition {
            ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
                NumberAnimation { property: "scale"; from: 0.94; to: 1.0; duration: 200; easing.type: Easing.OutCubic }
            }
        }
        exit: Transition {
            ParallelAnimation {
                NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 140; easing.type: Easing.InCubic }
                NumberAnimation { property: "scale"; from: 1.0; to: 0.96; duration: 140; easing.type: Easing.InCubic }
            }
        }
        background: Rectangle {
            color: bgSheet
            radius: 14
            border.color: separator
            border.width: 1
        }
        contentItem: ColumnLayout {
            spacing: 12
            Label {
                text: "Delete \"" + root.pendingDeleteName + "\"?"
                color: labelPrimary
                font.pixelSize: 14
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Label {
                text: "This item will be permanently removed from your iPhone."
                color: labelSecondary
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 6
                spacing: 8
                MacButton {
                    text: "Cancel"
                    Layout.fillWidth: true
                    onClicked: deleteConfirm.close()
                }
                MacButton {
                    text: "Delete"
                    destructive: true
                    Layout.fillWidth: true
                    onClicked: {
                        deleteConfirm.close()
                        backend.deleteRemote(root.pendingDeleteName)
                    }
                }
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ================ LEFT MACOS SIDEBAR ================
        Rectangle {
            Layout.preferredWidth: 272
            Layout.fillHeight: true
            color: bgSidebar

            Rectangle {
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: 1
                color: separator
            }

            ScrollView {
                anchors.fill: parent
                contentWidth: availableWidth
                clip: true

                ColumnLayout {
                    width: parent.width
                    spacing: 16

                    // Brand Header
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 16
                        Layout.rightMargin: 16
                        Layout.topMargin: 18
                        spacing: 10

                        Image {
                            source: "qrc:/assets/icon.svg"
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 32
                            sourceSize: Qt.size(64, 64)
                            smooth: true
                            mipmap: true
                        }

                        ColumnLayout {
                            spacing: 0
                            Label {
                                text: "Music Transfer"
                                color: labelPrimary
                                font.pixelSize: 14
                                font.weight: Font.Bold
                            }
                            Label {
                                text: "Embedded USB Engine"
                                color: labelTertiary
                                font.pixelSize: 10
                            }
                        }
                    }

                    // Primary Navigation
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 10
                        Layout.rightMargin: 10
                        spacing: 3

                        SidebarNavItem {
                            icon: "↑"
                            label: "Transfer"
                            active: root.currentTab === 0
                            onClicked: root.currentTab = 0
                        }
                        SidebarNavItem {
                            icon: "▣"
                            label: "On My iPhone"
                            active: root.currentTab === 1
                            onClicked: {
                                root.currentTab = 1
                                if (backend.remoteFiles.length === 0 && backend.deviceConnected && !backend.busy) {
                                    backend.browseDir(backend.browsePath)
                                }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.leftMargin: 16
                        Layout.rightMargin: 16
                        height: 1
                        color: separatorSoft
                    }

                    // Connected Device Card
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 14
                        Layout.rightMargin: 14
                        spacing: 7

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                text: "DEVICE"
                                color: labelTertiary
                                font.pixelSize: 10
                                font.weight: Font.Bold
                                font.letterSpacing: 0.6
                                Layout.fillWidth: true
                            }
                            Text {
                                text: "Refresh"
                                color: backend.busy ? labelTertiary : applePink
                                font.pixelSize: 11
                                font.weight: Font.Medium
                                MouseArea {
                                    anchors.fill: parent
                                    enabled: !backend.busy
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: backend.refreshDevices()
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            color: bgGrouped
                            radius: 9
                            border.color: separator
                            border.width: 1
                            implicitHeight: devCol.implicitHeight + 16

                            ColumnLayout {
                                id: devCol
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 7

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 7
                                    Rectangle {
                                        width: 8
                                        height: 8
                                        radius: 4
                                        color: backend.deviceConnected ? appleGreen : "#636366"
                                        Behavior on color { ColorAnimation { duration: 220 } }

                                        SequentialAnimation on opacity {
                                            running: backend.busy
                                            loops: Animation.Infinite
                                            NumberAnimation { from: 1.0; to: 0.35; duration: 550; easing.type: Easing.InOutSine }
                                            NumberAnimation { from: 0.35; to: 1.0; duration: 550; easing.type: Easing.InOutSine }
                                            onRunningChanged: { if (!running) opacity = 1.0 }
                                        }
                                    }
                                    Label {
                                        text: backend.deviceConnected ? "iPhone Connected" : "No iPhone Found"
                                        color: labelPrimary
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        Layout.fillWidth: true
                                    }
                                }

                                ComboBox {
                                    id: deviceCombo
                                    Layout.fillWidth: true
                                    implicitHeight: 28
                                    model: backend.devices
                                    textRole: "label"
                                    valueRole: "udid"
                                    enabled: !backend.busy && backend.devices.length > 0
                                    onActivated: {
                                        if (currentValue) backend.selectedUdid = currentValue
                                    }
                                    background: Rectangle {
                                        radius: 6
                                        color: bgField
                                        border.color: separator
                                        border.width: 1
                                    }
                                    contentItem: Text {
                                        leftPadding: 8
                                        rightPadding: 20
                                        text: deviceCombo.count > 0 ? deviceCombo.displayText : "Plug in & unlock iPhone"
                                        color: deviceCombo.count > 0 ? labelPrimary : labelTertiary
                                        font.pixelSize: 11
                                        verticalAlignment: Text.AlignVCenter
                                        elide: Text.ElideRight
                                    }
                                    delegate: ItemDelegate {
                                        width: deviceCombo.width
                                        contentItem: Text {
                                            text: modelData.label
                                            color: labelPrimary
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                        }
                                        background: Rectangle {
                                            color: highlighted ? applePinkSoft : bgSheet
                                        }
                                    }
                                    popup.background: Rectangle {
                                        color: bgSheet
                                        border.color: separator
                                        radius: 8
                                    }
                                }
                            }
                        }
                    }

                    // Destination Configuration
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 14
                        Layout.rightMargin: 14
                        spacing: 8

                        Label {
                            text: "DESTINATION"
                            color: labelTertiary
                            font.pixelSize: 10
                            font.weight: Font.Bold
                            font.letterSpacing: 0.6
                        }

                        // macOS Segmented Control with sliding thumb
                        Rectangle {
                            id: segmentedBg
                            Layout.fillWidth: true
                            height: 28
                            radius: 7
                            color: "#1B1B1D"
                            border.color: separator
                            border.width: 1

                            Rectangle {
                                id: segThumb
                                y: 2
                                height: parent.height - 4
                                width: (parent.width - 6) / 2
                                x: backend.mode === "app" ? 2 : (parent.width / 2 + 1)
                                radius: 5
                                color: "#48484A"
                                Behavior on x { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 2
                                spacing: 2

                                Item {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    Text {
                                        anchors.centerIn: parent
                                        text: "App Share"
                                        color: backend.mode === "app" ? "#FFFFFF" : labelSecondary
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                        Behavior on color { ColorAnimation { duration: 150 } }
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        enabled: !backend.busy
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: backend.mode = "app"
                                    }
                                }
                                Item {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    Text {
                                        anchors.centerIn: parent
                                        text: "iTunes Folder"
                                        color: backend.mode === "itunes" ? "#FFFFFF" : labelSecondary
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                        Behavior on color { ColorAnimation { duration: 150 } }
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        enabled: !backend.busy
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: backend.mode = "itunes"
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            visible: opacity > 0.01
                            opacity: backend.mode === "app" ? 1.0 : 0.0
                            Layout.fillWidth: true
                            spacing: 6
                            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: "Music App"
                                    color: labelSecondary
                                    font.pixelSize: 11
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: "Scan Apps"
                                    color: backend.busy ? labelTertiary : applePink
                                    font.pixelSize: 11
                                    font.weight: Font.Medium
                                    MouseArea {
                                        anchors.fill: parent
                                        enabled: !backend.busy
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: backend.refreshApps()
                                    }
                                }
                            }

                            ComboBox {
                                id: appCombo
                                Layout.fillWidth: true
                                implicitHeight: 28
                                model: backend.apps
                                textRole: "display"
                                valueRole: "bundleId"
                                enabled: !backend.busy
                                onActivated: {
                                    if (currentValue) backend.selectedApp = currentValue
                                }
                                background: Rectangle {
                                    radius: 6
                                    color: bgField
                                    border.color: separator
                                    border.width: 1
                                }
                                contentItem: Text {
                                    leftPadding: 8
                                    rightPadding: 20
                                    text: appCombo.count > 0 ? appCombo.displayText : "Auto-detect player"
                                    color: appCombo.count > 0 ? labelPrimary : labelTertiary
                                    font.pixelSize: 11
                                    verticalAlignment: Text.AlignVCenter
                                    elide: Text.ElideRight
                                }
                                delegate: ItemDelegate {
                                    width: appCombo.width
                                    contentItem: Text {
                                        text: modelData.display
                                        color: modelData.knownMusic ? "#FF8093" : labelPrimary
                                        font.pixelSize: 11
                                        elide: Text.ElideRight
                                    }
                                    background: Rectangle {
                                        color: highlighted ? applePinkSoft : bgSheet
                                    }
                                }
                                popup.background: Rectangle {
                                    color: bgSheet
                                    border.color: separator
                                    radius: 8
                                }
                            }

                            MacTextField {
                                Layout.fillWidth: true
                                placeholderText: "Bundle ID (optional)"
                                text: backend.selectedApp
                                enabled: !backend.busy
                                onTextEdited: backend.selectedApp = text
                            }

                            MacTextField {
                                Layout.fillWidth: true
                                placeholderText: "/Documents/Music"
                                text: backend.remoteDest
                                enabled: !backend.busy
                                onTextEdited: backend.remoteDest = text
                            }
                        }

                        Label {
                            visible: opacity > 0.01
                            opacity: backend.mode === "itunes" ? 1.0 : 0.0
                            text: "Copies raw files into /iTunes_Control/Music/Fxx/. Note: Apple Music on iOS 5+ does not auto-index raw files."
                            color: labelTertiary
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                        }
                    }

                    // Inset Grouped Options
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 14
                        Layout.rightMargin: 14
                        spacing: 7

                        Label {
                            text: "OPTIONS"
                            color: labelTertiary
                            font.pixelSize: 10
                            font.weight: Font.Bold
                            font.letterSpacing: 0.6
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            color: bgGrouped
                            radius: 9
                            border.color: separator
                            border.width: 1
                            implicitHeight: optCol.implicitHeight + 16

                            ColumnLayout {
                                id: optCol
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 8

                                MacSwitchRow {
                                    label: "Organize by Artist"
                                    checked: backend.organize
                                    onToggled: (v) => backend.organize = v
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: separator }
                                MacSwitchRow {
                                    label: "Include Subfolders"
                                    checked: backend.recursive
                                    onToggled: (v) => backend.recursive = v
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: separator }
                                MacSwitchRow {
                                    label: "Overwrite Existing"
                                    checked: backend.overwrite
                                    onToggled: (v) => backend.overwrite = v
                                }
                                Rectangle { Layout.fillWidth: true; height: 1; color: separator }
                                MacSwitchRow {
                                    label: "Verbose Preview"
                                    checked: backend.verbose
                                    onToggled: (v) => backend.verbose = v
                                }
                            }
                        }
                    }

                    Item { Layout.preferredHeight: 10 }
                }
            }
        }

        // ================ MAIN CONTENT AREA ================
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Top Window Content Header
            Rectangle {
                Layout.fillWidth: true
                height: 66
                color: bgWindow

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 1
                    color: separatorSoft
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 24
                    spacing: 10

                    ColumnLayout {
                        spacing: 1
                        Layout.fillWidth: true
                        Label {
                            text: root.currentTab === 0 ? "Transfer Music" : "On My iPhone"
                            color: labelPrimary
                            font.pixelSize: 21
                            font.weight: Font.Bold
                        }
                        Label {
                            text: root.currentTab === 0
                                  ? (backend.queueCount > 0
                                     ? backend.queueCount + " item(s) queued  •  " + backend.totalSizeText
                                     : "Add songs or folders to copy directly over USB")
                                  : backend.browsePath
                            color: labelTertiary
                            font.pixelSize: 12
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }
                    }

                    MacButton {
                        visible: root.currentTab === 0
                        text: "Add Files"
                        enabled: !backend.busy
                        onClicked: fileDialog.open()
                    }
                    MacButton {
                        visible: root.currentTab === 0
                        text: "Add Folder"
                        enabled: !backend.busy
                        onClicked: folderDialog.open()
                    }
                    MacButton {
                        visible: root.currentTab === 0 && backend.queueCount > 0
                        text: "Clear"
                        enabled: !backend.busy
                        onClicked: backend.clearQueue()
                    }
                    MacButton {
                        visible: root.currentTab === 1
                        text: "↑ Up"
                        enabled: !backend.busy
                        onClicked: backend.browseUp()
                    }
                    MacButton {
                        visible: root.currentTab === 1
                        text: "Refresh"
                        enabled: !backend.busy
                        onClicked: backend.browseDir(backend.browsePath)
                    }
                }
            }

            // Crossfade Pages
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                // -------- PAGE 0: TRANSFER --------
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0
                    visible: opacity > 0.01
                    opacity: root.currentTab === 0 ? 1.0 : 0.0
                    transform: Translate {
                        y: root.currentTab === 0 ? 0 : 10
                        Behavior on y { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                    }
                    Behavior on opacity { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }

                    // Dropzone / Queue Area
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.margins: 20
                        Layout.bottomMargin: 12
                        color: dropArea.containsDrag ? "#2F1D23" : bgGrouped
                        radius: 12
                        border.width: dropArea.containsDrag ? 2 : 1
                        border.color: dropArea.containsDrag ? applePink : separator
                        clip: true
                        Behavior on color { ColorAnimation { duration: 160 } }
                        Behavior on border.color { ColorAnimation { duration: 160 } }

                        DropArea {
                            id: dropArea
                            anchors.fill: parent
                            onDropped: (drop) => {
                                if (drop.hasUrls) backend.addUrls(drop.urls)
                            }
                        }

                        // Empty State
                        Item {
                            visible: opacity > 0.01
                            opacity: backend.queueCount === 0 ? 1.0 : 0.0
                            scale: backend.queueCount === 0 ? 1.0 : 0.96
                            anchors.fill: parent
                            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                            Behavior on scale { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }

                            ColumnLayout {
                                anchors.centerIn: parent
                                spacing: 10

                                Rectangle {
                                    Layout.alignment: Qt.AlignHCenter
                                    width: 58
                                    height: 58
                                    radius: 15
                                    color: applePinkSoft
                                    scale: dropArea.containsDrag ? 1.08 : 1.0
                                    Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
                                    Text {
                                        anchors.centerIn: parent
                                        text: "♫"
                                        color: applePink
                                        font.pixelSize: 26
                                        font.weight: Font.Bold
                                    }
                                }

                                Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: "Drag & Drop Music Here"
                                    color: labelPrimary
                                    font.pixelSize: 16
                                    font.weight: Font.DemiBold
                                }
                                Label {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: "MP3, M4A, FLAC, WAV, AAC, OGG, OPUS, AIFF"
                                    color: labelTertiary
                                    font.pixelSize: 12
                                }
                            }
                        }

                        // Queue List
                        ListView {
                            visible: opacity > 0.01
                            opacity: backend.queueCount > 0 ? 1.0 : 0.0
                            anchors.fill: parent
                            clip: true
                            model: backend.queue
                            ScrollBar.vertical: ScrollBar {}
                            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

                            add: Transition {
                                ParallelAnimation {
                                    NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 180; easing.type: Easing.OutCubic }
                                    NumberAnimation { property: "x"; from: -12; to: 0; duration: 200; easing.type: Easing.OutCubic }
                                }
                            }
                            remove: Transition {
                                NumberAnimation { property: "opacity"; to: 0.0; duration: 150; easing.type: Easing.InCubic }
                            }
                            displaced: Transition {
                                NumberAnimation { properties: "y"; duration: 180; easing.type: Easing.OutCubic }
                            }

                            delegate: Rectangle {
                                width: ListView.view.width
                                height: 48
                                color: rowHover.hovered ? bgGroupedHover : (index % 2 === 0 ? bgGrouped : "#28282B")
                                Behavior on color { ColorAnimation { duration: 100 } }

                                HoverHandler { id: rowHover }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    anchors.leftMargin: 52
                                    height: 1
                                    color: separatorSoft
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 14
                                    anchors.rightMargin: 12
                                    spacing: 12

                                    Rectangle {
                                        width: 28
                                        height: 28
                                        radius: 6
                                        color: modelData.isDir ? "#3A2F19" : applePinkSoft
                                        Text {
                                            anchors.centerIn: parent
                                            text: modelData.isDir ? "▣" : "♪"
                                            color: modelData.isDir ? "#FFD60A" : applePink
                                            font.pixelSize: 13
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 1
                                        Label {
                                            text: modelData.name
                                            color: labelPrimary
                                            font.pixelSize: 13
                                            font.weight: Font.Medium
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            text: modelData.path
                                            color: labelTertiary
                                            font.pixelSize: 10
                                            elide: Text.ElideMiddle
                                            Layout.fillWidth: true
                                        }
                                    }

                                    Label {
                                        text: modelData.sizeText
                                        color: labelSecondary
                                        font.pixelSize: 12
                                        Layout.preferredWidth: 74
                                        horizontalAlignment: Text.AlignRight
                                    }

                                    Rectangle {
                                        width: 24
                                        height: 24
                                        radius: 12
                                        color: delHover.hovered ? "#48484A" : "transparent"
                                        HoverHandler { id: delHover }
                                        Text {
                                            anchors.centerIn: parent
                                            text: "×"
                                            color: delHover.hovered ? "#FFFFFF" : labelTertiary
                                            font.pixelSize: 15
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            enabled: !backend.busy
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: backend.removeQueueIndex(index)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Collapsible Activity Log (smooth height + fade)
                    Rectangle {
                        visible: Layout.preferredHeight > 1
                        Layout.fillWidth: true
                        Layout.preferredHeight: root.showLog ? 145 : 0
                        Layout.leftMargin: 20
                        Layout.rightMargin: 20
                        Layout.bottomMargin: root.showLog ? 12 : 0
                        opacity: root.showLog ? 1.0 : 0.0
                        color: "#161618"
                        radius: 10
                        border.color: separator
                        border.width: 1
                        clip: true
                        Behavior on Layout.preferredHeight { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                        Behavior on Layout.bottomMargin { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                        Behavior on opacity { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 0

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.leftMargin: 12
                                Layout.rightMargin: 12
                                Layout.topMargin: 7
                                Layout.bottomMargin: 4
                                Label {
                                    text: "ACTIVITY LOG"
                                    color: labelTertiary
                                    font.pixelSize: 10
                                    font.weight: Font.Bold
                                    font.letterSpacing: 0.6
                                    Layout.fillWidth: true
                                }
                                Text {
                                    text: "Clear"
                                    color: labelSecondary
                                    font.pixelSize: 11
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: backend.clearLog()
                                    }
                                }
                            }

                            ScrollView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                TextArea {
                                    readOnly: true
                                    selectByMouse: true
                                    text: backend.logText
                                    color: "#D1D1D6"
                                    font.family: "monospace"
                                    font.pixelSize: 11
                                    wrapMode: TextArea.WrapAnywhere
                                    background: Item {}
                                    leftPadding: 12
                                    rightPadding: 12
                                    bottomPadding: 8
                                    onTextChanged: cursorPosition = text.length
                                }
                            }
                        }
                    }
                }

                // -------- PAGE 1: ON MY IPHONE --------
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 12
                    visible: opacity > 0.01
                    opacity: root.currentTab === 1 ? 1.0 : 0.0
                    transform: Translate {
                        y: root.currentTab === 1 ? 0 : 10
                        Behavior on y { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                    }
                    Behavior on opacity { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 20
                        Layout.rightMargin: 20
                        Layout.topMargin: 16
                        spacing: 8

                        MacTextField {
                            id: pathField
                            Layout.fillWidth: true
                            text: backend.browsePath
                            placeholderText: "/Documents/Music"
                            onAccepted: backend.browseDir(text)
                        }
                        MacButton {
                            text: "Go"
                            primary: true
                            enabled: !backend.busy
                            onClicked: backend.browseDir(pathField.text)
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.leftMargin: 20
                        Layout.rightMargin: 20
                        Layout.bottomMargin: 16
                        color: bgGrouped
                        radius: 12
                        border.color: separator
                        border.width: 1
                        clip: true

                        Item {
                            visible: opacity > 0.01
                            opacity: backend.remoteFiles.length === 0 ? 1.0 : 0.0
                            anchors.fill: parent
                            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                            Label {
                                anchors.centerIn: parent
                                text: backend.busy ? "Loading…" : "Click Go to browse files on your iPhone."
                                color: labelTertiary
                                font.pixelSize: 13
                            }
                        }

                        ListView {
                            visible: opacity > 0.01
                            opacity: backend.remoteFiles.length > 0 ? 1.0 : 0.0
                            anchors.fill: parent
                            clip: true
                            model: backend.remoteFiles
                            ScrollBar.vertical: ScrollBar {}
                            Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

                            add: Transition {
                                NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 160; easing.type: Easing.OutCubic }
                            }
                            displaced: Transition {
                                NumberAnimation { properties: "y"; duration: 160; easing.type: Easing.OutCubic }
                            }

                            delegate: Rectangle {
                                width: ListView.view.width
                                height: 44
                                color: rHover.hovered ? bgGroupedHover : (index % 2 === 0 ? bgGrouped : "#28282B")
                                Behavior on color { ColorAnimation { duration: 100 } }
                                HoverHandler { id: rHover }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    anchors.leftMargin: 44
                                    height: 1
                                    color: separatorSoft
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onDoubleClicked: {
                                        if (modelData.isDir && !backend.busy) {
                                            var base = backend.browsePath
                                            if (!base.endsWith("/")) base += "/"
                                            backend.browseDir(base + modelData.name)
                                        }
                                    }
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 14
                                    anchors.rightMargin: 12
                                    spacing: 12

                                    Text {
                                        text: modelData.isDir ? "▣" : "♪"
                                        color: modelData.isDir ? "#FFD60A" : applePink
                                        font.pixelSize: 13
                                    }
                                    Label {
                                        text: modelData.name
                                        color: labelPrimary
                                        font.pixelSize: 13
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        text: modelData.sizeText
                                        color: labelSecondary
                                        font.pixelSize: 12
                                        Layout.preferredWidth: 80
                                        horizontalAlignment: Text.AlignRight
                                    }
                                    MacButton {
                                        text: "Delete"
                                        destructive: true
                                        implicitHeight: 26
                                        leftPadding: 10
                                        rightPadding: 10
                                        enabled: !backend.busy
                                        onClicked: {
                                            root.pendingDeleteName = modelData.name
                                            deleteConfirm.open()
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================ APPLE MUSIC-STYLE BOTTOM SYNC DOCK ================
            Rectangle {
                Layout.fillWidth: true
                height: 66
                color: "#222224"

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: separator
                }

                // Top hairline progress bar (Apple Music style)
                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    height: 3
                    width: parent.width * (backend.overallPercent / 100.0)
                    opacity: (backend.busy || backend.overallPercent > 0) ? 1.0 : 0.0
                    color: applePink
                    Behavior on width { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                    Behavior on opacity { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 22
                    anchors.rightMargin: 22
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1
                        Label {
                            text: backend.progressDetail.length > 0 ? backend.progressDetail : backend.statusText
                            color: labelPrimary
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label {
                            text: backend.totalItems > 0
                                  ? ("Track " + backend.currentItem + " of " + backend.totalItems + "  •  " + backend.overallPercent + "% complete")
                                  : "Completed tracks are automatically skipped when resuming in App Share mode"
                            color: labelTertiary
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }

                    MacButton {
                        visible: root.currentTab === 0
                        text: root.showLog ? "Hide Log" : "Show Log"
                        onClicked: root.showLog = !root.showLog
                    }

                    MacButton {
                        visible: root.currentTab === 0
                        text: "Preview"
                        enabled: !backend.busy && backend.queueCount > 0
                        onClicked: backend.startPush(true)
                    }

                    MacButton {
                        text: "Cancel"
                        destructive: true
                        visible: backend.busy
                        onClicked: backend.cancelTask()
                    }

                    MacButton {
                        visible: root.currentTab === 0
                        text: "Sync to iPhone"
                        primary: true
                        enabled: !backend.busy && backend.queueCount > 0
                        onClicked: backend.startPush(false)
                    }
                }
            }
        }
    }
}
