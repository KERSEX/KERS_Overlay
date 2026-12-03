// Nameplate im Stil der F1-TV-Grafik (Design "F1 TV", ab 0.3.4).
//
//   ┌─────────────┬──────────────────────────┐
//   │ STREAMER    │ WHO_KERS                 │   Rolle im dunklen Band,
//   │ KOMMENTATOR │ MAX MUSTERMANN           │   Name fett in Grossbuchstaben
//   └─────────────┴──────────────────────────┘
//
// Ersetzt parts/Nameplate.qml - gleiche Daten (Kers.settings.nameplate), gleicher
// Schalter (Regie > Einblendungen). Dunkle Baender, kein Rot.

import QtQuick
import ".."

Rectangle {
    id: plate

    readonly property var ex: Theme.extra
    readonly property int rowH: 38
    readonly property var zeilen: (Kers.settings.nameplate || []).filter(function (z) {
        return z && (String(z.rolle || "").trim() !== "" || String(z.name || "").trim() !== "");
    })

    width: 420
    height: liste.height + 6
    radius: Theme.panelRadius
    color: Theme.panelBg
    border.width: 1
    border.color: Theme.panelBorder

    opacity: Kers.regie.nameplate && zeilen.length > 0 ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 350 } }

    Column {
        id: liste
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 3 }
        spacing: 2

        Repeater {
            model: plate.zeilen

            Item {
                required property var modelData
                width: liste.width
                height: plate.rowH

                Rectangle {
                    id: rolle
                    width: 156
                    height: parent.height
                    color: plate.ex.lapBar || Theme.headerRowBg
                    Text {
                        anchors { left: parent.left; leftMargin: 12; right: parent.right; rightMargin: 8
                                  verticalCenter: parent.verticalCenter }
                        text: String(modelData.rolle || "").trim()
                        elide: Text.ElideRight
                        color: Theme.textMuted
                        font { family: Theme.display; pixelSize: 13; weight: Font.Bold; letterSpacing: 1
                               capitalization: Font.AllUppercase }
                    }
                }
                Text {
                    anchors { left: rolle.right; leftMargin: 12; right: parent.right; rightMargin: 12
                              verticalCenter: parent.verticalCenter }
                    text: String(modelData.name || "").trim()
                    elide: Text.ElideRight
                    color: Theme.textMain
                    font { family: Theme.display; pixelSize: 19; weight: Font.Bold; letterSpacing: 0.4
                           capitalization: Font.AllUppercase }
                }
            }
        }
    }
}
