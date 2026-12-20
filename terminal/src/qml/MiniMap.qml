pragma ComponentBehavior: Bound

import QtQuick 2.15

Item {
    id: root
    objectName: "rmul3v3MiniMap"
    width: 270
    height: 160

    property var gameDataContext: typeof gameData !== "undefined" ? gameData : null
    property int currentRobotId: gameDataContext ? Number(gameDataContext.currentRobotId) : 1
    property bool clickEnabled: false
    property real normX: 0
    property real normY: 0
    property int pendingMarkType: -1
    property string pendingMarkLabel: ""
    property double commandMarkerNowMs: Date.now()
    readonly property var activeRobotIds: [1, 3, 7, 101, 103, 107]

    signal mapClicked(real x, real y)

    function isActiveRobotId(robotId) {
        const id = Number(robotId)
        for (let i = 0; i < activeRobotIds.length; ++i) {
            if (Number(activeRobotIds[i]) === id)
                return true
        }
        return false
    }

    function normalizedX(value) {
        let x = Number(value)
        if (!Number.isFinite(x))
            return 0
        if (x > 1 || x < 0)
            x /= 12
        return Math.max(0, Math.min(1, x))
    }

    function normalizedY(value) {
        let y = Number(value)
        if (!Number.isFinite(y))
            return 0
        if (y > 1 || y < 0)
            y /= 8
        return Math.max(0, Math.min(1, y))
    }

    function robotNumber(robotId) {
        const id = Number(robotId)
        return id >= 100 ? id - 100 : id
    }

    function markerColor(markType) {
        if (markType === 1)
            return "#18D26E"
        if (markType === 3)
            return "#FFB340"
        if (markType === 2)
            return "#15D7C7"
        return "#F25B6A"
    }

    ListModel {
        id: markersModel
    }

    ListModel {
        id: commandMarkersModel
    }

    function reloadMarkersFromGameData() {
        markersModel.clear()
        if (!gameDataContext || !gameDataContext.miniMapMarkers)
            return

        const markers = gameDataContext.miniMapMarkers
        for (let i = 0; i < markers.length; ++i) {
            const marker = markers[i]
            if (isActiveRobotId(marker.robotId))
                markersModel.append(marker)
        }
    }

    function setPendingMarkMode(markType, label) {
        pendingMarkType = Number(markType)
        pendingMarkLabel = String(label)
    }

    function clearPendingMarkMode() {
        pendingMarkType = -1
        pendingMarkLabel = ""
    }

    function addCommandMarker(x, y, markType, label) {
        commandMarkerNowMs = Date.now()
        commandMarkersModel.append({
            "normX": Math.max(0, Math.min(1, Number(x))),
            "normY": Math.max(0, Math.min(1, Number(y))),
            "markType": Number(markType),
            "bornAt": commandMarkerNowMs,
            "expiresAt": commandMarkerNowMs + 1500
        })
    }

    function cleanupExpiredCommandMarkers() {
        const now = Date.now()
        for (let i = commandMarkersModel.count - 1; i >= 0; --i) {
            if (commandMarkersModel.get(i).expiresAt <= now)
                commandMarkersModel.remove(i)
        }
    }

    Component.onCompleted: reloadMarkersFromGameData()

    Connections {
        target: root.gameDataContext
        function onRobotPositionUpdated() { root.reloadMarkersFromGameData() }
        function onRobotDataUpdated() { root.reloadMarkersFromGameData() }
    }

    Timer {
        interval: 100
        repeat: true
        running: commandMarkersModel.count > 0
        onTriggered: {
            root.commandMarkerNowMs = Date.now()
            root.cleanupExpiredCommandMarkers()
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "#02070d"
        border.color: "#25445b"
        border.width: 1
    }

    Text {
        x: 8
        y: 4
        text: "3V3 MINI MAP"
        color: "#dcefff"
        font.pixelSize: Math.max(9, root.height * 0.06)
        font.bold: true
    }

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 5
        width: 54
        height: 15
        radius: 2
        color: "#102a3d"
        border.color: "#42b9d8"
        Text {
            anchors.centerIn: parent
            text: "RMUL 3V3"
            color: "#75d9ef"
            font.pixelSize: 8
            font.bold: true
        }
    }

    Rectangle {
        id: field
        x: 8
        y: 23
        width: root.width - 16
        height: root.height - 31
        color: "#07131e"
        border.color: "#436070"
        border.width: 1

        Canvas {
            anchors.fill: parent
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.strokeStyle = "#142b3b"
                ctx.lineWidth = 0.7
                for (let i = 1; i < 12; ++i) {
                    ctx.beginPath()
                    ctx.moveTo(width * i / 12, 0)
                    ctx.lineTo(width * i / 12, height)
                    ctx.stroke()
                }
                for (let j = 1; j < 8; ++j) {
                    ctx.beginPath()
                    ctx.moveTo(0, height * j / 8)
                    ctx.lineTo(width, height * j / 8)
                    ctx.stroke()
                }
                ctx.strokeStyle = "#31556d"
                ctx.lineWidth = 1
                ctx.beginPath()
                ctx.moveTo(width / 2, 0)
                ctx.lineTo(width / 2, height)
                ctx.stroke()
            }
        }

        Repeater {
            model: [
                { x: 0.025, y: 0.035, w: 0.20, h: 0.22, label: "红方补给", color: "#ff5366" },
                { x: 0.225, y: 0.15, w: 0.16, h: 0.47, label: "红方高地", color: "#4ac6b1" },
                { x: 0.385, y: 0.32, w: 0.24, h: 0.34, label: "中央控制", color: "#5cddb5" },
                { x: 0.625, y: 0.38, w: 0.16, h: 0.47, label: "蓝方高地", color: "#4ac6b1" },
                { x: 0.785, y: 0.745, w: 0.19, h: 0.22, label: "蓝方补给", color: "#39b8ff" }
            ]
            Rectangle {
                id: zone
                required property var modelData
                readonly property color zoneColor: modelData.color
                x: modelData.x * field.width
                y: modelData.y * field.height
                width: modelData.w * field.width
                height: modelData.h * field.height
                color: Qt.rgba(zoneColor.r, zoneColor.g, zoneColor.b, 0.10)
                border.color: modelData.color
                border.width: 1
                Text {
                    anchors.centerIn: parent
                    text: zone.modelData.label
                    color: zone.modelData.color
                    font.pixelSize: Math.max(7, Math.min(10, field.width / 30))
                    font.bold: true
                }
            }
        }

        Repeater {
            model: markersModel
            delegate: Item {
                id: robotMarker
                objectName: "miniMapRobot" + robotId

                required property int robotId
                required property bool isRed
                required property real posX
                required property real posY
                required property real angle
                required property bool isHighLight
                required property bool isDead

                readonly property bool self: robotId === root.currentRobotId
                readonly property color teamColor: isRed ? "#ff5366" : "#39b8ff"
                width: 20
                height: 20
                x: root.normalizedX(posX) * field.width - width / 2
                y: root.normalizedY(posY) * field.height - height / 2
                opacity: isDead ? 0.42 : 1
                z: self ? 5 : 4

                Item {
                    anchors.centerIn: parent
                    width: 16
                    height: 16
                    rotation: robotMarker.angle
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: -8
                        width: 2
                        height: 10
                        color: robotMarker.teamColor
                    }
                }

                Rectangle {
                    anchors.centerIn: parent
                    width: robotMarker.isHighLight ? parent.width + 8 : parent.width
                    height: width
                    radius: width / 2
                    color: "#07131e"
                    border.color: robotMarker.self ? "#ffffff" : robotMarker.teamColor
                    border.width: robotMarker.self || robotMarker.isHighLight ? 2 : 1
                }

                Text {
                    anchors.centerIn: parent
                    text: robotMarker.isDead ? "×" : root.robotNumber(robotMarker.robotId)
                    color: robotMarker.isDead ? "#ffcc7a" : "#ffffff"
                    font.pixelSize: 10
                    font.bold: true
                }
            }
        }

        Repeater {
            model: commandMarkersModel
            delegate: Item {
                id: commandMarker

                required property real normX
                required property real normY
                required property int markType
                required property double bornAt
                required property double expiresAt

                width: 14
                height: 14
                x: normX * field.width - width / 2
                y: normY * field.height - height / 2
                opacity: Math.max(0, Math.min(1, (expiresAt - root.commandMarkerNowMs) / 350))

                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: "transparent"
                    border.color: root.markerColor(commandMarker.markType)
                    border.width: 2
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: 4
                    height: 4
                    radius: 2
                    color: root.markerColor(commandMarker.markType)
                }
            }
        }
    }

    MouseArea {
        anchors.fill: field
        enabled: root.clickEnabled
        onClicked: mouse => {
            root.normX = Math.max(0, Math.min(1, mouse.x / width))
            root.normY = Math.max(0, Math.min(1, mouse.y / height))
            root.mapClicked(root.normX, root.normY)
        }
    }
}
