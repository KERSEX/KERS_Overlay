// Streckenkonturen: Ablage (tracks.json) und Lernen aus einer Runde.
// Portierung der _track*/_learn_outline-Funktionen aus main.py.
//
// ZWEI Quellen, und die Trennung ist der Kern:
//   builtin   in der EXE eingebacken (:/static/tracks.json), nur lesbar. Dazu
//             tracks_bau.json mit vermessenen Raendern, die liegt nicht im Repo
//   user      data\tracks.json, waechst im Betrieb - jeder kann eine fehlende
//             Strecke selbst anlernen, indem er sie einmal faehrt
// ⚠ Die SELBST GELERNTE schlaegt die mitgelieferte - ausser nur die mitgelieferte hat die gemeldete Laenge.
#pragma once

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QPointF>
#include <QString>

#include <algorithm>
#include <functional>
#include <optional>

namespace kers::server {

struct TrackPt {
    double x = 0, z = 0;
    double frac = -1;      // Rundenanteil 0..1, -1 = unbekannt (gelernt ohne Streckenlaenge)
    int sector = 0;
};

/// Stand des Boxengassen-Lerners ("pit_v" in tracks.json). Gassen eines aelteren Stands
/// werden beim Laden verworfen und neu gelernt. 2 = Ein-/Ausfahrt, ohne Box-Schlenker,
/// nicht von Ausgeschiedenen (29.11.2026).
constexpr int PIT_LERNER = 2;

struct TrackEntry {
    int len = 0;
    QList<TrackPt> pts;
    QList<QPointF> pit;    // Boxengasse (x, z) in Fahrtrichtung, leer = noch nicht gelernt
    int pitLerner = 0;     // mit welchem Lerner-Stand die Boxengasse gelernt wurde
    bool vorlaeufig = false;   // Track Limits oder aus der Box: gilt, bis eine saubere Runde kommt
    std::optional<int> rot;
    std::optional<bool> flip;
    // Strecke einmessen (ab 0.3.6): je eine Runde ganz links / ganz rechts mit dem eigenen
    // Auto (x, z, frac). Leer = nicht gemessen - die VirtualCam nimmt dann 12 m um die Kontur.
    QList<TrackPt> randL, randR;
    QJsonObject bau;       // nur mitgeliefert (tracks_bau.json): vermessene Raender, Randsteine, Kies, Gruen (VcBau im HUD)
};
/// Boxengasse brauchbar? Sonst wird sie verworfen und neu gelernt.
bool boxBekannt(const TrackEntry& e);

/// Die geltende Kontur fuer die Trackmap (/api/track).
struct TrackOutline {
    QList<TrackPt> pts;
    bool done = false;
    int ver = 0;
    bool fest = false;     // kam fertig aus der Ablage -> nicht mehr ueberschreiben
};

/// Enthaelt die Kontur mehr als eine Runde? Auf die erste kuerzen.
QList<TrackPt> konturAufEineRunde(const QList<TrackPt>& pts, int laenge);
/// Ist diese Runde als Streckenkontur brauchbar (>= 60 Punkte, gueltig, 85-120 % der Laenge)?
bool rundeTaugt(const QList<TrackPt>& pts, int laenge, bool ungueltig);
/// Rohdaten aus einer tracks.json in einen sauberen Satz umwandeln (streng).
QHash<int, TrackEntry> tracksPruefen(const QJsonObject& roh);

class TrackStore {
public:
    /// builtinPath = ":/static/tracks.json", userPath = data\tracks.json
    TrackStore(const QString& builtinPath, const QString& userPath);

    /// Wird gerufen, wenn eine geladene Kontur eine Ausrichtung (rot/flip) mitbringt.
    void setAusrichtungAnwenden(std::function<void(const TrackEntry&)> cb) { m_anwenden = std::move(cb); }

    const TrackEntry* eintrag(int trackId) const;      // eigen vor mitgeliefert
    bool istEigen(int trackId) const { return m_user.contains(trackId); }
    const QHash<int, TrackEntry>& user() const { return m_user; }
    const QHash<int, TrackEntry>& builtin() const { return m_builtin; }
    /// Vermessene Strecke ab Werk, leer = keine. Gilt vor selbst gemessenen Raendern.
    QJsonObject bau(int trackId, int trackLength) const;

    /// Bekannte Kontur in `outline` setzen. True, wenn eine passte (Laenge geprueft).
    bool laden(int trackId, int trackLength, TrackOutline& outline);
    /// Frisch gelernte Kontur behalten.
    void sichern(int trackId, int trackLength, const TrackOutline& outline, bool vorlaeufig = false);
    /// Drehung/Spiegelung bei der laufenden Strecke hinterlegen (nur bekannte).
    void ausrichtungMerken(int trackId, int rot, bool flip);
    /// Gelernte Boxengasse ablegen. Ohne Kontur wartet sie, bis sichern() eine anlegt.
    void boxengasseMerken(int trackId, const QList<QPointF>& pit);
    /// Gemessenen Rand ablegen (Strecke einmessen). Nur bei bekannter Strecke; nur
    /// mitgeliefert -> eigene Kopie. False, wenn es die Strecke nicht gibt.
    bool randMerken(int trackId, bool links, const QList<TrackPt>& rand);
    /// Eigene Kontur loeschen. True, wenn es eine gab.
    bool loeschen(int trackId);
    void speichern();

private:
    static QHash<int, TrackEntry> lesen(const QString& pfad);

    QString m_builtinPath, m_userPath;
    QHash<int, TrackEntry> m_builtin;
    QHash<int, TrackEntry> m_user;
    QHash<int, QList<QPointF>> m_pitOffen;   // Boxengasse vor der Kontur gelernt
    std::function<void(const TrackEntry&)> m_anwenden;
};

/// Was der Lerner von einem Fahrer wissen muss.
struct LearnerCar {
    int index = -1;
    int position = 0;
    bool inPit = false, dnf = false, dsq = false, lapInvalid = false;
    int lapNum = 0;
    double lapDistance = 0.0;
    int sector = 0;
};

/// Streckenkontur aus einer Runde lernen - und mit jeder weiteren verbessern.
///
/// Startet, sobald das Referenzauto echt auf der Strecke faehrt (nicht in der
/// Box), alle ~5 m ein Punkt, Schluss nach genau einer Runde. Es wird NICHT nach
/// der ersten Runde aufgehoert: JEDE brauchbare Runde ersetzt die vorige.
/// Aufgezeichnet wird in einem eigenen Puffer, nicht in der angezeigten Karte.
class TrackLearner {
public:
    TrackLearner(TrackStore& store, TrackOutline& outline) : m_store(store), m_outline(outline) {}

    /// Ein Motion-Takt: Positionen aller Autos + Fahrerdaten.
    void learn(const QHash<int, QPointF>& carPos, const QList<LearnerCar>& cars, int trackLength, int trackId);
    /// Auf eine andere Strecke gewechselt: Kontur neu bestimmen. True, wenn bekannt.
    bool streckeGewechselt(int trackId, int trackLength);
    /// Kontur verwerfen und neu lernen (/api/track/relearn).
    void neuLernen();
    /// Neue Session: Karte leeren (nicht die alte zeigen), Lernen startet neu.
    void sessionNeu();

    // Fuer /api/track
    std::optional<int> refIdx() const { return m_ref.idx >= 0 ? std::optional<int>(m_ref.idx) : std::nullopt; }
    /// Lernfortschritt: gefahrener Anteil der Runde
    double fortschritt() const { return m_ref.tl > 0 ? std::clamp(m_ref.weg / m_ref.tl, 0.0, 1.0) : 0.0; }
    double dist() const { return m_ref.dist; }

private:
    struct Ref {
        int idx = -1;
        QPointF startPt, last, pos;   // Start, letzter Konturpunkt, letzter Takt
        double dist = 0.0;            // gefahren laut Position
        double meter = 0.0, weg = 0.0;   // Rundenmeter im letzten Takt, Summe seit dem Start
        int tl = 0;
        bool invalid = false;
    };
    void refReset();
    void ansetzen(const LearnerCar& c, const QPointF& p, int tl);

    TrackStore& m_store;
    TrackOutline& m_outline;
    Ref m_ref;
    QList<TrackPt> m_buf;
};

/// Boxengasse aus einer Durchfahrt lernen: ein Auto, das von der Strecke in die Box
/// faehrt (in_pit false -> true) und wieder hinaus, liefert seinen Weg (alle ~4 m ein
/// Punkt). Die erste brauchbare (150-1500 m) gilt und wird mit der Strecke gespeichert.
/// Wer in der Garage startet (Quali), zaehlt nicht - dem fehlt die Einfahrt.
class PitLaneLearner {
public:
    explicit PitLaneLearner(TrackStore& store) : m_store(store) {}

    void learn(const QHash<int, QPointF>& carPos, const QList<LearnerCar>& cars, int trackId);
    /// Neue Strecke: gespeicherte Boxengasse uebernehmen (Laenge wie bei der Kontur geprueft).
    void streckeGewechselt(int trackId, int trackLength);
    /// Neue Session: laufende Durchfahrten vergessen, die Boxengasse bleibt.
    void sessionNeu();
    /// Strecke einmessen: die Boxengasse noch einmal lernen, nur aus einer Durchfahrt
    /// dieses Autos (-1 = aus). Die bisherige bleibt stehen, bis die neue da ist.
    void neuLernen(int nurAuto) { m_nurAuto = nurAuto; }
    bool lerntNeu() const { return m_nurAuto >= 0; }

    const QList<QPointF>& punkte() const { return m_pit; }
    int ver() const { return m_ver; }

private:
    struct Fahrt {
        QList<QPointF> pts;
        double laenge = 0.0;
        QList<int> stopps;         // Index in pts, wo das Auto stand (Boxenstopp)
        double rausWeg = 0.0;      // seit dem Ende von in_pit (Ausfahrtsstrasse)
        int zurueck = 0;           // Punkte in Folge wieder auf der Strecke
    };
    struct Auto {
        bool drin = false;         // letzter in_pit-Stand
        QList<QPointF> spur;       // letzte ~400 m, fuer die Einfahrtsstrasse
        QPointF zuletzt;
        int still = 0;             // Pakete in Folge fast ohne Bewegung
    };
    void abschliessen(Fahrt f, int trackId);
    TrackStore& m_store;
    QHash<int, Auto> m_auto;
    QHash<int, Fahrt> m_fahrt;     // laufende Durchfahrten
    QList<QPointF> m_pit;
    int m_ver = 0;
    int m_nurAuto = -1;            // Strecke einmessen: nur dieses Auto, und es ersetzt die alte
};

/// Strecke einmessen (ab 0.3.6, Fabian): den linken bzw. rechten Rand aus einer Runde des
/// EIGENEN Autos lernen, gefahren ganz links bzw. ganz rechts auf der weissen Linie. Die
/// VirtualCam legt den Asphalt dann zwischen die Raender - bisher lag er 12 m breit um die
/// gelernte Linie, und die ist die Ideallinie des Fuehrenden, nicht die Streckenmitte.
/// Tempo egal, Track Limits zaehlen hier nicht (auf der Linie fahren ist der Sinn).
class EdgeLearner {
public:
    EdgeLearner(TrackStore& store, TrackOutline& outline) : m_store(store), m_outline(outline) {}

    /// Messung starten. Leer = laeuft, sonst der Grund, warum nicht.
    QString starten(bool links, int trackId, int trackLength, int playerIdx);
    void abbrechen(const QString& warum = {});
    /// Ein Motion-Takt. Gemessen wird nur das Auto `playerIdx`.
    void learn(const QHash<int, QPointF>& carPos, const QList<LearnerCar>& cars, int playerIdx, int trackLength,
               int trackId);

    QString schritt() const;       // "links", "rechts" oder leer
    double fortschritt() const { return m_fortschritt; }
    const QString& meldung() const { return m_meldung; }
    void setMeldung(const QString& m) { m_meldung = m; }

private:
    void neuAnsetzen();

    TrackStore& m_store;
    TrackOutline& m_outline;
    int m_seite = 0;               // 1 = links, -1 = rechts, 0 = keine Messung
    int m_trackId = -1;
    std::optional<double> m_startProg;
    QPointF m_last;
    double m_dist = 0.0;
    double m_fortschritt = 0.0;
    QList<TrackPt> m_buf;
    QString m_meldung;
};

}  // namespace kers::server
