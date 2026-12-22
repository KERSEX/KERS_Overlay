# Was ist neu in KERS

## Neu in 0.3.6

* **Strecke einmessen:** linken Rand, rechten Rand und Boxengasse einmal abfahren, dann liegt
  der Asphalt in der VirtualCam zwischen den echten Rändern. Siehe
  [Strecke einmessen](README.md#strecke-einmessen).
* **Neue Strecken:** Die Karte steht jetzt nach der ersten Runde, auch im Zeitfahren, nach einem
  Neustart der Runde, aus der Box heraus oder mit Track Limits (dann „vorläufig“, bis eine saubere kommt). Bisher brauchte es oft zwei bis drei, und solange zeigte die VirtualCam die vorige
  Strecke. Jetzt bleibt sie aus, bis die Karte da ist.
* **Alle 28 Strecken des Spiels ab Werk:** neu sind Spa, Monza, Zandvoort (auch rückwärts), Austin,
  Interlagos, Abu Dhabi, Hungaroring, Singapur, Mexiko-Stadt, Losail, Las Vegas, Baku und Madrid. Die
  Karte steht damit überall sofort. Für 16 ist auch die Boxengasse dabei. Passt eine selbst gelernte Karte
  nicht zur Strecke, gilt jetzt wieder die mitgelieferte.
* **Neue Autos in der VirtualCam:** nach den echten 2026ern modelliert, mit den Lackierungen aller Teams
  statt nur einer Farbe, mit Glanz und Schatten. Die Reifen tragen den Ring ihrer Mischung, und die Vorderräder lenken mit.
* **VirtualCam mit echten Rändern:** 21 Strecken sind vermessen, mit Randsteinen, Kiesbetten und grünen
  Flächen an der richtigen Stelle. Wo kein Rand bekannt ist, bleibt es bei 12 m Breite.
* **Highlights automatisch sichern:** Überholungen vorn, Unfälle, Ausfälle, Safety Car und rote
  Flagge landen über den Replay-Puffer von OBS von selbst als Clip. Dazu eine Liste mit Runde,
  Fahrern und Zeit im Video in `data\highlights.txt`. Einschalten in `/settings` unter
  *OBS › Highlights*. Siehe [OBS](README.md#obs).
* **Rennergebnis als Bild:** liegt nach der Zielflagge in `data\ergebnisse`, in der Regie gibt es
  dazu das Modul *Ergebnis*.
* **WM-Punkte mit einem Klick:** In `/settings` unter *WM-Stand › Rennen übernehmen* Punkte prüfen,
  bei Bedarf ändern und in die WM-Datei eintragen, mit Sicherung und ohne doppeltes Zählen.
* **Sprint erkannt:** Im Kopf steht „Sprint“, und der WM-Stand rechnet mit 8 bis 1 statt 25 bis 1
  Punkten. Das Hauptrennen heißt „Rennen“ statt „Rennen 2“.
* **Boxenverlust gemessen statt geschätzt:** KERS lernt je Strecke aus den echten Stopps, was einer
  kostet, und rechnet damit, auf welchem Platz ein Fahrer zurückkommt. Bisher galten überall
  22 Sekunden, in Imola sind es 27,8. Den Wert zeigen die Pit-Projektion und in der Regie das Modul
  *Session*.
* **Overcut-Meldung:** Bleibt der Verfolger länger draußen und kommt nach seinem Stopp vor dem
  anderen zurück, meldet das HUD es wie den Undercut.
* **Automatische Kamera:** Als Zuschauer schaltet KERS die Kamera im Spiel selbst auf die
  spannendste Szene. Einschalten in der Regie im Modul *Kamera-Tipp*. Siehe
  [Bedienung im Browser](README.md#bedienung-im-browser).
* **Flüssiger bei voll ausgelasteter Grafikkarte:** Das HUD hat dort jetzt Vorrang, im Test 80 bis 90
  statt 47 Bilder pro Sekunde. Und die Autos der VirtualCam springen nicht mehr, wenn Daten verspätet ankommen.
* **Absturz behoben:** Startete KERS mitten in einer laufenden Session, konnte die VirtualCam es abstürzen lassen.
* **Ruckelt das HUD trotzdem, steht der Grund im Log:** Grafikkarte voll, KERS zu langsam oder keine Daten vom
  Spiel (`data\kers.log`, Zeilen mit `[RUCKELN]`). Was hilft, steht in der [README](README.md).
* **Reifen-Anzeige:** alle Fahrer mit den Runden je Satz. Regie › *Einblendungen* › *Verlaufs-Chart* › *Reifen*, im HUD
  und in der Browserquelle.
* **Links für OBS dürfen nur noch ansehen.** Der Schlüssel steht offen in der Adresse; bisher
  konnte jeder mit dem Link auch Einstellungen ändern und Tasten ins Spiel schicken. Je Gerät
  umstellbar, Links aus älteren Fassungen bleiben, wie sie sind. Siehe
  [Zugriff](README.md#zugriff-handy-tablet-zweiter-pc).
* **Namen aus dem Spiel** kommen ohne `<`, `>` und unsichtbare Steuerzeichen an. Ein Mitspieler
  mit einem präparierten Namen konnte sonst Formatierung und Bilder ins HUD schmuggeln.
* **Browserquelle `/`:** Deckkraft, Sektor-Ampel und die Ecke der Trackmap aus `/settings`
  wirken jetzt auch dort. Sie läuft mit 30 statt 12,5 Bildern pro Sekunde, `?hz=10` spart
  Leistung, `?hz=60` ist das Maximum.
* **Mitschnitte** enthalten jetzt auch die Runden-Historie des Spiels. Bisher fehlten beim
  Nachspielen die echten Bestzeiten, Bestsektoren und Reifen.
* `/test` und `/opti` gibt es nicht mehr, ihre Verbesserungen stecken in `/`. Die alte
  Python-Fassung ist aus dem Quelltext raus (Git-Tag `KERS_SubsystemsV0.2.6`).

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
  [UDP: Empfang und Weiterleiten](README.md#udp-empfang-und-weiterleiten).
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
  [Die beiden Fenster](README.md#die-beiden-fenster).
* Die sechs Liga-Logos `GFL_*.png` sind nicht mehr eingebaut; die EXE ist dadurch
  rund 1,7 MB kleiner. (`GFL.png` und `GFL Cut.png` bleiben.)

---

## Neu in 0.3.1

* **Zugriff mit Code** für alle Geräte außer diesem PC, Geräte- und IP-Sperren,
  Link mit Schlüssel für OBS auf einem zweiten PC — siehe [Zugriff](README.md#zugriff-handy-tablet-zweiter-pc).
* **Team-WM und eigene Punkte** pro WM-Datei — siehe [WM-Stand](README.md#wm-stand-teams-und-eigene-punkte).
* **OBS-Steuerung in der Regie** mit wählbaren Docks, **Twitch-Chat direkt**
  (auch in LibreWolf) — siehe [OBS](README.md#obs).
* **Designs** und der **F1-TV-Nachbau**: volle Namen, Reifen mit Alter,
  Intervall und Abstand zum Führenden im Wechsel, Zielzeit wie im Fernsehen (Pole
  bzw. Cut-Linie, als Zwischenzeit), Markierung des Kamera-Fahrers; Battles,
  Schnellste Runde, Gefahrenzone, Meldungen, WM-Stand und Boxenstopps im
  F1-TV-Stil — siehe [Designs](README.md#designs).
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
