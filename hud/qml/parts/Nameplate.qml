// Nameplate (ab 0.3.4, am 04.12. neu gebaut): wer im Stream dabei ist - Streamer, Kommentator ...
//
//   balken      ▰ STREAMER ▰ WHO_KERS          ▰    schraeg, Rolle auf heller Flaeche, Name gross
//   bauchbinde  ┃ WHO_KERS        ┃                  Name gross auf hellem Balken, Rolle im
//               ┃ STREAMER                           dunklen Band darunter (bzw. darueber)
//   karte       ┌ LIVE COMMENTARY ───────────┐       Kopf mit frei waehlbarem Titel, darunter
//               │ STREAMER      WHO_KERS     │       je Person eine Zeile
//
// Alles in /settings > Sendebild > Nameplate: Stil, Reihenfolge, Titel, Anzeige (dauerhaft oder
// als Banner mit Dauer und Wiederholung) und Einblenden (ausfahren / aufploppen). Ein- und
// ausgeschaltet wird in der Regie. Keine Farben (Fabian) - nur die Karte traegt oben den
// Akzentstreifen, ausser das Design schaltet ihn ab. Schrift, Flaechen und Ecken kommen vom
// Design, Groessen fuer dessen Schrift aus design.json extra.nameplate ({name, rolle, gewicht,
// streifen}, siehe designs/f1tv). Eine eigene Fassung je Design gibt es nicht mehr.

import QtQuick
import ".."

Item {
    id: plate

    // ── Daten ────────────────────────────────────────────────────────────────
    readonly property var eigene: (Kers.settings.nameplate || []).map(function (z) {
        return { rolle: String((z && z.rolle) || "").trim(), name: String((z && z.name) || "").trim() };
    }).filter(function (z) { return z.rolle !== "" || z.name !== ""; })
    // Layout bearbeiten ohne eigene Zeilen: ein Beispiel, damit es etwas zu greifen gibt
    readonly property var zeilen: eigene.length > 0 || !Hud.layoutEdit
                                  ? eigene : [{ rolle: "Streamer", name: "Dein Name" }]
    readonly property bool mitRolle: zeilen.some(function (z) { return z.rolle !== ""; })
    readonly property string stil: Kers.settings.nameplateStil
    readonly property bool nameZuerst: Kers.settings.nameplateNameZuerst
    readonly property bool ploppen: Kers.settings.nameplatePloppen

    // ── Look: vom Design, Groessen fuer dessen Schrift aus extra.nameplate ──────
    readonly property var np: Theme.extra.nameplate || ({})
    readonly property real nameGr: np.name || 34          // Teko (KERS) braucht mehr Pixel als Titillium
    readonly property real rolleGr: np.rolle || 15
    readonly property int nameGewicht: np.gewicht || Font.Medium
    readonly property color hell: "#f3f3f5"
    readonly property color dunkel: "#15151e"
    readonly property color rolleHell: "#eceef2"

    // ── Wann sie im Bild ist ─────────────────────────────────────────────────
    // Dauerhaft: solange der Regie-Schalter an ist. Banner: beim Einschalten (auch wenn er beim
    // Start schon an ist) fuer nameplateDauer Sekunden, danach alle nameplateAlle Minuten.
    readonly property bool an: Kers.regie.nameplate && zeilen.length > 0
    readonly property bool banner: Kers.settings.nameplateBanner
    property bool bannerDa: false
    readonly property bool da: an && (!banner || bannerDa || Hud.layoutEdit)

    function bannerZeigen() {
        bannerDa = true;
        bannerUhr.restart();
    }
    onAnChanged: {
        if (an && banner)
            bannerZeigen();
        else if (!an)
            bannerDa = false;
    }
    onBannerChanged: if (banner && an) bannerZeigen()
    Component.onCompleted: if (an && banner) bannerZeigen()

    Timer {
        id: bannerUhr
        interval: Kers.settings.nameplateDauer * 1000
        onTriggered: plate.bannerDa = false
    }
    Timer {
        interval: Math.max(1, Kers.settings.nameplateAlle) * 60000
        repeat: true
        running: plate.an && plate.banner && Kers.settings.nameplateAlle > 0
        onTriggered: plate.bannerZeigen()
    }

    // ── Auftritt: ein Wert 0..1, jede Person `versatz` ms spaeter (die Karte als Ganzes) ──
    readonly property int basis: 420
    readonly property int versatz: 90
    readonly property int stufen: stil === "karte" ? 1 : Math.max(1, zeilen.length)
    readonly property int gesamt: basis + (stufen - 1) * versatz
    property real auf: da ? 1 : 0
    Behavior on auf { NumberAnimation { duration: plate.gesamt } }
    function anteil(i) {
        return Math.max(0, Math.min(1, (auf * gesamt - i * versatz) / basis));
    }
    // Rechts im Bild faehrt sie von rechts herein, links von links
    readonly property bool rechts: parent ? x + width * scale / 2 > parent.width / 2 : false

    visible: auf > 0
    width: inhalt.item ? inhalt.item.width : 0
    height: inhalt.item ? inhalt.item.height : 0

    Loader {
        id: inhalt
        sourceComponent: plate.stil === "karte" ? karte : plate.stil === "bauchbinde" ? binde : balken
    }

    // Huelle fuer eine Person (bzw. die Karte): faehrt aus ihrem Rahmen heraus oder ploppt auf
    component Auftritt: Item {
        id: au
        property real t: 1                      // 0..1, linear
        property bool ploppen: false
        property bool rechts: false
        default property alias inhalt: koerper.data
        readonly property real weich: 1 - Math.pow(1 - t, 3)
        readonly property real feder: 1 + 2.70158 * Math.pow(t - 1, 3) + 1.70158 * Math.pow(t - 1, 2)
        clip: !ploppen && t < 1
        Item {
            id: koerper
            width: au.width
            height: au.height
            x: au.ploppen ? 0 : (au.rechts ? 1 : -1) * (1 - au.weich) * au.width
            opacity: au.ploppen ? Math.min(1, au.t * 2.5) : 1
            scale: au.ploppen ? 0.6 + 0.4 * au.feder : 1
            transformOrigin: au.rechts ? Item.Right : Item.Left
        }
    }

    // Grossbuchstaben genau mittig in einer Flaeche der Hoehe boxH - Teko und Titillium haben
    // sehr verschiedene Ober- und Unterlaengen, mittig nach Zeilenhoehe saesse Teko zu hoch
    component Schrift: Text {
        id: st
        property real boxH: 0
        y: Math.round(boxH / 2 + kappe.tightBoundingRect.height / 2 - baselineOffset)
        font.capitalization: Font.AllUppercase
        TextMetrics { id: kappe; font: st.font; text: "H" }
    }

    // ── A: Balken ────────────────────────────────────────────────────────────
    Component {
        id: balken
        Column {
            id: a
            readonly property real h: 48
            readonly property real s: h * 0.25                  // Schraege, rund 14 Grad
            readonly property real tagW: plate.mitRolle ? max("rolleIW") + 40 : 0
            readonly property real nameW: Math.max(220, max("nameIW") + 52)
            readonly property real luecke: 5
            readonly property real kappeW: 9
            function max(eig) {
                let m = 0;
                for (let i = 0; i < rep.count; i++) {
                    const it = rep.itemAt(i);
                    if (it)
                        m = Math.max(m, it[eig]);
                }
                return m;
            }
            width: s + tagW + nameW + luecke + kappeW
            spacing: 9

            Repeater {
                id: rep
                model: plate.zeilen
                Auftritt {
                    id: zeile
                    required property var modelData
                    required property int index
                    readonly property bool ohneRolle: modelData.rolle === ""
                    readonly property real rolleIW: rolleT.implicitWidth
                    readonly property real nameIW: nameT.implicitWidth
                    readonly property real rolleX: plate.nameZuerst ? a.nameW : 0
                    readonly property real nameX: plate.nameZuerst ? 0 : a.tagW
                    t: plate.anteil(index)
                    ploppen: plate.ploppen
                    rechts: plate.rechts
                    width: a.width
                    height: a.h

                    Item {                                      // Flaechen, schraeg gestellt
                        x: a.s
                        width: a.tagW + a.nameW + a.luecke + a.kappeW
                        height: a.h
                        transform: Matrix4x4 {
                            matrix: Qt.matrix4x4(1, -0.25, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
                        }
                        Rectangle {                             // Rolle
                            x: zeile.rolleX
                            width: a.tagW
                            height: a.h
                            visible: !zeile.ohneRolle && a.tagW > 0
                            antialiasing: true
                            color: plate.hell
                        }
                        Rectangle {                             // Name; ohne Rolle ueber die ganze Breite
                            x: zeile.ohneRolle ? 0 : zeile.nameX
                            width: zeile.ohneRolle ? a.tagW + a.nameW : a.nameW
                            height: a.h
                            antialiasing: true
                            color: Theme.panelBg
                        }
                        Rectangle {                             // Abschluss-Kante
                            x: a.tagW + a.nameW + a.luecke
                            width: a.kappeW
                            height: a.h
                            antialiasing: true
                            color: plate.hell
                        }
                    }
                    Schrift {
                        id: rolleT
                        boxH: a.h
                        x: a.s / 2 + zeile.rolleX + 20
                        text: zeile.modelData.rolle
                        color: plate.dunkel
                        font { family: Theme.sans; pixelSize: plate.rolleGr; weight: Font.Bold; letterSpacing: plate.rolleGr * 0.1 }
                    }
                    Schrift {
                        id: nameT
                        boxH: a.h
                        x: a.s / 2 + zeile.nameX + 22
                        text: zeile.modelData.name
                        color: Theme.textMain
                        font { family: Theme.display; pixelSize: plate.nameGr; weight: plate.nameGewicht; letterSpacing: 0.5 }
                    }
                }
            }
        }
    }

    // ── B: Bauchbinde ────────────────────────────────────────────────────────
    Component {
        id: binde
        Column {
            id: b
            readonly property real nameGr: plate.nameGr * 1.05
            readonly property real rolleGr: plate.rolleGr * 0.88
            readonly property real boxH: Math.round(nameGr * 1.3)
            readonly property real bandH: Math.round(rolleGr + 14)
            readonly property real boxW: Math.max(240, max("nameIW") + 42)
            function max(eig) {
                let m = 0;
                for (let i = 0; i < rep.count; i++) {
                    const it = rep.itemAt(i);
                    if (it)
                        m = Math.max(m, it[eig]);
                }
                return m;
            }
            width: Math.max(boxW, max("bandW"))
            spacing: 11

            Repeater {
                id: rep
                model: plate.zeilen
                Auftritt {
                    id: zeile
                    required property var modelData
                    required property int index
                    readonly property bool mitRolle: modelData.rolle !== ""
                    readonly property bool mitName: modelData.name !== ""
                    readonly property real nameIW: nameT.implicitWidth
                    readonly property real bandW: mitRolle ? rolleT.implicitWidth + 32 : 0
                    t: plate.anteil(index)
                    ploppen: plate.ploppen
                    rechts: plate.rechts
                    width: b.width
                    height: (mitName ? b.boxH : 0) + (mitRolle ? b.bandH : 0)

                    Rectangle {                                 // Name auf hellem Balken
                        y: plate.nameZuerst || !zeile.mitRolle ? 0 : b.bandH
                        width: b.boxW
                        height: b.boxH
                        visible: zeile.mitName
                        color: plate.hell
                        Schrift {
                            id: nameT
                            boxH: b.boxH
                            x: 16
                            text: zeile.modelData.name
                            color: plate.dunkel
                            font { family: Theme.display; pixelSize: b.nameGr; weight: plate.nameGewicht; letterSpacing: 0.5 }
                        }
                    }
                    Rectangle {                                 // Rolle im dunklen Band
                        y: plate.nameZuerst && zeile.mitName ? b.boxH : 0
                        width: zeile.bandW
                        height: b.bandH
                        visible: zeile.mitRolle
                        color: Theme.panelBg
                        Schrift {
                            id: rolleT
                            boxH: b.bandH
                            x: 16
                            text: zeile.modelData.rolle
                            color: plate.rolleHell
                            font { family: Theme.sans; pixelSize: b.rolleGr; weight: Font.Bold; letterSpacing: b.rolleGr * 0.12 }
                        }
                    }
                }
            }
        }
    }

    // ── C: Karte mit Titel ───────────────────────────────────────────────────
    Component {
        id: karte
        Auftritt {
            id: c
            readonly property string titel: Kers.settings.nameplateTitel.trim()
            readonly property real nameGr: plate.nameGr * 0.82
            readonly property real rolleGr: plate.rolleGr * 0.85
            readonly property real kopfH: titel !== "" ? 38 : 0
            readonly property real zeileH: 46
            readonly property real rolleMax: max("rolleIW")
            readonly property real nameMax: max("nameIW")
            readonly property real mitte: plate.mitRolle ? 32 : 0
            function max(eig) {
                let m = 0;
                for (let i = 0; i < rep.count; i++) {
                    const it = rep.itemAt(i);
                    if (it)
                        m = Math.max(m, it[eig]);
                }
                return m;
            }
            t: plate.anteil(0)
            ploppen: plate.ploppen
            rechts: plate.rechts
            width: Math.max(320, 32 + rolleMax + mitte + nameMax, kopfH > 0 ? titelT.implicitWidth + 32 : 0)
            height: kopfH + plate.zeilen.length * zeileH

            Rectangle {
                anchors.fill: parent
                radius: Theme.panelRadius
                color: Theme.panelBg
                border.width: 1
                border.color: Theme.panelBorder
            }
            Rectangle {                                         // Kopf mit Titel
                x: 1
                y: 1
                width: parent.width - 2
                height: c.kopfH - 1
                visible: c.kopfH > 0
                color: Theme.headerRowBg
                topLeftRadius: Math.max(0, Theme.panelRadius - 1)
                topRightRadius: Math.max(0, Theme.panelRadius - 1)
                Schrift {
                    id: titelT
                    boxH: parent.height
                    x: 15
                    text: c.titel
                    color: Theme.textMain
                    font { family: Theme.sans; pixelSize: plate.rolleGr * 0.92; weight: Font.Bold; letterSpacing: plate.rolleGr * 0.16 }
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 1
                    color: Qt.rgba(1, 1, 1, 0.10)
                }
            }
            AccentTop {                                         // der einzige farbige Strich
                anchors { left: parent.left; right: parent.right; top: parent.top }
                color: Theme.accent
                radius: Theme.panelRadius
                visible: plate.np.streifen !== false
                z: 2
            }
            Repeater {
                id: rep
                model: plate.zeilen
                Item {
                    id: zeile
                    required property var modelData
                    required property int index
                    readonly property real rolleIW: rolleT.implicitWidth
                    readonly property real nameIW: nameT.implicitWidth
                    y: c.kopfH + index * c.zeileH
                    width: c.width
                    height: c.zeileH

                    Rectangle {                                 // Trennlinie
                        width: parent.width
                        height: 1
                        visible: zeile.index > 0
                        color: Qt.rgba(0, 0, 0, 0.35)
                    }
                    Schrift {
                        id: nameT
                        boxH: c.zeileH
                        x: plate.nameZuerst ? 16 : 16 + c.rolleMax + c.mitte
                        text: zeile.modelData.name
                        color: Theme.textMain
                        font { family: Theme.display; pixelSize: c.nameGr; weight: plate.nameGewicht; letterSpacing: 0.5 }
                    }
                    Schrift {
                        id: rolleT
                        boxH: c.zeileH
                        x: plate.nameZuerst ? c.width - 16 - implicitWidth : 16
                        text: zeile.modelData.rolle
                        color: plate.rolleHell
                        font { family: Theme.sans; pixelSize: c.rolleGr; weight: Font.Bold; letterSpacing: c.rolleGr * 0.1 }
                    }
                }
            }
        }
    }
}
