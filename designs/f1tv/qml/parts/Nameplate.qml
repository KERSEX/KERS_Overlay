// Nameplate im Stil des F1-TV-Leaderboards (Design "F1 TV", ab 0.3.4).
//
//   ┌─────────────┬▌──────────────────────┐
//   │ STREAMER    │▌ WHO_KERS             │   ein Block wie der Tower, Zeile an Zeile;
//   │ KOMMENTATOR │▌ MAX MUSTERMANN       │   jede Person in ihrem eigenen Farbton
//   │ CO-KOMM.    │▌ FINN CHEST           │   (Rolle, Streifen und Name) wie ein Team
//   └─────────────┴───────────────────────┘
//
// Die Rolle steht in der dunklen Spalte (wie die Positionen im Tower), dahinter der
// Streifen in der Farbe der Zeile und der Name. Reihenfolge Rolle|Name oder Name|Rolle
// ueber die Einstellung nameplate_order. Ersetzt parts/Nameplate.qml - gleiche Daten
// (Kers.settings.nameplate, Farbe je Zeile vom Server) und derselbe Regie-Schalter.

import QtQuick
import ".."

Rectangle {
    id: plate

    readonly property var ex: Theme.extra
    readonly property var zeilen: (Kers.settings.nameplate || []).filter(function (z) {
        return z && (String(z.rolle || "").trim() !== "" || String(z.name || "").trim() !== "");
    })
    readonly property bool nameZuerst: Kers.settings.nameplateNameZuerst
    readonly property int rowH: 36
    readonly property int streifen: 4
    // Breiteste Rolle und breitester Name, damit alle Zeilen buendig sind. Ohne jede
    // Rolle faellt die dunkle Spalte weg.
    readonly property real rolleW: {
        let m = 0;
        for (let i = 0; i < rep.count; i++) {
            const it = rep.itemAt(i);
            if (it) m = Math.max(m, it.rolleIW);
        }
        return m > 0 ? Math.ceil(m) + 26 : 0;
    }
    readonly property real nameW: {
        let m = 0;
        for (let i = 0; i < rep.count; i++) {
            const it = rep.itemAt(i);
            if (it) m = Math.max(m, it.nameIW);
        }
        return Math.max(170, Math.ceil(m) + 34);
    }

    width: rolleW + streifen + nameW
    height: zeilen.length * rowH
    radius: Theme.panelRadius
    color: Theme.panelBg
    border.width: 1
    border.color: Theme.panelBorder

    opacity: Kers.regie.nameplate && zeilen.length > 0 ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 350 } }

    Repeater {
        id: rep
        model: plate.zeilen

        Item {
            id: zeile
            required property var modelData
            required property int index
            readonly property color farbe: modelData.farbe || "#ffffff"
            readonly property bool oben: index === 0
            readonly property bool unten: index === plate.zeilen.length - 1
            readonly property real rolleIW: rolleText.implicitWidth
            readonly property real nameIW: nameText.implicitWidth
            readonly property real nameX: plate.nameZuerst ? plate.streifen : plate.rolleW + plate.streifen

            y: index * plate.rowH
            width: plate.width
            height: plate.rowH

            // Jede zweite Zeile etwas heller, darueber der Farbton der Person
            Rectangle {
                x: zeile.nameX
                width: plate.nameW
                height: parent.height
                color: Qt.rgba(1, 1, 1, zeile.index % 2 ? 0.035 : 0)
            }
            Rectangle {
                x: zeile.nameX
                width: plate.nameW
                height: parent.height
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: Qt.rgba(zeile.farbe.r, zeile.farbe.g, zeile.farbe.b, 0.42) }
                    GradientStop { position: 0.85; color: Qt.rgba(zeile.farbe.r, zeile.farbe.g, zeile.farbe.b, 0.14) }
                    // am Rand aus, sonst stuende der Ton ueber den runden Ecken
                    GradientStop { position: 1.0; color: plate.nameZuerst ? Qt.rgba(zeile.farbe.r, zeile.farbe.g, zeile.farbe.b, 0.12) : "transparent" }
                }
            }

            // Rolle in der dunklen Spalte
            Rectangle {
                x: plate.nameZuerst ? plate.streifen + plate.nameW : 0
                width: plate.rolleW
                height: parent.height
                visible: plate.rolleW > 0
                // dunkle Spalte, aber im Ton der Person
                color: Qt.tint(plate.ex.posBg || "#14151a", Qt.rgba(zeile.farbe.r, zeile.farbe.g, zeile.farbe.b, 0.22))
                topLeftRadius: !plate.nameZuerst && zeile.oben ? plate.radius : 0
                bottomLeftRadius: !plate.nameZuerst && zeile.unten ? plate.radius : 0
                topRightRadius: plate.nameZuerst && zeile.oben ? plate.radius : 0
                bottomRightRadius: plate.nameZuerst && zeile.unten ? plate.radius : 0
                Text {
                    id: rolleText
                    anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                    text: String(zeile.modelData.rolle || "").trim()
                    color: Theme.textMuted
                    font { family: Theme.display; pixelSize: 13; weight: Font.Bold; letterSpacing: 1
                           capitalization: Font.AllUppercase }
                }
            }

            // Streifen in der Farbe der Zeile (wie die Teamfarbe im Leaderboard)
            Rectangle {
                x: plate.nameZuerst ? 0 : plate.rolleW
                width: plate.streifen
                height: parent.height
                color: zeile.farbe
                topLeftRadius: plate.nameZuerst && zeile.oben ? plate.radius : 0
                bottomLeftRadius: plate.nameZuerst && zeile.unten ? plate.radius : 0
            }

            Text {
                id: nameText
                anchors { left: parent.left; leftMargin: zeile.nameX + 12; verticalCenter: parent.verticalCenter }
                text: String(zeile.modelData.name || "").trim()
                color: Theme.textMain
                font { family: Theme.display; pixelSize: 17; weight: Font.Bold; letterSpacing: 0.4
                       capitalization: Font.AllUppercase }
            }

            // Trennlinie wie zwischen den Tower-Zeilen
            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 1
                visible: !zeile.unten
                color: Qt.rgba(0, 0, 0, 0.35)
            }
        }
    }
}
