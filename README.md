# KERS Subsystems

Live-Telemetrie-Overlay für **F1 26** — als Fenster über dem Spiel und als Quelle für OBS.

Das Programm hört auf den UDP-Strom des Spiels, rechnet daraus Abstände, Reifen,
Strafen und Kampfgruppen aus und zeigt sie als Bausteine an: Timing Tower,
Trackmap, Onboard, Lower-Third, Battle-Boxen, Boxenstopp-Karten, WM-Stand und
mehr. Jeder Baustein lässt sich einzeln abschalten und frei platzieren.

> Nur **F1 26** (UDP-Format „2026"). Ältere Spiele senden ein anderes Format und
> werden nicht gelesen.

**Seit 0.3.0 in C++.** Server und HUD laufen als *ein* Programm: eine einzelne
`KERS_Subsystems.exe` von rund 57 MB statt 243 MB, ohne Python, ohne Chromium,
ohne zweiten Prozess. Einstellungen, WM-Stände und Fensterlage aus 0.2.x werden
unverändert weiterbenutzt — siehe [Neu in 0.3.0](#neu-in-030).

**Neu in 0.3.5:** Das HUD sieht auf 1080p, 1440p und 4K gleich aus; *Layout
bearbeiten* zeigt jeden Baustein mit Inhalt, hat ein Raster zum Einrasten und den
Umschalter Rennen/Quali; Best Sectors ist ein eigener Baustein; der UDP-Port ist
einstellbar, und KERS gibt die Spieldaten an weitere Programme weiter; die Nameplate ist
ab dem Start an. Siehe
[Neu in 0.3.5](#neu-in-035).

**Neu in 0.3.4:** F1-TV-Design mit Zielflagge, FINAL LAP, Plätzen seit dem Start
und den besten Sektoren in der Quali; Kollisionen als Meldung; eine Nameplate, die
zeigt, wer im Stream dabei ist; die Sprint-Quali zählt als Quali; neue Regie
(`/regie`) zum freien Zusammenziehen mit Chat-Leiste und neue Einstellungen
(`/settings`) mit dem Sendebild zum Anklicken; die alten Seiten liegen unter
`/regie_old` und `/settings_old`. Siehe [Neu in 0.3.4](#neu-in-034).

**Neu in 0.3.3:** VirtualCam — ein Bild-im-Bild mit eigener 3D-Kamera, das zeigt,
was *woanders* auf der Strecke passiert. Siehe [Neu in 0.3.3](#neu-in-033).

**Neu in 0.3.2:** Monitor für das HUD im Schaltbrett auswählen. Siehe
[Neu in 0.3.2](#neu-in-032).

**Neu in 0.3.1:** Code-Schutz für fremde Geräte, Team-WM und eigene Punkte,
OBS-Steuerung in der Regie, Twitch-Chat ohne Einbettung und eigene Designs —
mit einem Nachbau der F1-TV-Grafik. Hotlap-Karten bleiben nach der Linie 5 s
stehen. Siehe [Neu in 0.3.1](#neu-in-031).

---

## So sieht es aus

![Das HUD im Rennen: Timing Tower, Trackmap, VirtualCam und Battle-Boxen](docs/screenshots/hud-rennen.png)

Das HUD im Rennen, hier unter Virtual Safety Car: Timing Tower mit Wettervorhersage,
Strafen und Plätzen seit dem Start, die Trackmap, unten links die VirtualCam, in der Mitte
die Battle-Boxen und rechts die Boxenstopp-Karten.

Im Standard-Layout liegt manches übereinander: hier die VirtualCam über der letzten
Tower-Zeile, im Bild *WM-Stand* die Wertung über den Boxenstopp-Karten. Das Layout änderst
du nach Belieben: jeden Baustein verschieben und vergrößern unter
[Layout bearbeiten](#layout--bausteine-frei-platzieren).

| Quali | Design F1 TV |
|:---:|:---:|
| ![Quali mit Hotlap-Karten, Best Sectors, Gefahrenzone und Ausscheide-Zone](docs/screenshots/hud-quali.png) | ![Das HUD im Design F1 TV: Tower, Trackmap, VirtualCam und Battle-Box](docs/screenshots/hud-f1tv.png) |
| Hotlap-Karten, Best Sectors, Gefahrenzone und die Ausscheide-Zone im Tower | Der Nachbau der F1-TV-Grafik, umschaltbar unter *Aussehen* |

| WM-Stand | Gap-Verlauf |
|:---:|:---:|
| ![Rennen mit der Fahrerwertung, wie sie stünde, wenn das Rennen jetzt endet](docs/screenshots/hud-wm-stand.png) | ![Abstand jedes Fahrers zum Führenden über das ganze Rennen](docs/screenshots/hud-chart.png) |
| Die Fahrerwertung, wie sie stünde, wenn das Rennen jetzt endet | Abstand zum Führenden über das ganze Rennen, eingeblendet aus der Regie |

| Regie im Browser | Einstellungen im Browser |
|:---:|:---:|
| ![Die Regie mit Leaderboard, Wetter, Kamera-Tipp, Battles, WM-Stand und Strecke](docs/screenshots/regie.png) | ![Die Einstellungen mit dem Sendebild zum Anklicken](docs/screenshots/einstellungen.png) |
| `/regie`: Module frei im Raster, hier Leaderboard, Wetter, Kamera-Tipp, Battles, WM-Stand und Strecke | `/settings`: das Sendebild zum Anklicken, daneben Position und Optionen des gewählten Bausteins |

<p align="center"><img src="docs/screenshots/schaltbrett.png" width="320" alt="Das Schaltbrett: Server, HUD-Fenster, OBS und Zugriff"></p>
<p align="center">Das Schaltbrett: Server, HUD an und aus, Bildschirm, Layout, OBS und Zugriff</p>

> Die HUD-Bilder zeigen das eingebaute Demo-Rennen (`KERS_Subsystems.exe --demo`), Regie und
> Schaltbrett ein Testrennen — erfundene Daten, keine Aufnahme aus dem Spiel.

---

## Schnellstart

1. Unter [Releases](https://github.com/KERSEX/KERS_Overlay/releases) die
   `KERS_Subsystems.exe` herunterladen und in einen eigenen Ordner legen.
2. Im Spiel unter **Einstellungen → Telemetrie** die UDP-Ausgabe einschalten:
   * UDP Telemetry: **On**
   * UDP Format: **2026**
   * IP: `127.0.0.1`, Port: `20777` (in KERS unter `/settings` › *UDP* änderbar)
   * Fahrer `Spielernamen: AN`
3. `KERS_Subsystems.exe` starten. Es öffnet sich das Schaltbrett *KERS Subsystems*,
   der Server läuft dabei schon mit.
4. Beim ersten Start fragt die Windows-Firewall, ob das Programm im Netzwerk
   erreichbar sein darf. Für Handy und zweiten PC (Regie, Settings) **Private
   Netzwerke** erlauben; nur am eigenen Rechner geht es auch ohne.

5. Handy, Tablet oder zweiter PC fragen beim ersten Aufruf nach einem **Code** —
   er steht im Schaltbrett unter *Zugriff*. Siehe [Zugriff](#zugriff-handy-tablet-zweiter-pc).

Beim ersten Start legt die EXE daneben einen Ordner `data\` an. Dort liegen alle
deine Daten — Einstellungen, Fensterlage, WM-Stände, Aufzeichnungen. Die EXE
selbst enthält keine persönlichen Daten.

---

## Die beiden Fenster

**Das HUD** ist ein rahmenloses Fenster, das immer über allem liegt.
Im gesperrten Zustand gehen alle Klicks hindurch — du kannst also normal spielen,
während es über dem Bild liegt. Entsperrt lässt es sich verschieben und in der
Größe ändern.

**Das Schaltbrett** ist die Steuerung: Server starten und stoppen, HUD an und aus,
sperren, auf den Bildschirm legen, Layout, OBS und Updates. Der Knopf **Log**
zeigt, was Server und HUD melden — das, was früher im Konsolenfenster des
Servers stand. Dieselben Zeilen stehen in `data\kers.log`.
Es hat außerdem ein Symbol im Infobereich der Taskleiste.

**Mehrere Monitore:** Im Schaltbrett unter *Bildschirm* den Monitor wählen — das
HUD legt sich bildschirmfüllend darauf und sperrt sich. Gleiche Modelle
unterscheidet die Lage zum Hauptbildschirm (links, rechts, oben, unten). Beim
nächsten Start erscheint es wieder dort.

---

## Bedienung im Browser

Läuft der Server, erreichst du diese Seiten unter `http://localhost:5100`
(vom Handy im selben WLAN über die IP des Rechners):

| Seite | Wofür |
|---|---|
| `/` | Das komplette Overlay als Browserquelle |
| `/regie` | Regie (neu in 0.3.4): Module frei im Raster ziehen, Chat-Leiste auf jeder Seite, je Gerät gemerkt |
| `/settings` | Einstellungen (neu in 0.3.4): das Sendebild zum Anklicken und Ziehen, Suche, geänderte Werte markiert |
| `/regie_old` | Alte Regie bis 0.3.3: Charts, WM-Stand, Battle- und Hotlap-Boxen von Hand ein- und ausblenden |
| `/settings_old` | Alte Einstellungen bis 0.3.3: Design, Branding, Farben, Deckkraft, Bausteine, Layout, WM-Punkte, OBS |

---

## Zugriff (Handy, Tablet, zweiter PC)

Ab 0.3.1 kommt nur noch **dieser PC** ohne Weiteres an die Seiten und die
Kamera-Tasten. Jedes andere Gerät sieht beim ersten Aufruf eine Anmeldeseite und
gibt dort einmal den 6-stelligen **Code** aus dem Schaltbrett ein (*Zugriff*).
Danach bleibt es freigegeben.

* **Geräte …** im Schaltbrett listet alle freigegebenen Geräte. Dort lässt sich
  jedes sperren oder entfernen; Versuche ohne Code stehen darunter, ihre IP lässt
  sich sperren. Gesperrt bleibt gesperrt — auch nach einem Neustart und auch, wenn
  der Code abgeschaltet ist. Eine offene Regie fliegt beim Sperren sofort raus.
* **Neuer Code** ändert nur den Code für neue Geräte; freigegebene bleiben drin.
* **Link für OBS / zweiten PC:** Eine OBS-Browserquelle kann keinen Code
  eintippen. Der Knopf legt ein Gerät an und gibt eine Adresse mit Schlüssel aus
  (`http://<PC>:5100/?key=…`) — die kommt als URL in die Browserquelle.
  Für einzelne Bausteine den Pfad tauschen und `?key=…` behalten. Neue Links dürfen
  **nur ansehen**: Der Schlüssel steht offen in der Adresse, und wer sie hat, soll keine
  Tasten ins Spiel schicken können. Umstellen je Gerät unter *Geräte …* („Nur ansehen“ /
  „Darf bedienen“). Links aus älteren Fassungen dürfen weiter alles, bis du sie umstellst.
* **HUD auf einem zweiten PC** (`--url`): Im Schaltbrett dort steht unter
  *Zugriff* ein Feld für den Code des Servers.
* Abschalten lässt sich der Code im Schaltbrett — dann kann jedes Gerät im Netz
  wieder alles, auch die Kamera-Tasten auslösen.

Fremde Webseiten im Browser dieses PCs kommen ebenfalls nicht mehr an den Server
(Prüfung von Herkunft und Inhaltstyp, Schutz gegen DNS-Rebinding).

---

## WM-Stand: Teams und eigene Punkte

Der WM-Stand zeigt **Fahrer**, **Teams** oder beides **im Wechsel** (alle 8 s) —
umschalten in `/settings` unter *WM-Stand* oder in der Regie unter *Einblendungen*
(*WM-Stand zeigt*).
Die Team-Wertung ist die Summe der Fahrer eines Teams.

Eigene Punkte trägst du in `/settings` für die gewählte WM-Datei ein (P1–P20);
alle Felder leer = Standard 25-18-15-12-10-8-6-4-2-1. Sie landen in der Datei
selbst, gehen beim Weitergeben also mit. Von Hand sieht das so aus:

```json
{
  "title": "Fahrerwertung",
  "points_system": { "1": 20, "2": 15, "3": 12 },
  "drivers": [ { "name": "KERS", "team": "Red Bull", "base_points": 25, "in_game_name": "KERS_EX" } ],
  "teams":   [ { "name": "Red Bull", "base_points": 40 } ],
  "teams_title": "Konstrukteure"
}
```

`teams` (optional) ersetzt die Basis-Summe eines Teams — für Ligen, in denen Fahrer
gewechselt haben. `teams_title` (optional) ist die Überschrift der Team-Ansicht.
Alte Dateien ohne diese Felder rechnen genau wie bisher.

---

## Designs

Wie das HUD und das OBS-Fenster aussehen, legt ein **Design** fest — Auswahl in
`/settings` unter *Aussehen* › *Design*. Eingebaut sind:

* **KERS** — der bisherige Look.
* **F1 TV** — Nachbau der F1-TV-Grafik: Tower mit vollen Namen, roter P1,
  „LAP 7 / 20“, gelbes Safety-Car-Banner, Hotlap-Karten mit Zielzeit unten.
  Schrift ist das freie *Titillium Web*; ein F1-Logo liefert KERS nicht mit —
  dein eigenes Logo aus den Branding-Einstellungen steht oben im Tower.
  * **Tower:** rechts immer der Reifen als rundes Symbol wie bei Pirelli —
    dunkle Scheibe, zwei Bögen in der Farbe der Mischung, in der Mitte das Alter
    in Runden. Im Rennen
    wechselt der Abstand alle 8 s zwischen Führendem und Vordermann — die
    P1-Zeile zeigt dann „Leader“ bzw. „Interval“. Lila Stoppuhr beim Fahrer mit
    der schnellsten Runde.
  * **Zielzeit wie im Fernsehen:** Wer gerade weiterkäme, fährt gegen die Pole,
    wer ausscheiden würde (oder noch keine Zeit hat), gegen die Zeit an der
    Cut-Linie, und zwar als Zwischenzeit am nächsten Sektor. Nach der Linie
    zeigt die Karte 5 s lang die Zeit (lila = Bestzeit, grün = persönliche),
    das Delta aufs Ziel und die neue Position.
  * **Kamera-Fahrer:** hellere Zeile mit weißem Strich und kleinem Pfeil im
    Tower, weißer Rahmen um seine Hotlap-Karte.
  * Battle-Boxen, Schnellste Runde, Gefahrenzone („DROP ZONE“), Meldungen der
    Rennleitung („RACE CONTROL“, Undercut als „STRATEGY“), WM-Stand (mit
    Live-Punkten und Pfeil für den Platzwechsel) und Boxenstopps („PIT STOP“
    mit Standzeit, Reifenwechsel und Ausfahrtsposition) im selben Stil.

**Eigenes Design:** in `/settings` ein Design *Als eigenes Design kopieren*. Der
Ordner liegt dann unter `data\designs\<Name>` — mit `design.json` (Farben,
Deckkraft, Ecken, Schriften), einem Ordner `fonts\` für eigene Schriften und der
kompletten Szene unter `qml\`. Jede Datei dort ersetzt die eingebaute. Nach einer
Änderung im Schaltbrett **Neu laden**. Alles Weitere steht in der `README.txt` im
Ordner.

Die Browserquelle übernimmt von einem Design nur die Farben.

> ⚠ Ein Design enthält QML, also Programmcode. Installiere nur Designs von Leuten,
> denen du vertraust.

---

## Layout — Bausteine frei platzieren

Seit 0.2.0 bestimmst du selbst, wo jeder der 16 Bausteine sitzt.

**Mit der Maus:** im Schaltbrett auf **Layout bearbeiten**. Das HUD entsperrt sich
dabei selbst, alle Bausteine bekommen einen Rahmen mit Namen, und du ziehst sie an
ihren Platz. An den Ecken ziehst du sie größer und kleiner. Die Vorschau zeigt jeden
Baustein mit Inhalt, auch was sonst nur kurz kommt (Meldung, Fastest Lap, Startampel,
Lower-Third, Onboard, Pit-Projektion, Boxenstopp-Karte, Nameplate).

In der Leiste in der Bildmitte wählst du **Rennen** oder **Quali** (Battle-Boxen gibt
es nur im einen, Hotlap-Boxen und Gefahrenzone nur im anderen) und schaltest das
**Raster** an und aus. Mit Raster rasten die Bausteine ein: Abstände zum Rand in
20er-Schritten, mittige Bausteine genau in der Mitte, Größen in 5-%-Schritten. Mit
gedrückter **Alt**-Taste ziehst du frei. Liegt ein Baustein unter einem anderen
(eingebaut das Onboard unter der VirtualCam), holt ihn das Drüberfahren nach vorn,
und beim Anfassen gewinnt immer der kleinere. Ein Baustein, der in `/settings` aus
ist, bekommt einen beschrifteten Platzhalter, damit er trotzdem greifbar ist.
Beendet wird mit **Fertig** in der Leiste oder mit **Esc** — nicht im Schaltbrett,
denn das liegt währenddessen unter der bildschirmgroßen Klickfläche des HUD.

**Auf den Pixel genau:** in `/settings` unter *Sendebild* gibt es zu jedem Baustein
Ankerpunkt, Versatz, Ebene und Größe.

**Was liegt vorn:** im Sendebild beim gewählten Baustein unter *Ebene* mit
*nach vorne* und *nach hinten*. Das ändert wirklich nur die Ebene: ein
Baustein, der noch auf *Standard* steht, behält seinen eingebauten Platz und
rechnet weiter mit (der Tower folgt der Strafen-Seite, die Trackmap ihrer
Position, die Pit-Projektion weicht dem Onboard aus).

**Mehrere Anordnungen:** im Reiter *Presets* unter **Eigene Layouts** sicherst du die aktuelle
Anordnung unter einem Namen und holst sie mit einem Klick zurück — z.B. eine fürs
Rennen und eine für die Quali. Gesichert wird nur das Layout: Ankerpunkt, Versatz,
Ebene und Größe je Baustein. Farben, Deckkraft und Schalter bleiben unberührt,
dafür sind die *Presets* daneben da. Die Layouts liegen auf dem Server
(`data\layouts.json`), sind also auch vom Handy aus da.

**Zurück auf Anfang:** der Knopf **Standard Layout** neben *Layout bearbeiten*
stellt alle Bausteine wieder an ihren eingebauten Platz. Das betrifft nur die
Positionen — Branding, Farben und der Rest bleiben. Einen einzelnen Baustein
setzt im Sendebild *Position auf Standard* zurück (Anker, Versatz, Größe und Ebene).

Ein Baustein hängt dabei nicht an festen Koordinaten, sondern an einem von neun
Ankerpunkten plus Versatz; beim Ziehen nimmt er den, dem er am nächsten liegt.
Gerechnet wird auf einer Bühne von 1440 Einheiten Höhe, die aufs Fenster skaliert
wird (ab 0.3.5) — das HUD in 2560×1440 und OBS in 1920×1080 zeigen dasselbe Bild.
Der Ankerpunkt zählt, wenn ein Fenster ein anderes Seitenverhältnis hat (21:9): was
du unten rechts platzierst, bleibt unten rechts.

---

## OBS

Zwei Wege:

* **Fensteraufnahme.** Im Schaltbrett *Eigenes OBS-Fenster* einschalten: KERS öffnet ein
  zweites, undurchsichtiges Fenster „KERS OBS“ in der Größe unter *Canvas* (Vorgabe
  1920×1080), das du in OBS als Fensteraufnahme holst. Das HUD-Fenster selbst geht auch
  (*HUD-Fenster für OBS auffindbar machen*, ab 0.3.4 ab Werk an), friert in der
  Fensteraufnahme aber gern auf einem Standbild ein.
* **Browserquelle.** `http://localhost:5100/` mit transparentem Hintergrund, oder
  einzelne Bausteine über `/part/<name>`.

**OBS aus der Regie steuern (ab 0.3.1).** In OBS unter *Werkzeuge →
WebSocket-Server-Einstellungen* den Server einschalten, dann in `/settings` im Reiter
*OBS* **Verbinden** an (Adresse/Passwort nur nötig, wenn OBS auf einem
anderen PC läuft bzw. eins verlangt). In der Regie gibt es dafür eigene Module
(Reiter *Sendung*, weitere über *Modul hinzufügen*): Szenen umschalten, Quellen
ein- und ausblenden, Audio, Übergänge, Stream und Aufnahme starten, Statistik —
und als *OBS-Dock* deine eigenen Browser-Docks aus OBS (Twitch-Chats laufen dabei
über den Direkt-Chat). Das OBS-Passwort bleibt verschlüsselt auf dem PC mit KERS.

**Twitch-Chat in der Regie** (Chat-Leiste rechts): Vorgabe ist **Direkt** — KERS
liest den Chat selbst (nur lesen). Das klappt auch in LibreWolf und anderen
Browsern, die die Twitch-Einbettung sperren. Der Knopf im Kopf der Leiste schaltet
auf die Einbettung, dort kannst du mitschreiben.

Das eigene OBS-Fenster hat einen einfarbigen Hintergrund, den du in OBS per
Farbschlüssel wegfilterst — die Farbe wählst du im Schaltbrett unter
*Schlüsselfarbe* (Magenta empfohlen, weil die Farbe in einem Formel-1-Overlay nicht
vorkommt). Das HUD-Fenster selbst bleibt durchsichtig; einfarbig wird es nur noch mit
der Startoption `--chroma` (ab 0.3.5 kein Schalter mehr).

---

## UDP: Empfang und Weiterleiten

KERS hört über einen UDP-Port auf das Spiel, Vorgabe **20777** (im Spiel unter
*Einstellungen → Telemetrie* derselbe Port). Umstellen lässt er sich in `/settings` unter
**UDP** oder in der Regie mit dem Modul **UDP-Empfang** (ab 0.3.5), ohne Neustart.

Sollen weitere Programme die Spieldaten bekommen, etwa NXT Client oder SimHub, gibt KERS
sie weiter: mit **+** eine Weiterleitung anlegen, den Port des anderen Programms eintragen
und wählen

* **PC**: an Programme auf diesem PC (127.0.0.1),
* **Netzwerk**: an alle Geräte im Heimnetz, auch an diesen PC. Gesendet wird als Broadcast
  in das Netz, über das der PC ins Internet geht; VPNs wie Radmin oder Hamachi bleiben
  außen vor. Das sind rund 3 MBit/s, im WLAN spürbar.

Jedes andere Programm braucht einen eigenen Port, denn den Empfangs-Port belegt KERS
allein. Die Pakete gehen unverändert weiter, so wie das Spiel sie schickt. Gespeichert
wird in `data\udp.json`; `--udp-port N` beim Start gilt nur für diesen Lauf.

---

## Strecke einmessen

Die VirtualCam zeichnet die Strecke als Asphaltband. Ohne Messung liegt es 12 m breit um die
gelernte Linie, und die ist die Ideallinie des Führenden, nicht die Streckenmitte: In Kurven
reicht das Band dann ins Gras, außen fehlt Asphalt, und Autos auf einer anderen Linie fahren
daneben. Das Spiel schickt keine Streckenränder mit, deshalb misst man sie einmal ein.

In `/settings` › *Strecken* › **Strecke einmessen**, für die gerade gefahrene Strecke:

1. **Linker Rand:** an den linken Rand fahren, *Messen* drücken und eine volle Runde ganz links
   auf der weißen Linie fahren.
2. **Rechter Rand:** dasselbe ganz rechts.
3. **Boxengasse:** *Messen*, dann von der Strecke einmal durch die Box und wieder raus. Ohne
   diesen Schritt lernt KERS die Boxengasse beim ersten Boxenstopp irgendeines Autos selbst.

Gemessen wird das eigene Auto, als Zuschauer geht es nicht; am besten allein im Training. Tempo
ist egal, Track Limits zählen hier nicht. In der Box oder nach einem Rückspulen beginnt die
Runde neu, und jeder Schritt lässt sich wiederholen. Die Strecke muss vorher gelernt sein
(eine normale Runde).

Die Ränder liegen mit der Strecke in `data\tracks.json`, die Liste *Gelernte Strecken* zeigt
„Ränder gemessen“. Danach liegt der Asphalt in der VirtualCam zwischen den Rändern, und
Randlinien und Randsteine sitzen am echten Rand.

---

## Selbst-Update

Beim Start sieht das Programm still nach, ob es eine neuere Fassung gibt, und
meldet sich mit einem Knopf. Der Download wird gegen Größe und SHA-256 geprüft,
bevor er die laufende Datei ersetzt; die alte bleibt als Rückfallebene liegen,
bis die neue einmal gestartet ist. Du kannst im Schaltbrett auch gezielt eine
andere Fassung wählen — auch zurück auf eine Python-Fassung 0.2.x.

Von 0.2.6 kommt man ganz normal über den Update-Knopf auf 0.3.0. Die C++-Fassung
räumt beim ersten Start die alte 243-MB-Datei (`KERS_Subsystems.exe.bak`) weg.
Der Server der alten Fassung (`data\main.exe` mit seinem Konsolenfenster) läuft
nach dem Tausch noch weiter — 0.3.0 beendet ihn vor dem eigenen Serverstart von
selbst, aber nur genau diesen aus dem eigenen Ordner.

---

## Neu in 0.3.5

* **Gleiches Bild auf jeder Auflösung:** Das HUD rechnet auf einer Bühne von 1440
  Einheiten Höhe und skaliert sie aufs Fenster — 1080p, 1440p und 4K sehen gleich aus,
  Maßstab ist 1440p. Vorher war auf 1080p alles ein Drittel größer, und die vier
  Battle-Boxen liefen in VirtualCam und WM-Stand. Auf 1080p sind die Bausteine deshalb
  jetzt ein Viertel kleiner; eigene Layouts schrumpfen gleichmäßig mit. Das Sendebild in
  `/settings` rechnet in denselben Maßen (2560×1440). Bei 4K mit 100 % Windows-Skalierung
  werden Logos, Streckenkarte und VirtualCam etwas weicher, mit 150 % ist alles scharf.
* **Layout bearbeiten:**
  * Die Vorschau zeigt jeden Baustein mit Inhalt, auch was sonst nur bei einem Ereignis
    kommt: Meldung, Fastest Lap, Startampel, Lower-Third, Onboard, Pit-Projektion,
    Boxenstopp-Karte und Nameplate (ohne eigene Zeilen ein Beispiel).
  * Raster mit Einrasten: Abstände zum Rand in 20er-Schritten, mittige Bausteine genau
    in der Mitte, Größen in 5-%-Schritten. Mit Alt frei, in der Leiste abschaltbar.
  * Umschalter **Rennen | Quali** mit stehender Vorschau: vier volle Battle-Boxen im
    Rennen, vier Hotlap-Boxen und die Gefahrenzone in der Quali. Teile der anderen Phase
    sind nicht greifbar (vorher fing die leere Gefahrenzone Klicks auf die Battle-Boxen).
  * Liegt ein Baustein unter einem anderen (eingebaut: Onboard unter der VirtualCam,
    Boxenstopp-Karten unter dem WM-Stand), holt ihn das Drüberfahren nach vorn, und beim
    Anfassen gewinnt der kleinere.
  * Die Leiste mit **Fertig** sitzt in der Bildmitte statt oben auf der Meldung.
* **Best Sectors als eigener Baustein:** In der Quali stehen die besten Sektoren mit
  Fahrer und die theoretische Bestzeit in einem eigenen Kasten, ab Werk rechts in der
  Mitte, in jedem Design. Bis 0.3.4 hingen sie unten am F1-TV-Tower. Abschaltbar in
  `/settings` unter *Sendebild › Best Sectors*.
* **Nameplate ab dem Start an:** Der Regie-Schalter steht nach jedem Start auf an (wie
  Battles und Hotlap), im Banner-Modus kommt sie gleich beim Start. Vorher war er nach
  jedem Neustart aus, und „dauerhaft“ sah kaputt aus.
* **Schaltbrett aufgeräumt:** X, Y, Breite und Höhe des HUD-Fensters stehen in einer
  Zeile. Der Hinweistext im OBS-Kasten und der Schalter „HUD-Fenster einfarbig“ sind
  weg (auch im Tray-Menü); die Schlüsselfarbe gilt fürs OBS-Fenster.
* **UDP einstellbar und weiterleiten:** Den Empfangs-Port stellst du in `/settings` unter
  *UDP* oder im Regie-Modul *UDP-Empfang* um, ohne Neustart. Mit **+** gehen die
  Spieldaten an weitere Programme, je mit Schalter *PC* oder *Netzwerk* und Port. Siehe
  [UDP: Empfang und Weiterleiten](#udp-empfang-und-weiterleiten).
* **Liga-Logos:** `GFL.png` und `WTV.png` sind jetzt die zugeschnittenen Fassungen,
  `GFL Cut.png` und `WTV Cut.png` gibt es nicht mehr. Wer eins davon im Tower hatte,
  bekommt von selbst das neue.
* **Korrektur:** Die Startampel leuchtete nie — die Lampen blieben dunkel bis „LIGHTS OUT“.

## Neu in 0.3.4

* **Rennende im F1-TV-Tower:** In der letzten Runde steht „FINAL LAP“ statt der
  Rundenzahl; sobald der Führende im Ziel ist, steht die Zielflagge links und rechts
  von „LAP 5 / 5“, und die Zeile jedes Fahrers im Ziel wird kariert hinterlegt.
* **FINAL LAP als Meldung:** einmal im Banner der Rennleitung, wenn der Führende in
  die letzte Runde geht (in allen Designs und im Browser).
* **Plätze seit dem Start im F1-TV-Tower:** nach Runde 1 und dann alle 3 Runden für
  10 s ▲/▼ statt der Abstände — wie der Comeback-Badge und mit ihm abschaltbar.
* **Kollisionen als Meldung:** „A / B: Kollision“, jede, die das Spiel meldet.
* **Quali im F1-TV-Tower:** unten die besten Sektoren mit Fahrer und die theoretische
  Bestzeit daraus. Es zählen nur gültige Sektoren (Track Limits zählen nicht).
* **Pit-Projektion im F1-TV-Stil** (wie bisher nur bei beschädigtem Kamera-Auto).
* **Trackmap in der Quali:** Wird die Runde des Kamera-Fahrers ungültig, läuft von
  seiner Stelle aus Rot in Fahrtrichtung einmal um die Strecke; sie bleibt rot, bis
  die Runde vorbei ist (nur im HUD).
* **Wiederholungen in der VirtualCam mit Wischer:** zwei schräge dunkle Bänder ziehen übers
  Bild, halten kurz mit „REPLAY“ und ziehen ab; am Ende der Wiederholung dasselbe ohne Schrift.
* **Korrekturen:** Ein S3 aus einer ungültigen Quali-Runde wird nicht mehr lila; die
  Wettervorhersage liest alle 64 Einträge (vorher 56, bei langen Wochenenden fehlte das Rennen).
  Kurz nach dem Rennende sprang der Kopf auf „LAP – / 5“ und Zielflagge, Meldungen und
  Ergebnis waren weg (ein Spiel-Paket ohne Session galt als neue Session). Nach der
  Zielflagge zeigen die Battle-Boxen keine Kämpfe mehr zwischen Fahrern im Ziel.
  Ein Baustein, den du im HUD (*Layout bearbeiten*) oder im Sendebild etwa ganz nach oben
  rechts ziehst, hängt jetzt auch am Ankerpunkt oben rechts. Vorher behielt er seinen alten
  Anker und saß in einem anders großen Fenster woanders (HUD meist 2560×1440, Sendebild und
  OBS 1920×1080), zum Beispiel rechts in der Mitte. Schon so verschobene Bausteine richten
  sich beim nächsten Ziehen.
* **HUD-Fenster ab Werk für OBS auffindbar** (dafür steht es in der Taskleiste).
  Eine schon gespeicherte Einstellung bleibt, wie sie ist.
* **Neue Regie `/regie`** im Look des F1-TV-Designs (Titillium Web, schräge Platten).
  Ab Werk zwei Reiter mit Modulen im Raster: *Infos* (Leaderboard, Rennleitung, Notizen, Wetter,
  Einblendungen, VirtualCam, WM-Stand der Teams und der Fahrer, Kamera-Tipp, Battles, Strecke)
  und *Sendung* (OBS-Quellen, -Audio, -Szenen, Stream & Aufnahme, OBS-Dock, -Statistik,
  Einblendungen, Datenlage). Mit *Anpassen* ziehst du Module an ihrer Kopfleiste, die Ecke
  ändert die Größe, *Modul hinzufügen* öffnet den Katalog; Reiter lassen sich umbenennen,
  umstellen und anlegen, *Auf Standard* holt die Anordnung ab Werk zurück. Die Seite füllt das Fenster
  und merkt sich auf jedem Gerät ihre Anordnung (breit, mittel, Handy getrennt); über
  *Teilen* lässt sie sich per Code übertragen. 23 Module: Leaderboard, Kamera-Tipp,
  „Läuft gerade auf …“, Strecke, Battles, Kamerawahl, Einblendungen, VirtualCam, Mitschnitt,
  Session, Pace, Rennleitung, WM-Stand, Wetter, Datenlage, je eins für OBS-Szenen,
  -Quellen, -Audio, -Übergänge, Stream & Aufnahme, -Statistik und eigene OBS-Docks, Notizen.
  * **Leaderboard:** je Fahrer Abstände, Reifen mit Alter, Stopps, Strafen, ERS in Prozent
    (blau = MOM aktiv), in Rennen und Quali die letzte Runde (grün = eigene Bestzeit, lila =
    schnellste) und die eigene Bestzeit (lila = schnellste der Session) und Flügelschaden ab
    15 % als kleines Auto (Frontflügel links/rechts, Heckflügel) mit der Prozentzahl des
    schwersten Teils; blinkt ab der Schwelle aus den Einstellungen. Am Handy bleibt es kompakt
    (ohne ERS und Rundenzeiten).
  * **„Läuft gerade auf …“:** In der Quali, wo die laufende Runde landen würde. Im Rennen, wer
    gerade auf die schnellste Runde (FL) oder die eigene Bestzeit (PB) zufährt, mit Abstand zur
    schnellsten Runde; braucht je Fahrer eine volle Runde, während die Regie offen ist.
  * **Chat-Leiste:** Twitch-Chat (lesen oder mitschreiben) und auf Wunsch der Stream als
    Leiste rechts, am Handy als Blatt unten. Sie klappt überall ein und aus, der Zustand gilt für
    alle Reiter und merkt sich Breite und Kanal; eingeklappt zählt sie ungelesene Nachrichten.
  * Neu gegenüber der alten Regie: Kamera per Tipp auch auf Kamera-Tipps, Battles, Autos auf der Karte
    und im Raster *Kamerawahl*; Spieldaten mitschneiden; Streifen unter dem Kopf in der Farbe der
    Flagge (grün, gelb, kariert); am Handy wird das Leaderboard von selbst kompakt.

  Die alte Regie bleibt unter `/regie_old` erreichbar.
* **Neue Einstellungen `/settings`** in derselben Formensprache wie `/regie` (Reiter oben,
  Kacheln mit Kopfleiste). Das Sendebild ist eine Skizze: ein Teil anklicken (oder in der
  Reihe darunter wählen), schalten oder verschieben; daneben stehen seine Position (Anker,
  Abstand, Größe, Ebene *nach vorne*/*nach hinten*) und seine Optionen. Rennen und Quali
  umschaltbar.
  Weitere Reiter: Presets (auch die eigenen Layouts), Aussehen (wirkt sofort im HUD), WM-Stand, Kamera-Tasten, OBS, Strecken und
  System; jeder Reiter zeigt, wie viele Werte vom Standard abweichen.
  Durchsuchbar; was vom Standard abweicht, ist markiert und einzeln zurücksetzbar, *Nur
  geänderte* zeigt genau diese Werte. Die Skizze nutzt ungefähre Größen, exakt ist das Ziehen im
  HUD selbst (*Layout bearbeiten*). Die alten Einstellungen bleiben unter `/settings_old` erreichbar.
  Zwischen alter und neuer Fassung wechselt ein kleiner Knopf oben auf jeder Seite.
* **Nameplate:** zeigt, wer im Stream dabei ist, etwa „Streamer WHO_KERS“ und „Kommentator DISSI“,
  beliebig viele Zeilen. Drei Stile: *Balken* (schräg, Rolle auf heller Fläche, Name groß),
  *Bauchbinde* (Name auf hellem Balken, Rolle im dunklen Band) und *Karte* (Titel wie „LIVE
  COMMENTARY“, darunter eine Zeile je Person). Ohne Farben; nur die Karte trägt im KERS-Design
  oben den Akzentstreifen. Anzeige *dauerhaft* oder *als Banner*: Der Banner kommt beim Einschalten
  in der Regie (*Einblendungen*), bleibt die eingestellte Zeit (3–60 s) und kommt alle N Minuten
  wieder (0 = nur einmal); er fährt aus oder ploppt auf. Alles in `/settings` unter *Sendebild* ›
  *Nameplate*, auch *Reihenfolge* (Rolle oder Name zuerst). Schrift und Flächen kommen vom Design,
  eigene Designs stellen Größen über `extra.nameplate` ein (siehe `designs\README.txt`).
  Verschieben und vergrößern wie jeden Baustein (Standardplatz rechts unter der Trackmap). Nur im
  HUD, nicht in der Browserquelle.
* **Sprint-Quali** (Session 10–14) zählt als Quali statt als Rennen: Quali-Tower und
  -Spalten, Kopf *SQ1*/*SQ2*/*SQ3*, Ausscheide-Zone und Gefahrenzone wie in Q1/Q2.

---

## Neu in 0.3.3

* **VirtualCam (Bild-im-Bild):** ein kleines Fenster im HUD und im OBS-Fenster
  mit einer eigenen 3D-Ansicht der Strecke — Autos in Teamfarben, Strecke mit
  Höhenprofil, Namensschilder. Oben steht, was man sieht: `FIGHT FOR P6`,
  `OVERTAKE FOR P3 · NAME`, `PIT STOP · NAME`, `HOT LAP · NAME`, `LEADER · NAME`
  oder `P5 · NAME`, rechts `VIRTUAL CAM` (welche Kamera läuft, steht nicht da).
  Namensschilder dicht fahrender Autos rücken übereinander statt sich zu verdecken.
* **Kameras:** Vogel (fast senkrecht von oben, Fahrtrichtung oben), Verfolger
  (schräg von hinten oben), Heli (hoch, seitlich, Teleobjektiv), Onboard
  (T-Kamera über dem Helm: Halo, Lenkrad, Vorderreifen), Heck (Blick zurück über
  den Heckflügel) und feste TV-Kameras: eine an jeder Kurve (außen am Scheitel,
  Schikanen teilen sich eine), auf langen Geraden alle 500 m eine. Eine
  TV-Kamera steht 20 m über dem höchsten Punkt im Umkreis von 250 m, schaut also
  nie von unten auf die Strecke. Sie filmt ein Auto, das auf sie zufährt, ab
  250 m Abstand; ist vorn keine so nah, filmt die gerade passierte hinterher.
  Die Autos neigen sich mit dem Höhenprofil.
* **Strecke:** steht auf dunklem Gelände (Rand neben dem Band, darunter eine
  Wand bis zum Boden), damit höher gelegene Stücke nicht als Band in der Luft
  schweben. Dazu rot-weiße Randsteine in den Kurven (innen die ganze Kurve,
  außen am Ausgang) und die **Boxengasse**. Die lernt der Server bei der ersten
  Durchfahrt eines Autos (Boxenstopp, Durchfahrtsstrafe — wer in der Garage
  startet, zählt nicht) samt Ein- und Ausfahrtsstraße, also von da, wo das Auto
  die Strecke verlässt, bis es wieder drauf ist; der Schlenker in die Box beim
  Stopp fällt heraus. Wer dabei ausscheidet, zählt nicht (der fährt in seine
  Garage). Gespeichert wird sie mit der Strecke in `data\tracks.json`.
  Eine Boxengasse aus einer früheren Testfassung wird verworfen und beim
  nächsten Boxenstopp neu gelernt.
  Sie steht auch auf der Trackmap (HUD und Browserquelle); Autos in der Box
  stehen dann halb durchsichtig darauf, statt zu verschwinden.
* **Autos nach den 2026er Regeln:** 3,4 m Radstand, 1,9 m breit, rund 5,3 m
  lang; glatte Nase, Seitenkästen mit hohem Einlass, die nach hinten abfallen,
  Airbox über dem Helm, Frontflügel mit drei Elementen, Leitbleche vor den
  Seitenkästen, Heckflügel ohne Beam-Wing mit roten Lichtern an den Endplatten,
  großer Diffusor, Räder ohne Abdeckungen, Querlenker, Halo, Spiegel.
* **Auto-Kamera nach Lage:** vor und in einer Kurve die TV-Kamera dort, auf der
  Geraden im Wechsel Heli, Verfolger und TV — im engen Kampf (< 0,5 s) auch die
  Onboard des Angreifers und die Heckkamera des Vorderen. Eine Einstellung läuft
  4 bis 10 s; ein Überholmanöver wird nicht zerschnitten.
* **Im Kampf ist die Kamera auf dem Angreifer:** beim Zweiten der Gruppe — bei
  P2 gegen P3 also auf P3, bei P1 bis P3 auf P2 (nicht auf dem Führenden). Im Bild
  sind seine direkten Gegner davor und dahinter (bis 70 m weit). Onboard sitzt
  bei ihm, solange einer vor ihm fährt; die Heckkamera bei ihm, solange einer
  hinter ihm fährt (sonst beim Vorderen). Beim Überholen ist sie auf dem, der
  überholt.
* **Auto-Regie:** sucht selbst Kämpfe (< 1 s), frische Überholmanöver,
  Boxenstopps, den Führenden und in der Quali die schnellen Runden — nach
  **Wichtigkeit**: je weiter vorn, je enger und je mehr der Abstand gerade
  schrumpft, desto lieber (ein Kampf um P3 schlägt einen gleich engen um P15).
  Sie zeigt **nie ein Auto, das gerade im Spielbild ist** — nicht das
  Kamera-Auto und nichts in einer Zone darum. Wie groß die ist, hängt an der
  Kamera im Spiel (Einstellungen › *VirtualCam* › *Spielkamera im Stream*):
  *TV-Kameras* 120 m vor und hinter dem Auto (Vorgabe), *Verfolger/Heli* 120 m
  vor und 30 m hinter, *Onboard/Cockpit* 100 m vor und 15 m hinter (Spiegel);
  dazu jeweils Luftlinie 60/40/25 m. Wer einmal gesperrt war, ist erst ein
  Drittel weiter wieder frei. Das Spiel meldet seine Kamera nicht, deshalb die
  Einstellung. *Ignorieren* sperrt nichts: Dann darf das Bild-im-Bild alles
  zeigen, auch das Kamera-Auto, und wiederholt auch, was im Spielbild war. Unter Safety
  Car, VSC und in der Einführungsrunde gibt es keine Kämpfe. Ist das Kamera-Auto
  unbekannt oder alles in der Nähe, blendet sich das Bild-im-Bild aus.
* **Startrunde:** In Runde 1 ist der Streamer ohnehin vorn — die Auto-Regie
  schaut dann nur ins Feld ab P10 (Kämpfe, Überholmanöver, Fahrer). Ist dort
  keiner frei (Kamera im Spiel im Mittelfeld), nimmt sie doch das ganze Feld.
* **Im F1-TV-Design** sieht die VirtualCam aus wie die Battle-Boxen: Kopf mit
  rotem Akzent und mittiger Unterschrift („BATTLE FOR P1“), Schilder wie
  Tower-Zeilen mit Platz (P1 rot), Teamfarbe, Teamlogo und Namen.
* **Runde 1 an Strecken, deren Startlinie hinter der Ziellinie liegt** (Spa:
  rund 400 m): Dort meldet das Spiel bis zur Startlinie die volle Streckenlänge
  als Rundenmeter. Die VirtualCam nimmt dann die Lage auf der Strecke — sonst
  stünden die Autos unter dem Band, und das Tempo gälte als Unfall.
* **Wiederholungen** (`REPLAY` oben links): Überholmanöver (höchstens eins je
  30 s, das um den besseren Platz), **Unfälle und Dreher** (an der Stelle sonst
  schnell, plötzlich fast stehend) und **Ausfälle auf der Strecke** (DNF, nicht
  in der Boxengasse) laufen ein paar Sekunden später noch einmal — mit dem
  ganzen Feld von damals, aus der TV-Kamera am Ort oder dem Heli. Wiederholt
  wird nur, was das Spielbild in dem Moment nicht gezeigt hat. Wählt die Regie
  einen Fahrer, gibt es keine Wiederholungen. Ein Unfall kommt rund 10 s später:
  Fährt das Auto bis dahin in die Box, hat es nur für die Boxeneinfahrt gebremst
  (Spa: Einfahrtsstraße vor der Bus-Stop-Schikane) — dann keine Wiederholung.
* **Nach der Zielflagge** fahren die Autos nur noch aus (Plätze und Abstände
  stehen still): keine Kämpfe, Überholmanöver, Unfälle oder Ausfälle mehr für
  sie — auch nicht, wenn ein Spieler danach das Spiel verlässt.
* **Steuerung in der Regie**, Karte *VirtualCam*: an/aus, Kamera (Auto,
  Vogel, Heli, Verfolger, Onboard, Heck, TV) und Ziel (Auto-Regie oder ein
  bestimmter Fahrer — der darf dann auch im Spielbild sein). *Alles ausblenden*
  schaltet das Bild-im-Bild mit aus.
* **Flüssig:** gerechnet wird im Bildtakt des Monitors, und die Autos fahren
  zwischen zwei Datenpaketen gleichmäßig weiter (Zwischenbilder, dafür zeigt das
  Bild-im-Bild rund 50–80 ms später). Die **Bildrate** in den Einstellungen
  (*VirtualCam*) steht auf *Bildschirm*; 20 bis 120 begrenzen nach oben und sparen
  Grafiklast — das HUD zeichnet dann seltener neu.
* **Platz:** unten links; verschieben und skalieren wie jeder
  andere Baustein über *Layout bearbeiten*.
* Der Server liest dafür aus dem Motion-Paket jetzt auch Höhe und Fahrtrichtung
  (`pos_y`, `heading` je Fahrer in `/api/live`), Positionen auf den Zentimeter
  und wann das Paket kam (`session.motion_t`).
* **Eigene Logos:** einfach in `data\logos` neben der EXE legen — KERS legt den
  Ordner beim Start samt kurzer Anleitung an. Sie stehen in den Einstellungen
  unter *Branding › Logo im Tower* neben den mitgelieferten; *Logos-Ordner
  öffnen* springt direkt hin. Heißt eine Datei wie ein mitgeliefertes Logo, gilt
  die eigene. Läuft das HUD auf einem zweiten PC, braucht es die Datei dort auch.
* **F1-TV-Design:** Der Abstandsbalken in den Battle-Boxen sitzt jetzt zwischen
  dem Fahrer und seinem Vordermann (wie im KERS-Design), nicht mehr unter der
  letzten Zeile.

---

## Neu in 0.3.2

* **Monitor wählen:** Bei mehreren Bildschirmen legt die Auswahl *Bildschirm* im
  Schaltbrett das HUD direkt auf den gewünschten Monitor — siehe
  [Die beiden Fenster](#die-beiden-fenster).
* Die sechs Liga-Logos `GFL_*.png` sind nicht mehr eingebaut; die EXE ist dadurch
  rund 1,7 MB kleiner. (`GFL.png` und `GFL Cut.png` bleiben.)

---

## Neu in 0.3.1

* **Zugriff mit Code** für alle Geräte außer diesem PC, Geräte- und IP-Sperren,
  Link mit Schlüssel für OBS auf einem zweiten PC — siehe [Zugriff](#zugriff-handy-tablet-zweiter-pc).
* **Team-WM und eigene Punkte** pro WM-Datei — siehe [WM-Stand](#wm-stand-teams-und-eigene-punkte).
* **OBS-Steuerung in der Regie** mit wählbaren Docks, **Twitch-Chat direkt**
  (auch in LibreWolf) — siehe [OBS](#obs).
* **Designs** und der **F1-TV-Nachbau**: volle Namen, Reifen mit Alter,
  Intervall und Abstand zum Führenden im Wechsel, Zielzeit wie im Fernsehen (Pole
  bzw. Cut-Linie, als Zwischenzeit), Markierung des Kamera-Fahrers; Battles,
  Schnellste Runde, Gefahrenzone, Meldungen, WM-Stand und Boxenstopps im
  F1-TV-Stil — siehe [Designs](#designs).
* **Hotlap-Karten bleiben stehen:** Nach der Linie steht die gefahrene Zeit 5 s
  lang da, auch wenn der Fahrer gleich die nächste schnelle Runde anhängt. Bisher
  sprang die Karte dann sofort auf 0:00. Eine abgebrochene Runde verschwindet
  dagegen sofort; bisher stand dort 4 s lang die vorige Runde als „fertig“.
* **Gefahrenzone über den Hotlap-Karten** statt mitten auf ihnen.
* **Kein erfundener S3 mehr:** Solange ein Auto in Sektor 3 war, wurde aus der
  vorigen Runde ein S3 „gerechnet“ und konnte als lila Bestsektor hängen bleiben.
  Behoben im HUD und in der Browserquelle.
* Der Server liefert pro Fahrer zusätzlich `best_lap_sectors` (die Sektoren genau
  der Bestrunde).
* **Updates nur noch mit Prüfsumme:** liefert GitHub für eine Fassung keine
  SHA-256, wird sie nicht installiert.
* `/test` und `/opti` sind nur noch auf diesem PC erreichbar; `/api/track/relearn`
  geht nur noch per POST.

---

## Neu in 0.3.0

* **Ein Programm statt zwei.** Der Server läuft im selben Prozess wie das HUD.
  Das HUD bekommt seine Daten direkt, Browser, Handy und OBS weiter über
  `http://<PC>:5100`. Ein eigenes Konsolenfenster gibt es nicht mehr, dafür das
  Log im Schaltbrett.
* **Der Server startet mit.** Abschalten lässt sich das in `data\hud_state.json`
  mit `"server_autostart": false` oder beim Start mit `--no-server`. Die Knöpfe
  *Start Server* und *Stop Server* bleiben.
* **Kein Browser geht mehr von selbst auf.** Regie und Settings öffnest du über die
  Knöpfe im Schaltbrett.
* **Die Renderer-Auswahl ist weg.** Das HUD ist nur noch die QML-Szene; die alten
  HTML-Seiten gibt es weiter als Browserquelle.
* **Trackmap nach Session-Wechsel.** Bisher war die Karte einer bekannten Strecke
  nach dem Wechsel von der Quali ins Rennen leer, bis man die Strecke wechselte.
  Jetzt bleibt sie stehen.
* **Eine Quelle auf dem UDP-Port.** Der Server belegt Port 20777 exklusiv. Läuft
  noch ein zweiter Server (z.B. die alte Python-Fassung), meldet das Schaltbrett
  „Port belegt", statt dass sich zwei Programme die Pakete teilen.

---

## Aus dem Quelltext bauen

C++20 mit Qt 6.11, statisch gelinkt — das Ergebnis ist eine einzelne EXE ohne DLLs.
Das Werkzeug liegt portabel unter `D:\Tools` und `D:\Qt`, installiert wird nichts:

| Was | Wo |
|---|---|
| LLVM-MinGW (clang, lld) | `D:\Tools\llvm-mingw` |
| CMake, Ninja | `D:\Tools\cmake`, `D:\Tools\ninja` |
| Qt 6.11.2 statisch (qtbase, qtshadertools, qtdeclarative, qtwebsockets) | `D:\Qt\6.11.2-static` |

Das statische Qt baut `tools\build_qt_static.cmd` einmalig aus den Quellen
(rund 15 Minuten; einzelne Module mit `base`, `shader`, `decl`, `ws`). Danach:

```bat
packaging\build.bat
```

Ergebnis: `build\KERS_Subsystems.exe`. Die Tests laufen mit

```bat
packaging\env.bat
ctest --test-dir build --output-on-failure
```

Für eine Veröffentlichung legt `packaging\release.bat` die EXE samt SHA-256 in
`dist\` ab.

**Startoptionen**

| Option | Wirkung |
|---|---|
| `--demo` / `--demo quali` | erfundenes Rennen, ohne Spiel und ohne Server |
| `--url http://…:5100` | keinen eigenen Server starten, sondern einen anderen beobachten |
| `--server` | nur der Server, ohne HUD (mit Tray-Icon) |
| `--no-server` | den eingebauten Server nicht automatisch starten |
| `--port N`, `--udp-port N` | andere Ports (Vorgabe 5100 und 20777; den UDP-Port merkt sich sonst `/settings` › *UDP*) |
| `--obs`, `--chroma`, `--unlocked`, `--no-panel`, `--hz N` | wie bisher |
| `--qml-dir <Ordner>` | die Szene aus Dateien statt aus der EXE laden — zum Bauen am QML |

Der Golden-Vergleich mit der Python-Fassung liegt in `tests\golden\`: eine
`.f1rec`-Aufnahme läuft einmal durch `main.py` und einmal durch `kers_replay`,
`vergleich.py` legt die Ergebnisse nebeneinander.

---

## Aufbau

```
src/server/     UDP-Parser, Rennzustand, HTTP/SSE-Server, Routen, Recorder,
                Kamera-Tasten, Streckenkonturen, Settings    (früher main.py)
src/hud/        Theme, Modelle, Bausteine, Datenstrom, HUD- und OBS-Fenster
                                                              (früher hud/*.py)
src/app/        main.cpp, Schaltbrett, Tray, Updater, Log-Fenster
src/common/     Pfade (data\), JSON-Dateien, Log, hud_state.json
hud/qml/        die Overlay-Szene (QML), in die EXE eingebettet
designs/        die eingebauten Designs KERS und F1 TV
templates/, static/   Web-Overlay, Regie und Einstellungen — in die EXE eingebettet
tests/          Qt-Tests (ctest) und der Golden-Vergleich
main.py, hud/*.py     die Python-Fassung 0.2.6, nur noch als Vorlage
```

Ports: **5100** für die Weboberfläche, **20777** für die UDP-Pakete des Spiels.

> Beim Testen darf nur **eine** Quelle auf 20777 senden — entweder das echte Spiel
> oder ein Testsender. Sonst mischen sich die Daten. `Test\test.py --port 20778`
> schickt an einen anderen Port.

---

## Fehlersuche

**Nichts kommt an.** Prüfe im Schaltbrett die Statuszeile: sie zeigt getrennt, ob
der Server läuft und ob UDP-Pakete ankommen. Sendet das Spiel ein anderes Format
als 2026, kommen Pakete an, werden aber nicht gelesen.

**Das HUD liegt hinter dem Spiel.** Im randlosen Vollbild schiebt sich das Spiel
manchmal nach vorn. Das HUD meldet sich alle zwei Sekunden von selbst wieder oben
an; hilft das nicht, ist meist das Spiel im echten Vollbild — dann ist die
Browserquelle in OBS der bessere Weg.

**OBS findet das HUD-Fenster nicht.** Im Schaltbrett *HUD-Fenster für OBS auffindbar
machen* einschalten; dafür erscheint das HUD dann auch in der Taskleiste. Das eigene
OBS-Fenster „KERS OBS“ findet OBS immer.

**Handy zeigt „KERS Subsystems — Code“.** Das Gerät ist noch nicht freigegeben:
den Code aus dem Schaltbrett (*Zugriff*) eingeben. Steht dort „gesperrt“, unter
*Geräte …* freigeben.

**OBS-Module in der Regie bleiben „getrennt“.** In OBS den WebSocket-Server
einschalten (*Werkzeuge → WebSocket-Server-Einstellungen*), Port 4455. Verlangt
OBS ein Passwort, dieses in `/settings` im Reiter *OBS* eintragen.

**„Port belegt" beim Start.** Auf 5100 oder dem UDP-Port (Vorgabe 20777) läuft schon etwas — meist eine
alte Python-Fassung aus einem anderen Ordner (`main.exe` bzw. `main.py`) oder ein
zweites KERS. (Den `data\main.exe` aus dem eigenen Ordner beendet 0.3.0 selbst.)
Das andere Programm beenden, dann im Schaltbrett **Start Server**.

**Handy erreicht die Regie nicht.** Beim ersten Start hat die Windows-Firewall
gefragt; wurde dort abgelehnt, in den Firewall-Einstellungen
`KERS_Subsystems.exe` für *Private Netzwerke* freigeben.

---

## Lizenz und Zugehörigkeit

Privates Projekt, kein offizielles Produkt von EA oder Codemasters. Alle Marken
gehören ihren jeweiligen Eigentümern.

Der eigene Quelltext steht unter der MIT-Lizenz (`LICENSE.txt`). Die EXE enthält
statisch gelinkt **Qt 6** (LGPL-3.0, https://www.qt.io/licensing) und dessen
mitgelieferte Bibliotheken (zlib, libpng, libjpeg, FreeType, HarfBuzz, PCRE2).
Weil der gesamte Quelltext offen liegt, lässt sich die EXE mit einer anderen
Qt-Fassung neu bauen, wie es die LGPL verlangt.
