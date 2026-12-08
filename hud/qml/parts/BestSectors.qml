// Best Sectors (ab 0.3.5 eigener Baustein, vorher der Fuss des F1-TV-Towers - Fabian 08.12.):
// in der Quali je Sektor der beste gueltige mit Fahrer, darunter die theoretische Bestzeit
// daraus. Die Zeiten rechnet die Bruecke (SessionState.bestSectors/idealLap), gueltige
// Sektoren nur (Server). Eine Datei fuer alle Designs: Schrift und Flaechen vom Theme,
// Kopfband und Lila aus extra.lapBar/extra.purple, sonst die eingebauten Werte.

import QtQuick
import ".."
import "../Fmt.js" as Fmt

Item {
    id: box

    readonly property var ex: Theme.extra
    // Gezeichnet in Tower-Einheiten und so gross wie vorher im Tower (der skaliert sich
    // auf der Buehne mit ~1,27)
    readonly property real massstab: 1.25
    readonly property color lila: ex.purple || "#c44dff"

    visible: Kers.settings.showBestSectors && Kers.session.isQuali
             && Kers.session.bestSectors.some(s => s.zeit > 0)
    width: inhalt.width * massstab
    height: inhalt.height * massstab

    Rectangle {
        id: inhalt
        width: 300
        height: spalte.height
        transformOrigin: Item.TopLeft
        scale: box.massstab
        radius: Theme.panelRadius
        color: Theme.panelBg
        border { width: 1; color: Theme.panelBorder }

        Column {
            id: spalte
            width: parent.width

            Rectangle {
                width: parent.width
                height: 26
                radius: Theme.panelRadius
                color: box.ex.lapBar || Theme.headerRowBg
                // Unten eckig, oben rund wie die Flaeche
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: parent.height / 2
                    color: parent.color
                }
                Text {
                    anchors.centerIn: parent
                    text: "BEST SECTORS"
                    color: Theme.textMain
                    font { family: Theme.display; pixelSize: 13; weight: Font.Bold; letterSpacing: 1 }
                }
            }
            Repeater {
                model: Kers.session.bestSectors
                Item {
                    id: sektor
                    required property var modelData
                    required property int index
                    width: spalte.width
                    height: 28
                    Text {
                        x: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: "S" + (sektor.index + 1)
                        color: Theme.textMuted
                        font { family: Theme.display; pixelSize: 13; weight: Font.Bold }
                    }
                    Image {
                        x: 38
                        anchors.verticalCenter: parent.verticalCenter
                        width: 18
                        height: 18
                        source: sektor.modelData.logo ? Theme.teamLogo(sektor.modelData.logo) : ""
                        visible: source != ""
                        fillMode: Image.PreserveAspectFit
                        sourceSize { width: 36; height: 36 }
                        smooth: true
                        mipmap: true
                    }
                    Text {
                        x: 62
                        width: zeit.x - x - 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: sektor.modelData.name || "–"
                        elide: Text.ElideRight
                        color: Theme.textMain
                        font { family: Theme.display; pixelSize: 14; weight: Font.Bold; capitalization: Font.AllUppercase }
                    }
                    Text {
                        id: zeit
                        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                        text: sektor.modelData.zeit > 0 ? Fmt.time(sektor.modelData.zeit) : "–"
                        color: box.lila
                        font { family: Theme.display; pixelSize: 15; weight: Font.Bold; features: ({ "tnum": 1 }) }
                    }
                }
            }
            Item {
                width: parent.width
                height: 30
                Text {
                    x: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: "THEORETICAL BEST"
                    color: Theme.textMuted
                    font { family: Theme.display; pixelSize: 13; weight: Font.Bold; letterSpacing: 0.5 }
                }
                Text {
                    anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                    text: Kers.session.idealLap > 0 ? Fmt.time(Kers.session.idealLap) : "–"
                    color: Theme.textMain
                    font { family: Theme.display; pixelSize: 16; weight: Font.Black; features: ({ "tnum": 1 }) }
                }
            }
        }
    }
}
