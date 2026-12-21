# KERS bauen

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

Für eine Veröffentlichung baut `packaging\release.bat`, lässt alle Tests laufen und legt
die EXE samt SHA-256 in `dist\` ab.

Die vermessenen Ränder der 21 Strecken stecken nur in der fertigen EXE, die Datei dafür
(`static\tracks_bau.json`) liegt nicht im Repo. Selbst gebaut nimmt die VirtualCam auf 20 Strecken
die eingemessenen Ränder aus `static\tracks.json`, sonst 12 m Breite.

## Startoptionen

| Option | Wirkung |
|---|---|
| `--demo` / `--demo quali` | erfundenes Rennen, ohne Spiel und ohne Server |
| `--url http://…:5100` | keinen eigenen Server starten, sondern einen anderen beobachten |
| `--server` | nur der Server, ohne HUD (mit Tray-Icon) |
| `--no-server` | den eingebauten Server nicht automatisch starten |
| `--port N`, `--udp-port N` | andere Ports (Vorgabe 5100 und 20777; den UDP-Port merkt sich sonst `/settings` › *UDP*) |
| `--obs` | das Fenster „KERS OBS“ gleich mit öffnen |
| `--chroma` | HUD-Fenster einfarbig statt durchsichtig |
| `--unlocked` | HUD entsperrt starten |
| `--no-panel` | ohne Schaltbrett starten |
| `--hz N` | Bildrate des HUD |
| `--qml-dir <Ordner>` | die Szene aus Dateien statt aus der EXE laden, dann greift *Neu laden* beim Arbeiten am QML |
| `--shot <png>`, `--shot-delay <ms>` | nach der Wartezeit (Vorgabe 3000) ein Bild der Szene sichern und beenden |

## Aufbau

```
src/server/     UDP-Parser, Rennzustand, HTTP/SSE-Server, Routen, Recorder,
                Kamera-Tasten, Streckenkonturen, Settings
src/hud/        Theme, Modelle, Bausteine, Datenstrom, HUD- und OBS-Fenster
src/app/        main.cpp, Schaltbrett, Tray, Updater, Log-Fenster, automatische Kamera,
                Ergebnis-Karte
src/common/     Pfade (data\), JSON-Dateien, Log, hud_state.json
hud/qml/        die Overlay-Szene (QML), in die EXE eingebettet
designs/        die eingebauten Designs KERS und F1 TV
templates/, static/   Browserquelle, Regie und Einstellungen, in die EXE eingebettet
tests/          Qt-Tests (ctest) und kers_replay
```

Ports: **5100** für die Weboberfläche, **20777** für die UDP-Pakete des Spiels.

> Beim Testen darf nur **eine** Quelle auf 20777 senden, entweder das echte Spiel oder ein
> Testsender. Sonst mischen sich die Daten. `--udp-port 20778` weicht auf einen anderen Port aus.

Jeder Baustein hat eine QML-Datei in `hud/qml/parts/` und für den Browser JS und CSS in
`static/parts/`. Gerechnet wird in `src/hud/derive.cpp` und `static/js/core.js` gleich:
Ändert sich die eine Seite, muss die andere mit.

**Wo ist Python?** Bis 0.2.6 war KERS ein Python-Programm; bis 0.3.5 lag es noch im Repo. Es
steht weiter im Git, Tag `KERS_SubsystemsV0.2.6`. Kommentare wie „wie in main.py“ oder
„Portierung von hud/bridge.py“ meinen diese Fassung.

## Ohne Spiel arbeiten

**Demo.** `--demo` erfindet ein Rennen mit 22 Autos: Überholungen, Boxenstopps, Schaden,
Strafen, Meldungen und alle 70 s im Wechsel VSC, Safety Car und rote Flagge. Im
140-s-Umlauf kommen Nameplate (0–25 s), Gap- und Rundenzeiten-Chart (55–82 s) und WM-Stand
(100–125 s). `--demo quali` zeigt Hotlap-Boxen, Ausscheide-Zone und Gefahrenzone. Den
Positionsverlauf gibt es nur mit Server.

**Mitschnitt.** `kers_replay` schickt eine Aufnahme (`.f1rec`, aus der Regie unter
*Mitschnitt*) durch den Server und schreibt den Stand alle 5 s als JSON-Zeile:

```bat
build\kers_replay.exe dist\data\recordings\rennen.f1rec stand.jsonl --every 5
```

Mit `--highlights` statt der Ausgabedatei listet es, welche Szenen als Clip gesichert würden
(`--bis-platz 10` für Überholungen bis P10), mit `--kamera`, wohin die automatische Kamera in
diesem Rennen geschaltet hätte. Dabei wird keine Taste gedrückt.

## Stolpersteine

* **Zwei Fenster für OBS.** Ein durchsichtiges Fenster (HUD) liefert der Fensteraufnahme nur
  ein Standbild, weil Windows seinen Inhalt an der Stelle vorbei zeichnet, die OBS liest.
  „KERS OBS“ ist deshalb ein zweites, undurchsichtiges Fenster mit derselben Szene; darin
  sind alle Panels voll deckend, sonst fräße der Farbschlüssel sie an.
* **Zwei Deckkräfte.** Der Regler in `/settings` färbt nur die Flächen (`Theme.uiAlpha`),
  `"opacity"` in `data\hud_state.json` das ganze Fenster samt Logos. Letztere bleibt auf 100.
* **Schriften.** Qt kann kein woff2 und nimmt von einer Variable Font nur den Standardschnitt.
  In `static/fonts/ttf/` liegen deshalb feste Schnitte für das HUD, die woff2 daneben sind
  für den Browser.
* **`maskEnabled` und `shadowEnabled`** in einem `MultiEffect` vertragen sich nicht, die Maske
  kippt um. Die Schatten in `MedalText.qml` und `MaskedIcon.qml` sind eine zweite, dunkle Kopie.
* **Ein `Repeater` erzeugt keine `ShapePath`** (keine Items) und meldet auch keinen Fehler.
  Trackmap und Charts zeichnen auf einen `Canvas`.
* **Keine `y`-Animation auf dem direkten Kind eines `Column`**, sonst liegen alle Elemente
  übereinander. Eine Hülle positionieren lassen, den Inhalt darin bewegen.
* **Logos** brauchen `mipmap: true` und eine `sourceSize` in Anzeigegröße. Aston Martin und
  Cadillac schrumpfen auf ein Sechstel, ohne Zwischenstufen werden sie körnig.
* **Browserquelle:** Rendern darf nicht an `requestAnimationFrame` hängen. Das ruft der
  Browser nicht auf, solange das Fenster verdeckt ist, beim Spielen also fast immer.
