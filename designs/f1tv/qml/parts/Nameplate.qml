// Nameplate im Stil der F1-TV-Grafik (Design "F1 TV", ab 0.3.4).
//
//   ▌[ STREAMER    ][ WHO_KERS       ]     je Zeile ein Banner wie "Fastest Lap"
//   ▌[ KOMMENTATOR ][ MAX MUSTERMANN ]     und die Rennleitung: Streifen, Band, Feld
//
// Die Banner sind untereinander buendig (Breite = laengste Rolle / laengster Name).
// Reihenfolge Rolle|Name oder Name|Rolle ueber die Einstellung nameplate_order.
// Weisser Streifen statt Rot; die Banner gleiten beim Einblenden von links herein,
// eins nach dem anderen. Ersetzt parts/Nameplate.qml - gleiche Daten und Schalter.

import QtQuick
import ".."

Item {
    id: plate

    readonly property var ex: Theme.extra
    readonly property var zeilen: (Kers.settings.nameplate || []).filter(function (z) {
        return z && (String(z.rolle || "").trim() !== "" || String(z.name || "").trim() !== "");
    })
    readonly property bool zeigen: Kers.regie.nameplate && zeilen.length > 0
    readonly property bool nameZuerst: Kers.settings.nameplateNameZuerst
    readonly property int rowH: 40
    readonly property int streifen: 6
    // Breiteste Rolle und breitester Name ueber alle Zeilen. Ohne jede Rolle faellt das Band weg.
    readonly property real rolleW: {
        let m = 0;
        for (let i = 0; i < rep.count; i++) {
            const it = rep.itemAt(i);
            if (it) m = Math.max(m, it.rolleIW);
        }
        return m > 0 ? Math.ceil(m) + 28 : 0;
    }
    readonly property real nameW: {
        let m = 0;
        for (let i = 0; i < rep.count; i++) {
            const it = rep.itemAt(i);
            if (it) m = Math.max(m, it.nameIW);
        }
        return Math.max(160, Math.ceil(m) + 34);
    }

    width: streifen + rolleW + nameW
    height: spalte.height

    opacity: zeigen ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 350 } }

    Column {
        id: spalte
        spacing: 6

        Repeater {
            id: rep
            model: plate.zeilen

            Item {
                id: zeile
                required property var modelData
                required property int index
                readonly property real rolleIW: rolleText.implicitWidth
                readonly property real nameIW: nameText.implicitWidth
                // Einschieben von links, jede Zeile etwas spaeter
                property real rein: plate.zeigen ? 0 : -28
                Behavior on rein { NumberAnimation { duration: 380 + zeile.index * 90; easing.type: Easing.OutCubic } }
                transform: Translate { x: zeile.rein }

                width: plate.width
                height: plate.rowH

                Rectangle {                         // Streifen
                    width: plate.streifen
                    height: parent.height
                    topLeftRadius: Theme.panelRadius
                    bottomLeftRadius: Theme.panelRadius
                    color: plate.ex.focus || "#ffffff"
                }
                Rectangle {                         // Rolle im dunklen Band
                    x: plate.streifen + (plate.nameZuerst ? plate.nameW : 0)
                    width: plate.rolleW
                    height: parent.height
                    visible: plate.rolleW > 0
                    topRightRadius: plate.nameZuerst ? Theme.panelRadius : 0
                    bottomRightRadius: plate.nameZuerst ? Theme.panelRadius : 0
                    color: plate.ex.lapBar || Theme.headerRowBg
                    Text {
                        id: rolleText
                        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
                        text: String(zeile.modelData.rolle || "").trim()
                        color: Theme.textMain
                        font { family: Theme.display; pixelSize: 13; weight: Font.Black; letterSpacing: 1.2
                               capitalization: Font.AllUppercase }
                    }
                }
                Rectangle {                         // Name im Feld
                    x: plate.streifen + (plate.nameZuerst ? 0 : plate.rolleW)
                    width: plate.nameW
                    height: parent.height
                    topRightRadius: plate.nameZuerst && plate.rolleW > 0 ? 0 : Theme.panelRadius
                    bottomRightRadius: plate.nameZuerst && plate.rolleW > 0 ? 0 : Theme.panelRadius
                    color: Theme.panelBg
                    Text {
                        id: nameText
                        anchors { left: parent.left; leftMargin: 16; verticalCenter: parent.verticalCenter }
                        text: String(zeile.modelData.name || "").trim()
                        color: Theme.textMain
                        font { family: Theme.display; pixelSize: 18; weight: Font.Bold; letterSpacing: 0.5
                               capitalization: Font.AllUppercase }
                    }
                }
            }
        }
    }
}
