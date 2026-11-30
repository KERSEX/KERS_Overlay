// Wischer in der VirtualCam (ab 0.3.4, Fabian): beginnt eine Wiederholung, zieht ein
// schraeges Band in der Akzentfarbe von links ueber das Bild, haelt kurz mit "REPLAY"
// und zieht nach rechts ab - wie im Fernsehen. Am Ende der Wiederholung dasselbe
// Band ohne Schrift (zurueck zu live).

import QtQuick
import ".."

Item {
    id: wisch

    property bool replay: false
    property color farbe: Theme.accent

    anchors.fill: parent
    clip: true

    readonly property real schraege: height * 0.35
    property string schriftText: ""

    onReplayChanged: {
        schriftText = replay ? "REPLAY" : "";
        lauf.restart();
    }

    Item {
        id: band
        width: wisch.width + wisch.schraege * 2
        height: wisch.height
        x: -width
        visible: lauf.running
        // Scherung um die Mitte: oben um schraege/2 nach rechts, unten nach links.
        transform: Matrix4x4 {
            matrix: Qt.matrix4x4(1, -0.35, 0, wisch.schraege / 2, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
        }
        Rectangle { anchors.fill: parent; color: wisch.farbe }
        Rectangle { width: 6; height: parent.height; color: "#ffffff" }
        Rectangle { x: parent.width - 6; width: 6; height: parent.height; color: "#ffffff" }
    }

    Text {
        id: schrift
        anchors.centerIn: parent
        text: wisch.schriftText
        opacity: 0
        color: "#ffffff"
        font { family: Theme.display; pixelSize: Math.round(wisch.height * 0.13); weight: Font.Black
               italic: true; letterSpacing: 4 }
    }

    SequentialAnimation {
        id: lauf
        NumberAnimation { target: band; property: "x"; from: -band.width; to: -wisch.schraege
                          duration: 260; easing.type: Easing.OutCubic }
        NumberAnimation { target: schrift; property: "opacity"; from: 0; to: 1; duration: 120 }
        PauseAnimation { duration: wisch.schriftText ? 450 : 120 }
        ParallelAnimation {
            NumberAnimation { target: schrift; property: "opacity"; to: 0; duration: 120 }
            NumberAnimation { target: band; property: "x"; to: wisch.width + wisch.schraege
                              duration: 260; easing.type: Easing.InCubic }
        }
    }
}
