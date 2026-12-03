// Nameplate (ab 0.3.4): freie Zeilen "Rolle / Name" - Streamer, Kommentator, Gast ...
//
//   ┌────────────────────────────┐
//   │▌ STREAMER                  │   Rolle klein, Name gross. Jede Person in ihrem
//   │▌ WHO_KERS                  │   eigenen Farbton (Kante + Ton ueber die ganze
//   ├────────────────────────────┤   Zeile; Farbe vom Server, in /settings waehlbar),
//   │▌ KOMMENTATOR               │   jede zweite Zeile etwas heller
//   │▌ Max Mustermann            │
//   └────────────────────────────┘
//
// Eingetragen in /settings (Sendebild > Nameplate), ein- und ausgeblendet in der
// Regie unter Einblendungen. "Name zuerst" (nameplate_order) stellt den Namen ueber
// die Rolle. Leere Zeilen fallen weg. Das F1-TV-Design ersetzt
// diese Datei durch designs/f1tv/qml/parts/Nameplate.qml.

import QtQuick
import ".."

Rectangle {
    id: plate

    readonly property var zeilen: (Kers.settings.nameplate || []).filter(function (z) {
        return z && (String(z.rolle || "").trim() !== "" || String(z.name || "").trim() !== "");
    })

    width: 400
    height: liste.height + Theme.accentWidth
    radius: Theme.panelRadius
    color: Theme.panelBg
    border.width: 1
    border.color: Theme.panelBorder
    clip: true

    opacity: Kers.regie.nameplate && zeilen.length > 0 ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 350 } }

    Rectangle {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: Theme.accentWidth
        color: Theme.accent
    }

    Column {
        id: liste
        anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: Theme.accentWidth }

        Repeater {
            model: plate.zeilen

            Item {
                id: zeile
                required property var modelData
                required property int index
                readonly property string rolle: String(modelData.rolle || "").trim()
                readonly property color farbe: modelData.farbe || Theme.accent
                width: liste.width
                height: 52

                Rectangle {                             // jede zweite Zeile etwas heller
                    anchors.fill: parent
                    color: Qt.rgba(1, 1, 1, zeile.index % 2 ? 0.035 : 0)
                }
                Rectangle {                             // die ganze Person in ihrem Farbton
                    anchors.fill: parent
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: Qt.rgba(zeile.farbe.r, zeile.farbe.g, zeile.farbe.b, 0.40) }
                        GradientStop { position: 1.0; color: Qt.rgba(zeile.farbe.r, zeile.farbe.g, zeile.farbe.b, 0.12) }
                    }
                }
                Rectangle {                             // Kante wie die Teamfarbe im Tower
                    anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
                    width: Theme.accentWidth + 1
                    color: zeile.farbe
                }
                // Rolle klein ueber dem Namen - oder darunter (Einstellung "Name zuerst")
                Column {
                    anchors { left: parent.left; leftMargin: 18; right: parent.right; rightMargin: 14
                              verticalCenter: parent.verticalCenter }
                    Text {
                        width: parent.width
                        visible: zeile.rolle !== "" && !Kers.settings.nameplateNameZuerst
                        text: zeile.rolle
                        elide: Text.ElideRight
                        color: Theme.textMuted
                        font { family: Theme.sans; pixelSize: 13; weight: Font.DemiBold; letterSpacing: 1.5
                               capitalization: Font.AllUppercase }
                        style: Theme.textOutline > 0 ? Text.Outline : Text.Raised
                        styleColor: Theme.textStyleColor
                    }
                    Text {
                        width: parent.width
                        visible: text !== ""
                        text: String(zeile.modelData.name || "").trim()
                        elide: Text.ElideRight
                        color: Theme.textMain
                        font { family: Theme.display; pixelSize: 24; letterSpacing: 1 }
                        style: Theme.textOutline > 0 ? Text.Outline : Text.Raised
                        styleColor: Theme.textStyleColor
                    }
                    Text {
                        width: parent.width
                        visible: zeile.rolle !== "" && Kers.settings.nameplateNameZuerst
                        text: zeile.rolle
                        elide: Text.ElideRight
                        color: Theme.textMuted
                        font { family: Theme.sans; pixelSize: 13; weight: Font.DemiBold; letterSpacing: 1.5
                               capitalization: Font.AllUppercase }
                        style: Theme.textOutline > 0 ? Text.Outline : Text.Raised
                        styleColor: Theme.textStyleColor
                    }
                }
            }
        }
    }
}
