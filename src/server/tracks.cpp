#include "tracks.h"

#include "constants.h"
#include "pyconv.h"
#include "jsonfile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QLineF>
#include <QJsonDocument>
#include <QSaveFile>
#include <QDebug>

#include <algorithm>
#include <cmath>

namespace kers::server {

namespace {

double abstand(const TrackPt& a, const TrackPt& b)
{
    return std::hypot(a.x - b.x, a.z - b.z);
}

double round1(double v) { return py::round(v, 1); }
double round4(double v) { return py::round(v, 4); }

constexpr double SPRUNG_M = 50.0;    // Rundenmeter und Bewegung weiter auseinander = versetzt, nicht gefahren
constexpr double SCHLUSS_M = 10.0;   // so nah liegen Anfang und Ende einer sauberen Runde (sonst 0-4 m)

// Rundenanteil 0..1 eines Punkts. Vor der ersten Linie (Runde aus der Box, Startaufstellung)
// zaehlt das Spiel in Runde 1 von minus Streckenlaenge auf 0 hoch.
double rundenAnteil(double meter, int tl)
{
    return tl > 0 ? round4(std::max(0.0, meter < 0 ? 1.0 + meter / tl : meter / tl)) : -1;
}

/// Abstand eines Punkts zur Kontur (geschlossene Linie, nicht nur ihre Ecken).
double abstandZurKontur(const QList<TrackPt>& k, QPointF p)
{
    double best = 1e18;
    for (qsizetype i = 0, n = k.size(); i < n; ++i) {
        const TrackPt& a = k[i];
        const TrackPt& b = k[(i + 1) % n];
        const double dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz;
        const double t = l2 > 0 ? std::clamp(((p.x() - a.x) * dx + (p.y() - a.z) * dz) / l2, 0.0, 1.0) : 0.0;
        best = std::min(best, std::hypot(a.x + t * dx - p.x(), a.z + t * dz - p.y()));
    }
    return best;
}

// Boxengasse: so nah an der Streckenmitte zaehlt ein Auto als "auf der Strecke"
// (halbe Breite + etwas); gespeicherte Boxengassen muessen mit beiden Enden so nah
// liegen (+ Spiel), sonst stammen sie vom alten Lerner ohne Ein-/Ausfahrtsstrasse.
constexpr double AUF_STRECKE_M = 7.0;
constexpr double ENDE_AUF_STRECKE_M = 10.0;
constexpr int SPUR_PUNKTE = 100;     // je Auto die letzten ~400 m (alle 4 m ein Punkt)
constexpr int STILL_PROBEN = 20;     // so viele Pakete fast ohne Bewegung = Boxenstopp
constexpr double STOPP_RAND_M = 45.0;   // davor und danach faellt der Schlenker in die Box raus

bool endenAufStrecke(const QList<QPointF>& pit, const QList<TrackPt>& kontur)
{
    return pit.size() >= 2 && kontur.size() >= 10 && abstandZurKontur(kontur, pit.first()) <= ENDE_AUF_STRECKE_M
           && abstandZurKontur(kontur, pit.last()) <= ENDE_AUF_STRECKE_M;
}

}  // namespace

bool boxBekannt(const TrackEntry& e)
{
    return e.pitLerner >= PIT_LERNER && endenAufStrecke(e.pit, e.pts);
}

QList<TrackPt> konturAufEineRunde(const QList<TrackPt>& pts, int laenge)
{
    // ⚠ Der Rundenanteil allein taugt dafuer NICHT (er springt je Runde einmal
    // zurueck, aber wie oft das in der Liste steht, haengt davon ab, WO die
    // Aufzeichnung begann). Die GEFAHRENE STRECKE ist eindeutig: eine saubere
    // Runde misst 98-99 % der Streckenlaenge, zwei Runden rund 198 %.
    if (laenge <= 0 || pts.size() < 3)
        return pts;
    double weg = 0.0;
    for (int i = 1; i < pts.size(); ++i)
        weg += abstand(pts.at(i), pts.at(i - 1));
    if (weg < laenge * 1.5)
        return pts;

    // Zurueck am Startpunkt, nachdem mehr als eine halbe Runde gefahren wurde.
    // ⚠ Nicht beim ERSTEN Punkt im Umkreis abbrechen, sondern beim naechsten -
    // sonst bleibt ein sichtbarer Spalt in der Karte (Shanghai: 27 m statt 1 m).
    weg = 0.0;
    int bester = -1;
    double besterAbstand = 0.0;
    for (int i = 1; i < pts.size(); ++i) {
        weg += abstand(pts.at(i), pts.at(i - 1));
        if (weg <= laenge * 0.5)
            continue;
        const double a = abstand(pts.at(i), pts.first());
        if (a < 30.0) {
            if (bester < 0 || a < besterAbstand) {
                bester = i;
                besterAbstand = a;
            }
        } else if (bester >= 0) {
            break;             // Umkreis wieder verlassen - der beste steht fest
        }
    }
    return bester >= 0 ? pts.mid(0, bester + 1) : pts;
}

bool rundeTaugt(const QList<TrackPt>& pts, int laenge, bool ungueltig)
{
    // Weil jede neue Runde die vorige ERSETZT, braucht es diese Pruefung.
    if (pts.size() < 60)
        return false;
    if (ungueltig) {
        qInfo() << "[TRACKS] Runde war ungueltig (Track Limits) - nicht uebernommen";
        return false;
    }
    if (laenge <= 0)
        return true;                       // ohne Streckenlaenge nicht pruefbar
    double weg = 0.0;
    for (int i = 1; i < pts.size(); ++i)
        weg += abstand(pts.at(i), pts.at(i - 1));
    if (!(laenge * 0.85 <= weg && weg <= laenge * 1.20)) {
        qInfo() << QStringLiteral("[TRACKS] Runde misst %1 m bei %2 m Strecke - nicht uebernommen").arg(std::lround(weg)).arg(laenge);
        return false;
    }
    return true;
}

QHash<int, TrackEntry> tracksPruefen(const QJsonObject& roh)
{
    QHash<int, TrackEntry> raus;
    if (roh.value(QLatin1String("fmt")).toInt() != TRACKS_FMT)
        return raus;               // ⚠ kein stiller Rueckfall auf "irgendwie lesen"
    for (auto it = roh.begin(); it != roh.end(); ++it) {
        if (it.key() == QLatin1String("fmt") || !it.value().isObject())
            continue;
        bool okId = false;
        const int tid = it.key().toInt(&okId);
        if (!okId)
            continue;
        const QJsonObject e = it.value().toObject();
        const int laenge = e.value(QLatin1String("len")).toInt();
        const QJsonArray pts = e.value(QLatin1String("pts")).toArray();
        if (laenge <= 0 || pts.size() < 20 || pts.size() > TRACK_PTS_MAX)
            continue;
        QList<TrackPt> sauber;
        sauber.reserve(pts.size());
        bool gut = true;
        for (const QJsonValue& v : pts) {
            const QJsonArray p = v.toArray();
            if (p.size() != 4 || !p.at(0).isDouble() || !p.at(1).isDouble() || !p.at(2).isDouble() || !p.at(3).isDouble()) {
                gut = false;
                break;
            }
            sauber.append(TrackPt{p.at(0).toDouble(), p.at(1).toDouble(), p.at(2).toDouble(), p.at(3).toInt()});
        }
        if (!gut || sauber.isEmpty())
            continue;
        TrackEntry neu;
        neu.len = laenge;
        neu.pts = konturAufEineRunde(sauber, laenge);
        neu.vorlaeufig = e.value(QLatin1String("vorlaeufig")).toBool();
        if (e.value(QLatin1String("rot")).isDouble())
            neu.rot = std::clamp(e.value(QLatin1String("rot")).toInt(), 0, 359);
        if (e.value(QLatin1String("flip")).isBool())
            neu.flip = e.value(QLatin1String("flip")).toBool();
        // Boxengasse: freiwillig. Kaputt -> nur sie weglassen, die Kontur bleibt.
        const QJsonArray pit = e.value(QLatin1String("pit")).toArray();
        if (pit.size() >= 10 && pit.size() <= TRACK_PTS_MAX) {
            for (const QJsonValue& v : pit) {
                const QJsonArray p = v.toArray();
                if (p.size() != 2 || !p.at(0).isDouble() || !p.at(1).isDouble()) {
                    neu.pit.clear();
                    break;
                }
                neu.pit.append(QPointF(p.at(0).toDouble(), p.at(1).toDouble()));
            }
            neu.pitLerner = e.value(QLatin1String("pit_v")).toInt();
        }
        // Gemessene Raender (ab 0.3.6): freiwillig. Kaputt -> nur diesen Rand weglassen.
        for (const auto& [key, ziel] : {std::pair<const char*, QList<TrackPt>*>{"rand_l", &neu.randL},
                                        std::pair<const char*, QList<TrackPt>*>{"rand_r", &neu.randR}}) {
            const QJsonArray r = e.value(QLatin1String(key)).toArray();
            if (r.size() < 60 || r.size() > TRACK_PTS_MAX)
                continue;
            for (const QJsonValue& v : r) {
                const QJsonArray q = v.toArray();
                if (q.size() != 3 || !q.at(0).isDouble() || !q.at(1).isDouble() || !q.at(2).isDouble()) {
                    ziel->clear();
                    break;
                }
                ziel->append(TrackPt{q.at(0).toDouble(), q.at(1).toDouble(), q.at(2).toDouble(), 0});
            }
        }
        raus.insert(tid, neu);
    }
    return raus;
}

// ── TrackStore ───────────────────────────────────────────────────────────────
TrackStore::TrackStore(const QString& builtinPath, const QString& userPath)
    : m_builtinPath(builtinPath)
    , m_userPath(userPath)
    , m_builtin(lesen(builtinPath))
    , m_user(lesen(userPath))
{
    // Vermessene Raender liegen neben der mitgelieferten tracks.json, aber nicht im Repo.
    // Fehlt die Datei beim Bauen, gelten die eingemessenen (rand_l/rand_r).
    const QJsonObject bau = json::readObject(QFileInfo(builtinPath).dir().filePath(QStringLiteral("tracks_bau.json")));
    for (auto it = m_builtin.begin(); it != m_builtin.end(); ++it)
        it->bau = bau.value(QString::number(it.key())).toObject();
}

QHash<int, TrackEntry> TrackStore::lesen(const QString& pfad)
{
    return tracksPruefen(json::readObject(pfad));
}

const TrackEntry* TrackStore::eintrag(int trackId) const
{
    auto it = m_user.constFind(trackId);
    if (it != m_user.cend())
        return &it.value();
    auto b = m_builtin.constFind(trackId);
    if (b != m_builtin.cend())
        return &b.value();
    return nullptr;
}

QJsonObject TrackStore::bau(int trackId, int trackLength) const
{
    const auto it = m_builtin.constFind(trackId);
    const bool passt = it != m_builtin.cend() && (trackLength <= 0 || std::abs(it->len - trackLength) <= TRACK_LEN_TOL);
    return passt ? it->bau : QJsonObject{};
}

bool TrackStore::laden(int trackId, int trackLength, TrackOutline& outline)
{
    // ⚠ Muss die Streckenlaenge pruefen: dieselbe ID mit anderer Laenge ist eine
    // andere Streckenfuehrung, und eine falsche Karte ist schlimmer als keine.
    const TrackEntry* e = eintrag(trackId);
    if (!e)
        return false;
    if (trackLength > 0 && std::abs(e->len - trackLength) > TRACK_LEN_TOL) {
        qInfo() << QStringLiteral("[TRACKS] #%1: gespeichert %2 m, gemeldet %3 m - verworfen").arg(trackId).arg(e->len).arg(trackLength);
        // Passt die mitgelieferte, gehoert die eigene nicht hierher (Testsender 22.12.): weg damit.
        const auto werk = m_builtin.constFind(trackId);
        return werk != m_builtin.cend() && std::abs(werk->len - trackLength) <= TRACK_LEN_TOL && loeschen(trackId)
               && laden(trackId, trackLength, outline);
    }
    outline.pts = e->pts;
    outline.done = true;
    outline.fest = !e->vorlaeufig;     // bekannt -> nicht mehr neu lernen
    ++outline.ver;
    if (m_anwenden)
        m_anwenden(*e);
    return true;
}

void TrackStore::sichern(int trackId, int trackLength, const TrackOutline& outline, bool vorlaeufig)
{
    if (trackId < 0 || outline.pts.isEmpty())
        return;
    // Drehung, Boxengasse und gemessene Raender der alten Kontur behalten.
    TrackEntry e;
    if (const TrackEntry* alt = eintrag(trackId); alt && std::abs(alt->len - trackLength) <= TRACK_LEN_TOL)
        e = *alt;
    e.len = trackLength;
    e.pts = konturAufEineRunde(outline.pts, trackLength);
    e.vorlaeufig = vorlaeufig;
    if (m_pitOffen.contains(trackId)) {                // Boxengasse kam vor der Kontur
        e.pit = m_pitOffen.take(trackId);
        e.pitLerner = PIT_LERNER;
    }
    m_user.insert(trackId, e);
    speichern();
    qInfo() << QStringLiteral("[TRACKS] %1 gelernt und %4gespeichert (%2 Punkte, %3 m)").arg(trackInfo(trackId).name).arg(outline.pts.size()).arg(trackLength)
                   .arg(vorlaeufig ? QStringLiteral("vorlaeufig ") : QString());
}

void TrackStore::ausrichtungMerken(int trackId, int rot, bool flip)
{
    // ⚠ Nur bei einer BEKANNTEN Strecke. Nur mitgeliefert? Dann eine eigene
    // Kopie anlegen - die mitgelieferte steckt in der EXE.
    auto it = m_user.find(trackId);
    if (it == m_user.end()) {
        const auto vorlage = m_builtin.constFind(trackId);
        if (vorlage == m_builtin.cend())
            return;
        it = m_user.insert(trackId, *vorlage);   // samt Boxengasse und Raendern
    }
    if (it->rot && *it->rot == rot && it->flip && *it->flip == flip)
        return;
    it->rot = rot;
    it->flip = flip;
    speichern();
}

void TrackStore::boxengasseMerken(int trackId, const QList<QPointF>& pit)
{
    // Wie ausrichtungMerken: nur mitgeliefert -> eigene Kopie. Noch gar keine Kontur ->
    // merken, sichern() haengt sie an, sobald die erste Runde gelernt ist.
    if (trackId < 0 || pit.isEmpty())
        return;
    auto it = m_user.find(trackId);
    if (it == m_user.end()) {
        const auto vorlage = m_builtin.constFind(trackId);
        if (vorlage == m_builtin.cend()) {
            m_pitOffen.insert(trackId, pit);
            return;
        }
        it = m_user.insert(trackId, *vorlage);
    }
    it->pit = pit;
    it->pitLerner = PIT_LERNER;
    speichern();
    qInfo() << QStringLiteral("[TRACKS] Boxengasse %1 gelernt (%2 Punkte)").arg(trackInfo(trackId).name).arg(pit.size());
}

bool TrackStore::randMerken(int trackId, bool links, const QList<TrackPt>& rand)
{
    auto it = m_user.find(trackId);
    if (it == m_user.end()) {
        const auto vorlage = m_builtin.constFind(trackId);
        if (vorlage == m_builtin.cend())
            return false;
        it = m_user.insert(trackId, *vorlage);
    }
    (links ? it->randL : it->randR) = rand;
    speichern();
    qInfo() << QStringLiteral("[TRACKS] %1: %2 Rand eingemessen (%3 Punkte)")
                   .arg(trackInfo(trackId).name, links ? QStringLiteral("linker") : QStringLiteral("rechter"))
                   .arg(rand.size());
    return true;
}

bool TrackStore::loeschen(int trackId)
{
    if (m_user.remove(trackId) == 0)
        return false;
    speichern();
    return true;
}

void TrackStore::speichern()
{
    // Nur die SELBST gelernten. Der Name steht NUR fuer den Menschen drin, der
    // die Datei aufmacht - gelesen wird er nie (massgeblich ist trackInfo).
    QJsonObject raus;
    raus["fmt"] = TRACKS_FMT;
    for (auto it = m_user.cbegin(); it != m_user.cend(); ++it) {
        QJsonObject e;
        e["name"] = trackInfo(it.key()).name;
        e["len"] = it->len;
        if (it->vorlaeufig)
            e["vorlaeufig"] = true;
        if (it->rot)
            e["rot"] = *it->rot;
        if (it->flip)
            e["flip"] = *it->flip;
        QJsonArray pts;
        for (const TrackPt& p : it->pts)
            pts.append(QJsonArray{round1(p.x), round1(p.z), round4(p.frac), p.sector});
        e["pts"] = pts;
        if (!it->pit.isEmpty()) {
            QJsonArray pit;
            for (const QPointF& p : it->pit)
                pit.append(QJsonArray{round1(p.x()), round1(p.y())});
            e["pit"] = pit;
            e["pit_v"] = it->pitLerner;
        }
        for (const auto& [key, rand] : {std::pair<const char*, const QList<TrackPt>*>{"rand_l", &it->randL},
                                        std::pair<const char*, const QList<TrackPt>*>{"rand_r", &it->randR}}) {
            if (rand->isEmpty())
                continue;
            QJsonArray a;
            for (const TrackPt& p : *rand)
                a.append(QJsonArray{round1(p.x), round1(p.z), round4(p.frac)});
            e[QLatin1String(key)] = a;
        }
        raus[QString::number(it.key())] = e;
    }
    QSaveFile f(m_userPath);
    if (!f.open(QIODevice::WriteOnly)) {
        qWarning() << "[TRACKS] Speichern fehlgeschlagen:" << m_userPath;
        return;
    }
    f.write(QJsonDocument(raus).toJson(QJsonDocument::Compact));
    f.commit();
}

// ── TrackLearner ─────────────────────────────────────────────────────────────
void TrackLearner::refReset()
{
    m_ref = Ref{};
    m_buf.clear();
}

void TrackLearner::ansetzen(const LearnerCar& c, const QPointF& p, int tl)
{
    m_ref = Ref{};
    m_ref.idx = c.index;
    m_ref.startPt = m_ref.last = m_ref.pos = p;
    m_ref.meter = c.lapDistance;
    m_ref.tl = tl;
    m_buf = {TrackPt{p.x(), p.y(), rundenAnteil(c.lapDistance, tl), c.sector}};
}

void TrackLearner::sessionNeu()
{
    // ⚠ Bewusst anders als 0.2.6: main.py leerte hier IMMER die Karte. Bei einer
    // bekannten Strecke ("fest") blieb sie danach leer - fest sperrt das Lernen, und
    // dieselbe track_id loest keinen Streckenwechsel aus (Quali -> Rennen). Eine
    // fertige Kontur bleibt deshalb stehen, auch eine eben erst gelernte; wechselt die
    // Strecke wirklich, laedt das naechste Session-Paket ueber streckeGewechselt() die richtige.
    refReset();
    if (m_outline.done)
        return;
    m_outline.pts.clear();
    m_outline.done = false;
    ++m_outline.ver;
}

void TrackLearner::neuLernen()
{
    // ⚠ Die GESPEICHERTE muss der Aufrufer mit loeschen (TrackStore::loeschen),
    // sonst laedt sie sich beim naechsten Streckenwechsel sofort wieder.
    m_outline.pts.clear();
    m_outline.done = false;
    m_outline.fest = false;             // ab jetzt darf wieder gelernt werden
    ++m_outline.ver;
    refReset();
}

bool TrackLearner::streckeGewechselt(int trackId, int trackLength)
{
    // Kennen wir sie schon, steht die Karte sofort - ohne dass jemand erst eine
    // Runde fahren muss. Sonst leeren und lernen.
    refReset();
    if (m_store.laden(trackId, trackLength, m_outline))
        return true;
    m_outline.pts.clear();
    m_outline.done = false;
    m_outline.fest = false;
    ++m_outline.ver;
    return false;
}

void TrackLearner::learn(const QHash<int, QPointF>& carPos, const QList<LearnerCar>& cars, int tl, int trackId)
{
    // ⚠ Eine bekannte Strecke wird NICHT angefasst. Gelernt wird nur, was fehlt.
    if (m_outline.fest)
        return;

    const LearnerCar* ref = nullptr;
    if (m_ref.idx >= 0)
        for (const LearnerCar& c : cars)
            if (c.index == m_ref.idx) {
                ref = &c;
                break;
            }
    // m_driverStatus ist im Rennen unbrauchbar (fuer alle 2 = "in lap"), daher NUR
    // ueber in_pit/Position filtern. Die Boxengasse faellt ueber in_pit raus.
    const bool refOk = ref && carPos.contains(m_ref.idx) && !ref->inPit && !ref->dnf && !ref->dsq
        && m_ref.tl == tl;                      // Streckenlaenge kam nach
    if (!refOk) {
        // (Neu-)Wahl der Referenz: bestplatziertes Auto auf der Strecke. Nur der
        // PUFFER wird geleert - eine schon fertige Karte bleibt stehen.
        refReset();
        QList<const LearnerCar*> sorted;
        for (const LearnerCar& c : cars)
            sorted.append(&c);
        std::stable_sort(sorted.begin(), sorted.end(), [](const LearnerCar* a, const LearnerCar* b) {
            return (a->position > 0 ? a->position : 99) < (b->position > 0 ? b->position : 99);
        });
        for (const LearnerCar* c : sorted) {
            if (c->position > 0 && carPos.contains(c->index) && !c->inPit) {
                ansetzen(*c, carPos.value(c->index), tl);
                break;
            }
        }
        return;
    }

    // Track Limits waehrend DIESER Runde? Dann taugt sie nicht als Vorlage.
    if (ref->lapInvalid)
        m_ref.invalid = true;
    const QPointF p = carPos.value(m_ref.idx);
    // Fortschritt = Summe der Rundenmeter, ueber die Linie hinweg. Die Rundennummer hilft nicht:
    // im Zeitfahren bleibt sie stehen, und das Spiel versetzt das Auto (Start, "Runde neu
    // starten", Rueckblende). Dann passen Meter und Bewegung nicht zusammen -> neu ansetzen.
    if (tl > 0) {
        const double meter = std::remainder(ref->lapDistance - m_ref.meter, tl);
        if (!(std::abs(meter - QLineF(m_ref.pos, p).length()) <= SPRUNG_M)) {      // auch NaN
            ansetzen(*ref, p, tl);
            return;
        }
        m_ref.weg += meter;
        m_ref.meter = ref->lapDistance;
        m_ref.pos = p;
    }
    const double dx = p.x() - m_ref.last.x(), dz = p.y() - m_ref.last.y();
    const double step2 = dx * dx + dz * dz;
    if (step2 >= 25.0) {                          // >= 5 m seit dem letzten Punkt
        const double frac = rundenAnteil(ref->lapDistance, tl);
        m_buf.append(TrackPt{p.x(), p.y(), frac, ref->sector});
        m_ref.dist += std::sqrt(step2);
        m_ref.last = p;
    }

    // Schliessen: GENAU eine volle Runde. Ohne Streckenlaenge Rueckfall ueber Distanz und Naehe.
    bool closed = false;
    if (tl > 0) {
        closed = m_ref.weg >= tl && m_buf.size() > 60;
    } else {
        const double sx = p.x() - m_ref.startPt.x(), sz = p.y() - m_ref.startPt.y();
        if (m_ref.dist > 1000.0 && sx * sx + sz * sz < 900.0)
            closed = true;
    }
    // Notbremse ueber die GEFAHRENE Strecke, falls lap_distance stehen bleibt.
    if (!closed && tl > 0 && m_ref.dist > tl * 1.25)
        closed = true;

    if (!closed) {
        if (m_buf.size() > TRACK_PTS_MAX)           // Sicherheitsnetz: wegwerfen, neu ansetzen
            m_ref.idx = -1;
        return;
    }

    // Nach einer Runde ist man wieder am Startpunkt. Aus der Box gestartet nicht: deren Ausfahrt
    // liegt neben der Strecke (Imola 15 m, erst nach 200 m gleich) und gaebe einen Knick.
    const bool daneben = tl > 0 && std::hypot(p.x() - m_ref.startPt.x(), p.y() - m_ref.startPt.y()) > SCHLUSS_M;
    const bool sauber = rundeTaugt(m_buf, tl, m_ref.invalid) && !daneben;
    // Ohne Karte reicht so eine Runde vorlaeufig, auch mit Track Limits.
    if (sauber || (!m_outline.done && (m_ref.invalid || daneben) && rundeTaugt(m_buf, tl, false))) {
        m_outline.pts = m_buf;
        m_outline.done = true;
        ++m_outline.ver;
        m_store.sichern(trackId, tl, m_outline, !sauber);
    }
    // Ab hier die naechste Runde - Startpunkt ist der aktuelle.
    ansetzen(*ref, p, tl);
}

// ── PitLaneLearner ───────────────────────────────────────────────────────────
void PitLaneLearner::streckeGewechselt(int trackId, int trackLength)
{
    sessionNeu();
    const TrackEntry* e = m_store.eintrag(trackId);
    const bool passt = e && (trackLength <= 0 || std::abs(e->len - trackLength) <= TRACK_LEN_TOL);
    // Von einem aelteren Lerner (Stand < PIT_LERNER: nur der in_pit-Teil samt Schlenker in
    // die Box - Fabian 28.11.: "sieht komisch aus"; Garagen-Schlenker eines Ausgeschiedenen)
    // oder ohne Anschluss an die Strecke -> neu lernen.
    m_pit = passt && boxBekannt(*e) ? e->pit : QList<QPointF>{};
    ++m_ver;
}

void PitLaneLearner::sessionNeu()
{
    m_auto.clear();
    m_fahrt.clear();
    m_nurAuto = -1;
}

void PitLaneLearner::learn(const QHash<int, QPointF>& carPos, const QList<LearnerCar>& cars, int trackId)
{
    // Mit Kontur gehoeren Ein- und Ausfahrtsstrasse dazu: von da, wo das Auto die Strecke
    // verlaesst, bis es wieder drauf ist - in_pit gilt nur zwischen den Linien in der Gasse.
    // Ohne Kontur (Strecke noch nicht gelernt) nur der in_pit-Teil. Kopie: boxengasseMerken
    // aendert den Speicher.
    const TrackEntry* e = m_store.eintrag(trackId);
    const QList<TrackPt> kontur = e && e->pts.size() >= 10 ? e->pts : QList<TrackPt>{};
    auto aufStrecke = [&](QPointF q) { return abstandZurKontur(kontur, q) <= AUF_STRECKE_M; };

    for (const LearnerCar& c : cars) {
        const auto pos = carPos.constFind(c.index);
        if (pos == carPos.cend())
            continue;
        if (c.dnf || c.dsq) {
            // Ausgeschieden: faehrt in die Garage oder verschwindet - daraus keine Gasse
            // (Spa 29.11.: DNF 0,1 s nach der Einfahrt, der Garagen-Schlenker blieb drin).
            m_fahrt.remove(c.index);
            m_auto.remove(c.index);
            continue;
        }
        const QPointF p = pos.value();
        const bool drin = c.inPit;
        const bool bekannt = m_auto.contains(c.index);
        Auto& a = m_auto[c.index];
        const bool einfahrt = drin && bekannt && !a.drin;
        a.drin = drin;
        a.still = bekannt && QLineF(a.zuletzt, p).length() < 0.3 ? a.still + 1 : 0;
        a.zuletzt = p;

        if (einfahrt) {
            Fahrt neu;
            for (qsizetype k = a.spur.size() - 1; k >= 0 && !kontur.isEmpty(); --k) {
                neu.pts.prepend(a.spur[k]);        // Einfahrtsstrasse rueckwaerts
                if (aufStrecke(a.spur[k]))
                    break;
            }
            neu.pts.append(p);
            for (qsizetype k = 1; k < neu.pts.size(); ++k)
                neu.laenge += QLineF(neu.pts[k - 1], neu.pts[k]).length();
            m_fahrt[c.index] = neu;
        }
        if (a.spur.isEmpty() || QLineF(a.spur.last(), p).length() >= 4.0) {
            a.spur.append(p);
            if (a.spur.size() > SPUR_PUNKTE)
                a.spur.removeFirst();
        }
        if (einfahrt)
            continue;
        auto f = m_fahrt.find(c.index);
        if (f == m_fahrt.end())
            continue;
        const double schritt = QLineF(f->pts.last(), p).length();
        if (schritt > 300.0) {                             // Rueckblende/Teleport
            m_fahrt.erase(f);
            continue;
        }
        if (drin) {
            f->zurueck = 0;
            if (a.still == STILL_PROBEN)
                f->stopps.append(int(f->pts.size()) - 1);  // steht: Boxenstopp
            if (schritt >= 4.0) {
                f->pts.append(p);
                f->laenge += schritt;
            }
            continue;
        }
        // Aus der Gasse: weiter bis wieder auf der Strecke (Ausfahrtsstrasse).
        if (kontur.isEmpty()) {
            f->pts.append(p);
            f->laenge += schritt;
        } else {
            if (schritt >= 4.0) {
                f->pts.append(p);
                f->laenge += schritt;
                f->rausWeg += schritt;
                f->zurueck = aufStrecke(p) ? f->zurueck + 1 : 0;
            }
            if (f->zurueck < 3 && f->rausWeg <= 600.0)
                continue;
            if (f->zurueck >= 3)
                f->pts.resize(f->pts.size() - (f->zurueck - 1));   // endet am ersten Punkt auf der Strecke
        }
        if (m_nurAuto < 0 || c.index == m_nurAuto)           // Einmessen: nur das eigene Auto
            abschliessen(*f, trackId);
        m_fahrt.erase(f);
    }
}

void PitLaneLearner::abschliessen(Fahrt f, int trackId)
{
    // Die erste brauchbare Durchfahrt gilt - beim Einmessen ersetzt sie die alte.
    if ((!m_pit.isEmpty() && m_nurAuto < 0) || f.pts.size() < 2)
        return;
    // Boxenstopp: der Schlenker in die Box und wieder raus gehoert nicht zur Gasse.
    if (!f.stopps.isEmpty()) {
        QList<double> s{0.0};
        for (qsizetype i = 1; i < f.pts.size(); ++i)
            s.append(s.last() + QLineF(f.pts[i - 1], f.pts[i]).length());
        QList<QPointF> ohne;
        for (qsizetype i = 0; i < f.pts.size(); ++i) {
            bool nah = false;
            for (int k : std::as_const(f.stopps))
                nah = nah || std::abs(s[i] - s[k]) < STOPP_RAND_M;
            if (!nah || i == 0 || i == f.pts.size() - 1)
                ohne.append(f.pts[i]);
        }
        f.pts = ohne;
    }
    // Eine Boxengasse laeuft ziemlich gerade von der Ein- zur Ausfahrt - ein Umweg
    // (Garage in der Quali, Sprung) faellt raus.
    const double luft = QLineF(f.pts.first(), f.pts.last()).length();
    if (f.laenge >= 150.0 && f.laenge <= 2500.0 && f.pts.size() >= 20 && f.laenge <= luft * 1.8 + 100.0) {
        m_pit = f.pts;
        ++m_ver;
        m_nurAuto = -1;
        m_store.boxengasseMerken(trackId, m_pit);
    }
}

// ── EdgeLearner ──────────────────────────────────────────────────────────────
QString EdgeLearner::starten(bool links, int trackId, int trackLength, int playerIdx)
{
    if (playerIdx < 0 || playerIdx >= MAX_CARS)
        return QStringLiteral("Kein eigenes Auto: als Zuschauer geht das nicht.");
    const TrackEntry* e = m_store.eintrag(trackId);
    if (trackId < 0 || trackLength <= 0 || !e || std::abs(e->len - trackLength) > TRACK_LEN_TOL)
        return QStringLiteral("Die Strecke ist noch nicht gelernt: erst eine normale Runde fahren, bis die Karte steht.");
    m_seite = links ? 1 : -1;
    m_trackId = trackId;
    m_meldung.clear();
    neuAnsetzen();
    return {};
}

void EdgeLearner::abbrechen(const QString& warum)
{
    m_seite = 0;
    neuAnsetzen();
    m_meldung = warum;
}

QString EdgeLearner::schritt() const
{
    return m_seite > 0 ? QStringLiteral("links") : m_seite < 0 ? QStringLiteral("rechts") : QString();
}

void EdgeLearner::neuAnsetzen()
{
    m_startProg.reset();
    m_buf.clear();
    m_dist = 0.0;
    m_fortschritt = 0.0;
}

void EdgeLearner::learn(const QHash<int, QPointF>& carPos, const QList<LearnerCar>& cars, int playerIdx, int tl,
                        int trackId)
{
    if (!m_seite)
        return;
    if (trackId != m_trackId) {
        abbrechen(QStringLiteral("Strecke gewechselt, Messung abgebrochen."));
        return;
    }
    if (playerIdx < 0 || playerIdx >= MAX_CARS) {
        abbrechen(QStringLiteral("Kein eigenes Auto mehr (Zuschauer), Messung abgebrochen."));
        return;
    }
    const LearnerCar* ich = nullptr;
    for (const LearnerCar& c : cars)
        if (c.index == playerIdx) {
            ich = &c;
            break;
        }
    const auto pos = carPos.constFind(playerIdx);
    if (!ich || pos == carPos.cend() || tl <= 0)
        return;
    // In der Box oder vor der Linie (Ausfahrt, Start): die Runde beginnt danach neu.
    if (ich->inPit || ich->lapDistance < 0) {
        if (m_startProg)
            neuAnsetzen();
        return;
    }
    const QPointF p = pos.value();
    const double prog = ich->lapNum + ich->lapDistance / tl;
    const TrackPt punkt{p.x(), p.y(), round4(ich->lapDistance / tl), ich->sector};
    if (!m_startProg) {
        m_startProg = prog;
        m_buf = {punkt};
        m_last = p;
        return;
    }
    const double schritt = QLineF(m_last, p).length();
    if (schritt > 300.0 || prog < *m_startProg) {        // Rueckblende, Runde neu gestartet
        neuAnsetzen();
        return;
    }
    if (schritt >= 5.0) {
        m_buf.append(punkt);
        m_dist += schritt;
        m_last = p;
    }
    m_fortschritt = std::clamp(prog - *m_startProg, 0.0, 1.0);
    if (prog - *m_startProg < 1.0 || m_buf.size() <= 60) {
        if (m_dist > tl * 1.3 || m_buf.size() > TRACK_PTS_MAX) {
            m_meldung = QStringLiteral("Runde viel zu lang, neu angesetzt.");
            neuAnsetzen();
        }
        return;
    }
    if (!rundeTaugt(m_buf, tl, false)) {
        m_meldung = QStringLiteral("Die Runde passt nicht zur Streckenlaenge. Einfach weiterfahren, die naechste zaehlt.");
        neuAnsetzen();
        return;
    }
    const bool links = m_seite > 0;
    if (m_store.randMerken(trackId, links, m_buf)) {
        ++m_outline.ver;                                  // HUD laedt Kontur samt Raendern neu
        m_meldung = links ? QStringLiteral("Linker Rand gespeichert.") : QStringLiteral("Rechter Rand gespeichert.");
    } else {
        m_meldung = QStringLiteral("Speichern ging nicht: die Strecke ist nicht bekannt.");
    }
    m_seite = 0;
    neuAnsetzen();
}

}  // namespace kers::server
