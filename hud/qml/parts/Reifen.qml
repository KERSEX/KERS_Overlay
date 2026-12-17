// Reifen: wer faehrt seit wann auf welcher Mischung - ein Balken je Stint (ab 0.3.6).
// Kommt aus der Regie (Verlaufs-Chart > Reifen) oder mit !reifen aus dem Twitch-Chat.
//
// Anders als die Charts ohne dunklen Grund und am rechten Rand: was Zuschauer
// einblenden, darf das Rennen nicht verdecken.

import QtQuick
import ".."

Rectangle {
    id: reifen

    readonly property var src: Kers.charts
    readonly property bool an: src.isVisible && src.mode === "reifen"
    readonly property int zeileH: 34
    readonly property int bahnX: 262              // links davon Platz, Team und Name

    opacity: an ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 250 } }

    width: 800
    height: head.height + 12 + Math.max(1, src.reifen.length) * zeileH + 34
    // Liegt ueber der Streckenkarte: deckend, egal was der Deckkraft-Regler sagt
    color: Qt.rgba(Theme.panelBg.r, Theme.panelBg.g, Theme.panelBg.b, 1)
    border.width: 1
    border.color: Qt.rgba(1, 1, 1, 0.12)
    radius: 14
    clip: true

    Rectangle {
        id: head
        width: parent.width
        height: 52
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Theme.towerHead1 }
            GradientStop { position: 1.0; color: Theme.towerHead2 }
        }
        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: Theme.accentWidth
            color: Theme.accent
        }
        Text {
            anchors { left: parent.left; leftMargin: 20; verticalCenter: parent.verticalCenter }
            text: reifen.src.title
            color: Theme.textMain
            font { family: Theme.display; pixelSize: 28; weight: Font.Bold
                   letterSpacing: 3; capitalization: Font.AllUppercase }
        }
        Text {
            anchors { right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter }
            text: "Runden je Satz"
            color: Theme.textMuted
            font { family: Theme.sans; pixelSize: 13 }
        }
    }

    Text {
        visible: reifen.src.emptyText !== ""
        x: 20
        y: head.height + 18
        text: reifen.src.emptyText
        color: Theme.textMuted
        font { family: Theme.sans; pixelSize: 14 }
    }

    // Rundenraster mit Beschriftung unten
    Repeater {
        id: raster
        readonly property int schritt: Math.max(1, Math.round(reifen.src.maxLap / 8))
        model: reifen.src.maxLap > 0 ? Math.floor(reifen.src.maxLap / schritt) + 1 : 0
        Item {
            required property int index
            readonly property int runde: index * raster.schritt
            x: reifen.bahnX + runde / reifen.src.maxLap * (reifen.width - reifen.bahnX - 20)
            Rectangle {
                y: head.height + 8
                width: 1
                height: reifen.height - head.height - 38
                color: Qt.rgba(1, 1, 1, 0.07)
            }
            Text {
                x: -width / 2
                y: reifen.height - 26
                text: parent.runde
                color: Theme.textMuted
                font { family: Theme.sans; pixelSize: 13 }
            }
        }
    }

    Repeater {
        model: reifen.src.reifen
        Item {
            id: zeile
            required property var modelData
            required property int index
            y: head.height + 8 + index * reifen.zeileH
            width: reifen.width
            height: reifen.zeileH
            opacity: modelData.raus ? 0.45 : 1

            Text {
                x: 14
                width: 30
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignRight
                text: zeile.modelData.pos
                color: Theme.textMain
                font { family: Theme.display; pixelSize: 22; weight: Font.Bold }
            }
            Rectangle {
                x: 54
                anchors.verticalCenter: parent.verticalCenter
                width: 4
                height: 20
                color: zeile.modelData.farbe
            }
            Text {
                x: 66
                width: reifen.bahnX - x - 10
                anchors.verticalCenter: parent.verticalCenter
                text: zeile.modelData.name
                elide: Text.ElideRight
                color: Theme.textMain
                font { family: Theme.sans; pixelSize: 15; weight: Font.Bold }
            }
            Item {
                id: bahn
                x: reifen.bahnX
                width: reifen.width - x - 20
                height: parent.height

                Repeater {
                    model: zeile.modelData.teile
                    Rectangle {
                        required property var modelData
                        readonly property int runden: modelData.bis - modelData.von
                        x: modelData.von / reifen.src.maxLap * bahn.width
                        width: Math.max(4, runden / reifen.src.maxLap * bahn.width - 2)
                        height: 22
                        radius: 4
                        anchors.verticalCenter: parent.verticalCenter
                        color: modelData.farbe
                        Text {
                            anchors.centerIn: parent
                            visible: parent.runden > 0 && parent.width > implicitWidth + 4
                            text: parent.width > 46 ? parent.modelData.mischung + " " + parent.runden : parent.runden
                            color: parent.modelData.hell ? "#15151e" : "#ffffff"
                            font { family: Theme.sans; pixelSize: 13; weight: Font.Black }
                        }
                    }
                }
            }
        }
    }
}
