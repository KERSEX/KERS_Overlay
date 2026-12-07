// Die Buehne: zeichnet die Szene (Overlay.qml) auf einer festen Flaeche, 1440 Einheiten hoch,
// und skaliert sie als Ganzes aufs Fenster. So sieht das HUD auf 1080p, 1440p und 4K gleich aus.
// Vorher zeichnete jeder Baustein in festen Pixeln - auf 1080p war alles ein Drittel groesser als
// auf 1440p, und die vier Battle-Boxen liefen bis in Onboard und WM-Stand (Fabian, 08.12.).
//
// 1440 = Fabians Bildschirm: dort bleibt alles 1:1, und die Layout-Werte (dx/dy, im HUD und in
// /settings) zaehlen in denselben Einheiten weiter. Die Breite folgt dem Fenster - auf 21:9
// wird die Buehne breiter, nicht alles kleiner.
//
// shortcut: Texturen (Logos mit festem sourceSize, Canvas, layer) kennen den Faktor nicht und
// werden ueber 1 hochgezogen, also nur bei 4K mit 100 % Windows-Skalierung etwas weicher. Bei
// 4K mit 150 % (Windows-Vorgabe) ist der Faktor 1. Erst angehen, wenn das jemand sieht.
import QtQuick

Item {
    id: buehne
    readonly property real faktor: height > 0 ? height / 1440 : 1

    Overlay {
        width: buehne.width / buehne.faktor
        height: 1440
        scale: buehne.faktor
        transformOrigin: Item.TopLeft
    }
}
