// VirtualCam im Stil der F1-TV-Grafik (Design "F1 TV", ab 0.3.3).
//
//   ┌▌──────────────────────────────────────────────┐
//   │▌ REPLAY      BATTLE FOR P1         VIRTUAL CAM │  Kopf wie die Battle-Boxen
//   ├────────────────────────────────────────────────┤
//   │          ┌──┬▌┬──────────┐                     │
//   │          │2 │▌│◆ V_INN_Y │                     │  Schilder wie Tower-Zeilen:
//   │          └──┴▌┴──────────┘                     │  Platz (P1 rot), Teamfarbe,
//   │                   ▄▄                           │  Teamlogo, Name
//   └────────────────────────────────────────────────┘
//
// Ersetzt parts/VirtualCam.qml - gleiche Daten (Kers.vcam), gleiche Bildgroesse.
// Die Schilder bleiben 18 px hoch wie im Standard: vcam.cpp schiebt sie mit diesen
// Massen auseinander, damit sie sich nicht ueberdecken.

import QtQuick
import KersCam
import ".."

Rectangle {
    id: vc

    readonly property var src: Kers.vcam
    readonly property var ex: Theme.extra
    // F1 TV sagt "Battle" (wie die Battle-Boxen), die Regie schreibt "FIGHT".
    readonly property string titel: String(src.titel || "").replace("FIGHT FOR", "BATTLE FOR")

    width: 480
    height: kopf.height + bild.height + 1
    radius: Theme.panelRadius
    color: Theme.panelBg
    border.width: 1
    border.color: Theme.panelBorder
    clip: true

    opacity: src.isVisible ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 400 } }

    // Im Bildtakt des Fensters rechnen (wie parts/VirtualCam.qml).
    FrameAnimation {
        running: vc.visible
        onTriggered: vc.src.tick()
    }

    // ── Kopf ────────────────────────────────────────────────────────────────
    Rectangle {
        id: kopf
        width: parent.width
        height: 30
        topLeftRadius: vc.radius
        topRightRadius: vc.radius
        color: vc.ex.lapBar || Theme.headerRowBg

        Rectangle {                     // roter Akzent links wie im Tower
            width: Math.max(2, Theme.accentWidth)
            height: parent.height
            topLeftRadius: vc.radius
            color: Theme.accent
        }

        Rectangle {
            id: replay
            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
            width: vc.src.replay ? replayText.implicitWidth + 12 : 0
            height: 18
            radius: 2
            visible: vc.src.replay
            color: vc.ex.p1Bg || Theme.accent
            Text {
                id: replayText
                anchors.centerIn: parent
                text: "REPLAY"
                color: "#ffffff"
                font { family: Theme.display; pixelSize: 11; weight: Font.Black; letterSpacing: 1 }
            }
        }

        // Mittig im Platz zwischen REPLAY und "VIRTUAL CAM"
        Text {
            anchors { left: parent.left; leftMargin: 12 + replay.width + (vc.src.replay ? 8 : 0)
                      right: kameraText.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
            horizontalAlignment: Text.AlignHCenter
            text: vc.titel
            color: Theme.textMain
            elide: Text.ElideRight
            font { family: Theme.display; pixelSize: 15; weight: Font.Bold; letterSpacing: 1
                   capitalization: Font.AllUppercase }
        }

        Text {
            id: kameraText
            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
            text: "VIRTUAL CAM"
            color: Theme.textMuted
            font { family: Theme.display; pixelSize: 10; weight: Font.DemiBold; letterSpacing: 1.2 }
        }
    }

    // ── Bild ────────────────────────────────────────────────────────────────
    VirtualCamView {
        id: bild
        anchors.top: kopf.bottom
        x: 1
        width: parent.width - 2
        height: Math.round(width * 9 / 16)
        quelle: vc.src
        fixedColorBufferWidth: Math.round(width * vc.scale * Screen.devicePixelRatio)
        fixedColorBufferHeight: Math.round(height * vc.scale * Screen.devicePixelRatio)

        // Namensschilder wie Tower-Zeilen. Feste Plaetze statt Modell-Liste (die Liste
        // kommt 30-120x je Sekunde neu - siehe parts/VirtualCam.qml).
        Repeater {
            model: 6
            Rectangle {
                id: schild
                required property int index
                readonly property var s: vc.src.schilder[index] ?? null
                readonly property bool haupt: s !== null && s.haupt
                readonly property int platz: s ? (s.pos || 0) : 0
                readonly property int links: platz > 0 ? 20 : 0

                visible: s !== null
                x: s ? Math.round(s.x * bild.width - width / 2) : 0
                y: s ? Math.round(s.y * bild.height - height - 4) : 0
                width: links + 2 + (logo.visible ? 18 : 6) + name.implicitWidth + 7
                height: 18
                radius: 2
                color: haupt ? Qt.rgba(0.07, 0.075, 0.09, 0.92) : Qt.rgba(0.07, 0.075, 0.09, 0.72)

                Rectangle {                 // Platz - P1 rot wie im Tower
                    visible: schild.platz > 0
                    width: 20
                    height: parent.height
                    topLeftRadius: 2
                    bottomLeftRadius: 2
                    color: schild.platz === 1 ? (vc.ex.p1Bg || Theme.accent) : (vc.ex.posBg || "#14151a")
                    Text {
                        anchors.centerIn: parent
                        text: schild.platz
                        color: Theme.textMain
                        font { family: Theme.display; pixelSize: 11; weight: Font.DemiBold; features: ({ "tnum": 1 }) }
                    }
                }
                Rectangle {                 // Teamfarbe
                    x: schild.links
                    width: 2
                    height: parent.height
                    color: schild.s ? schild.s.farbe : Theme.textMuted
                }
                Image {
                    id: logo
                    x: schild.links + 6
                    anchors.verticalCenter: parent.verticalCenter
                    width: 12
                    height: 12
                    source: schild.s && schild.s.logo ? Theme.teamLogo(schild.s.logo) : ""
                    visible: source != ""
                    fillMode: Image.PreserveAspectFit
                    sourceSize { width: 24; height: 24 }
                    smooth: true
                    mipmap: true
                }
                Text {
                    id: name
                    x: schild.links + 2 + (logo.visible ? 18 : 6)
                    anchors.verticalCenter: parent.verticalCenter
                    text: schild.s ? schild.s.name : ""
                    color: schild.haupt ? Theme.textMain : Theme.textMuted
                    font { family: Theme.display; pixelSize: 11; weight: Font.Bold; letterSpacing: 0.3 }
                }
            }
        }

        // Wischer bei Beginn/Ende einer Wiederholung (ab 0.3.4) - rot wie P1 im Tower
        ReplayWipe { replay: vc.src.replay; farbe: vc.ex.p1Bg || Theme.accent; z: 10 }
    }
}
