// Wischer in der VirtualCam (ab 0.3.4, Fabian): beginnt eine Wiederholung, ziehen zwei
// schraege Baender im dunklen F1-TV-Grau mit feinen weissen Kanten von links ueber das
// Bild (das hellere laeuft voraus), halten kurz mit "REPLAY" und ziehen nach rechts ab.
// Am Ende der Wiederholung dasselbe ohne Schrift (zurueck zu live). Kein Rot (Fabian).

import QtQuick
import ".."

Item {
    id: wisch

    property bool replay: false
    property color farbe: "#14151a"     // vorderes Band, traegt die Schrift
    property color farbe2: "#2a2b33"    // hinteres Band, laeuft voraus

    anchors.fill: parent
    clip: true

    readonly property real schraege: height * 0.35
    readonly property real startX: -(width + schraege * 2)
    readonly property real mitteX: -schraege
    readonly property real endX: width + schraege
    property string schriftText: ""

    onReplayChanged: {
        schriftText = replay ? "REPLAY" : "";
        lauf.restart();
    }

    component Band: Item {
        property alias farbe: flaeche.color
        width: wisch.width + wisch.schraege * 2
        height: wisch.height
        x: wisch.startX
        visible: lauf.running
        // Scherung um die Mitte: oben um schraege/2 nach rechts, unten nach links.
        transform: Matrix4x4 {
            matrix: Qt.matrix4x4(1, -0.35, 0, wisch.schraege / 2, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
        }
        Rectangle { id: flaeche; anchors.fill: parent }
        Rectangle { width: 2; height: parent.height; color: "#ffffff"; opacity: 0.85 }
        Rectangle { x: parent.width - 2; width: 2; height: parent.height; color: "#ffffff"; opacity: 0.85 }
    }

    Band { id: hinten; farbe: wisch.farbe2 }
    Band { id: vorn; farbe: wisch.farbe }

    Text {
        id: schrift
        anchors.centerIn: parent
        text: wisch.schriftText
        opacity: 0
        color: "#ffffff"
        font { family: Theme.display; pixelSize: Math.round(wisch.height * 0.11); weight: Font.Bold
               letterSpacing: 6 }
    }

    SequentialAnimation {
        id: lauf
        ParallelAnimation {
            NumberAnimation { target: hinten; property: "x"; from: wisch.startX; to: wisch.mitteX
                              duration: 260; easing.type: Easing.OutCubic }
            SequentialAnimation {
                PropertyAction { target: vorn; property: "x"; value: wisch.startX }
                PauseAnimation { duration: 80 }
                NumberAnimation { target: vorn; property: "x"; to: wisch.mitteX
                                  duration: 260; easing.type: Easing.OutCubic }
            }
        }
        NumberAnimation { target: schrift; property: "opacity"; from: 0; to: 1; duration: 150 }
        PauseAnimation { duration: wisch.schriftText ? 500 : 100 }
        ParallelAnimation {
            NumberAnimation { target: schrift; property: "opacity"; to: 0; duration: 120 }
            NumberAnimation { target: hinten; property: "x"; to: wisch.endX
                              duration: 260; easing.type: Easing.InCubic }
            SequentialAnimation {
                PauseAnimation { duration: 80 }
                NumberAnimation { target: vorn; property: "x"; to: wisch.endX
                                  duration: 260; easing.type: Easing.InCubic }
            }
        }
    }
}
