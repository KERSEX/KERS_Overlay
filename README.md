# KERS Subsystems

Live-Telemetrie-Overlay für **F1 26** — als Fenster über dem Spiel und als Quelle für OBS.

Das Programm hört auf den UDP-Strom des Spiels, rechnet daraus Abstände, Reifen,
Strafen und Kampfgruppen aus und zeigt sie als Bausteine an: Timing Tower,
Trackmap, Onboard, Lower-Third, Battle-Boxen, Boxenstopp-Karten, WM-Stand und
mehr. Jeder Baustein lässt sich einzeln abschalten und frei platzieren.

> Nur **F1 26** (UDP-Format „2026"). Ältere Spiele senden ein anderes Format und
> werden nicht gelesen.

Eine einzelne EXE von rund 57 MB, nichts zu installieren: Server und HUD sind *ein* Programm.

**Neu in 0.3.6:** Streckenränder einmessen für die VirtualCam; Links für OBS dürfen nur noch
ansehen; die Browserquelle übernimmt Deckkraft, Sektor-Ampel und Trackmap-Ecke. Alles zu
dieser und den früheren Fassungen steht in [CHANGELOG.md](CHANGELOG.md), das Bauen aus dem
Quelltext in [docs/BAUEN.md](docs/BAUEN.md).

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

**Ergebnis und WM-Punkte (ab 0.3.6).** Nach der Zielflagge legt KERS das Rennergebnis als Bild in
`data\ergebnisse` ab, in den Farben und mit dem Logo deines HUD. Du findest es auch in der Regie im
Modul *Ergebnis* und kannst es von dort teilen. Die Punkte trägst du in `/settings` unter
*WM-Stand › Rennen übernehmen* in deine WM-Datei ein: Rennen wählen, Zahlen prüfen oder ändern,
**Punkte übernehmen**. Vorher sichert KERS die Datei als `.bak`, und jedes Rennen zählt nur einmal.

**Ergebnis nach Discord (ab 0.3.6).** Lege in Discord unter *Servereinstellungen › Integrationen*
einen Webhook an und trage seine Adresse in `/settings` unter *WM-Stand › Ergebnis nach Discord*
ein. KERS schickt dann auf Knopfdruck das Bild, alle Strafen mit Grund und Runde und, sobald die
Punkte eingetragen sind, den WM-Stand in deinen Kanal. Wer die Adresse kennt, kann dort schreiben:
Sie bleibt deshalb verschlüsselt auf deinem PC, und KERS zeigt sie nie wieder an.

**Kamera im Spiel umschalten.** Als Zuschauer wechselst du die Kamera mit einem Tipp auf einen
Fahrer in der Regie: KERS drückt dafür am PC die Taste des Spiels. Im Modul *Kamera-Tipp* gibt es
dazu **Automatik** (ab 0.3.6): KERS schaltet von selbst auf die spannendste Szene, also Kämpfe und
Überholungen vorn, Boxenstopps und in der Quali schnelle Runden, mindestens 12 Sekunden je Szene.
Schaltest du selbst um, macht sie 30 Sekunden Pause. Sie drückt nur, wenn das Spiel im Vordergrund
ist und du zuschaust, nie mit eigenem Auto, und ist nach jedem Start aus.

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
* **HUD auf einem zweiten PC** ([Startoption](docs/BAUEN.md#startoptionen) `--url`): Im Schaltbrett dort steht unter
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
    Rennleitung („RACE CONTROL“, Undercut und Overcut als „STRATEGY“), WM-Stand (mit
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
  einzelne Bausteine über `/part/<name>`. Auf einem schwachen PC spart `?hz=10` hinter der
  Adresse Leistung (Vorgabe 30 Bilder pro Sekunde, höchstens 60).

**OBS aus der Regie steuern (ab 0.3.1).** In OBS unter *Werkzeuge →
WebSocket-Server-Einstellungen* den Server einschalten, dann in `/settings` im Reiter
*OBS* **Verbinden** an (Adresse/Passwort nur nötig, wenn OBS auf einem
anderen PC läuft bzw. eins verlangt). In der Regie gibt es dafür eigene Module
(Reiter *Sendung*, weitere über *Modul hinzufügen*): Szenen umschalten, Quellen
ein- und ausblenden, Audio, Übergänge, Stream und Aufnahme starten, Statistik —
und als *OBS-Dock* deine eigenen Browser-Docks aus OBS (Twitch-Chats laufen dabei
über den Direkt-Chat). Das OBS-Passwort bleibt verschlüsselt auf dem PC mit KERS.

**Highlights automatisch sichern (ab 0.3.6).** KERS sichert spannende Szenen im Rennen von selbst
als Clip: Überholungen um die vorderen Plätze, Unfälle und Ausfälle, Safety Car und rote Flagge.
Einmal einrichten:

1. In OBS unter *Einstellungen → Ausgabe* den **Replay-Puffer** einschalten, mindestens 25 Sekunden.
2. OBS wie oben mit KERS verbinden.
3. In `/settings` unter *OBS › Highlights* **Clips automatisch sichern** an.

Läuft in OBS Stream oder Aufnahme, startet KERS den Puffer mit. Welche Szenen zählen, bis zu
welchem Platz und wie lange sie nachlaufen, stellst du dort ein. Jede Szene steht mit Runde,
Fahrern, Zeit im Video und Datei in `data\highlights.txt`, auch wenn kein Clip entstanden ist,
etwa weil der Puffer aus war. In der Regie gibt es dazu das Modul *Highlights* mit dem Knopf
*Clip sichern* für alles andere.

**Twitch-Chat in der Regie** (Chat-Leiste rechts): Vorgabe ist **Direkt** — KERS
liest den Chat selbst (nur lesen). Das klappt auch in LibreWolf und anderen
Browsern, die die Twitch-Einbettung sperren. Der Knopf im Kopf der Leiste schaltet
auf die Einbettung, dort kannst du mitschreiben.

**Befehle aus dem Twitch-Chat (ab 0.3.6).** In `/settings` unter *Twitch* den Kanal eintragen
und einschalten, dann blenden Zuschauer selbst etwas ein, jeweils für 15 Sekunden:

| Befehl | zeigt |
|---|---|
| `!wm` | den WM-Stand |
| `!reifen` | die Reifen aller Fahrer mit den Runden je Satz |

KERS liest nur mit, ohne Twitch-Konto und ohne Schlüssel, und zeigt nie Text aus dem Chat. Ein
neuer Befehl ersetzt den laufenden, derselbe zählt erst nach einer Pause wieder (ab Werk 10 s,
einstellbar). Was du in der Regie selbst einblendest, hat Vorrang, und ein Klick dort beendet
eine Einblendung sofort. Die Reifen gibt es auch von Hand: Regie › *Einblendungen* ›
*Verlaufs-Chart* › *Reifen*.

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

**„Port belegt" beim Start.** Auf 5100 oder dem UDP-Port (Vorgabe 20777) läuft schon etwas — meist ein
zweites KERS oder ein anderes Telemetrie-Programm.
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
