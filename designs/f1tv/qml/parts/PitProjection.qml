// Pit-Projektion im Stil der F1-TV-Grafik (Design "F1 TV", ab 0.3.4).
//
//   ┌──────────────────────────────────┐
//   │      PIT STOP PROJECTION  27,8 s │   Kopf wie die Battle-Boxen, rechts was ein Stopp kostet
//   │ [4]  LECLERC          →   [9]    │   Platz jetzt -> Platz nach dem Stopp
//   └──────────────────────────────────┘
//
// Ersetzt parts/PitProjection.qml - gleiche Daten (Kers.pitProjection), gleicher
// Ausloeser (beschaedigtes Kamera-Auto).

import QtQuick
import ".."

Rectangle {
    id: pp

    readonly property var src: Kers.pitProjection
    readonly property var ex: Theme.extra

    width: 300
    height: kopf.height + 34
    radius: Theme.panelRadius
    color: Theme.panelBg
    border.width: 1
    border.color: Theme.panelBorder

    opacity: src.isVisible ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 350 } }

    Rectangle {
        id: kopf
        width: parent.width
        height: 30
        topLeftRadius: pp.radius
        topRightRadius: pp.radius
        color: pp.ex.lapBar || Theme.headerRowBg
        Text {
            anchors.centerIn: parent
            text: "PIT STOP PROJECTION"
            color: Theme.textMain
            font { family: Theme.display; pixelSize: 15; weight: Font.Bold; letterSpacing: 1 }
        }
        Text {                              // gemessen aus echten Stopps (ab 0.3.6)
            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
            visible: pp.src.verlust > 0
            text: pp.src.verlust.toFixed(1).replace(".", ",") + " s"
            color: Theme.textMuted
            font { family: Theme.display; pixelSize: 13; weight: Font.DemiBold }
        }
    }

    Item {
        anchors { top: kopf.bottom; left: parent.left; right: parent.right; bottom: parent.bottom }

        Rectangle {                         // Platz jetzt
            id: jetzt
            width: 34
            height: parent.height
            bottomLeftRadius: pp.radius
            color: pp.src.current === 1 ? (pp.ex.p1Bg || Theme.accent) : (pp.ex.posBg || "#14151a")
            Text {
                anchors.centerIn: parent
                text: pp.src.current
                color: Theme.textMain
                font { family: Theme.display; pixelSize: 15; weight: Font.DemiBold; features: ({ "tnum": 1 }) }
            }
        }
        Text {
            anchors { left: jetzt.right; leftMargin: 10; right: pfeil.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
            text: pp.src.name
            elide: Text.ElideRight
            color: Theme.textMain
            font { family: Theme.display; pixelSize: 16; weight: Font.Bold; letterSpacing: 0.4; capitalization: Font.AllUppercase }
        }
        Text {
            id: pfeil
            anchors { right: danach.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
            text: "→"
            color: Theme.textMuted
            font { family: Theme.display; pixelSize: 16; weight: Font.Bold }
        }
        Rectangle {                         // Platz nach dem Stopp
            id: danach
            anchors.right: parent.right
            width: 34
            height: parent.height
            bottomRightRadius: pp.radius
            color: pp.src.projected > pp.src.current ? (pp.ex.loss || "#e10600") : (pp.ex.posBg || "#14151a")
            Text {
                anchors.centerIn: parent
                text: pp.src.projected
                color: Theme.textMain
                font { family: Theme.display; pixelSize: 15; weight: Font.DemiBold; features: ({ "tnum": 1 }) }
            }
        }
    }
}
