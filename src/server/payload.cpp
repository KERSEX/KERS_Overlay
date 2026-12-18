#include "payload.h"

#include "constants.h"
#include "pyconv.h"
#include "jsonfile.h"

#include <QJsonArray>

#include <algorithm>
#include <cmath>
#include <optional>

namespace kers::server {

QJsonObject buildLivePayload(const RaceState& st, const QJsonObject& settings, const QJsonObject& regie)
{
    const SessionInfo& s = st.session();
    const QString prefix = formulaName(s.formula);
    QList<Driver> active;
    for (const Driver& d : st.drivers()) {
        if (d.position > 0 && (st.validParticipants().isEmpty() || st.validParticipants().contains(d.index)))
            active.append(d);
    }
    // Reihenfolge kommt vom Spiel (m_carPosition) - NICHT selbst nach best_lap sortieren.
    std::stable_sort(active.begin(), active.end(), [](const Driver& a, const Driver& b) { return a.position < b.position; });

    // Ueberrundungen: Fortschritt = Runde + Rundenanteil. Aus dem KONTINUIERLICHEN
    // Fortschritt gerechnet -> kein Flackern an der Start/Ziel-Linie. Nur im Rennen.
    const int tl = s.track_length;
    if (tl > 0 && !s.is_quali && !active.isEmpty()) {
        auto prog = [tl](const Driver& e) { return e.lap_num + std::max(0.0, e.lap_distance) / tl; };
        double lead = 0.0;
        for (const Driver& e : active)
            lead = std::max(lead, prog(e));
        for (Driver& e : active)
            e.laps_down = std::max(0, static_cast<int>(lead - prog(e)));
    } else {
        for (Driver& e : active)
            e.laps_down = 0;
    }

    QJsonArray drivers;
    for (const Driver& d : active) {
        QJsonObject o = d.toJson();
        if (d.name.isEmpty()) {
            QString team = teamName(d.team_id);
            if (team.isEmpty())
                team = d.team;
            o["name"] = buildFallbackName(team, d.race_number, prefix);
        }
        const auto p = st.carPos().constFind(d.index);
        if (p != st.carPos().cend())
            o["pos_xz"] = QJsonArray{p->x(), p->y()};
        // Ab 0.3.3 fuer die VirtualCam: Hoehe und Fahrtrichtung.
        const auto m = st.carMotion().constFind(d.index);
        if (m != st.carMotion().cend()) {
            o["pos_y"] = m->y;
            if (m->hasHeading)
                o["heading"] = std::round(m->heading * 1000.0) / 1000.0;
        }
        drivers.append(o);
    }

    // "Auf wen bin ich drauf": beim Zuschauen das beobachtete Auto, sonst das eigene.
    const int focus = (s.is_spectating && s.spectator_index != 255) ? s.spectator_index : st.playerIndex();
    const StartLights& sl = st.startLights();
    const double slAge = sl.t > 0 ? py::round(st.now() - sl.t, 2) : 9999;

    QJsonArray rc;
    for (const RaceControlMsg& m : st.raceControl())
        rc.append(QJsonObject{{"id", m.id}, {"type", m.type}, {"text", m.text}, {"lap", m.lap}, {"t", m.t}});
    QJsonArray fin;
    for (const QJsonObject& r : st.finalClassification())
        fin.append(r);
    QJsonObject quali;
    for (auto it = st.lastQuali().cbegin(); it != st.lastQuali().cend(); ++it)
        quali[it.key()] = it.value();

    QJsonObject out;
    out["drivers"] = drivers;
    out["connected"] = st.connected();
    QJsonObject sess = s.toJson();
    sess["pit_loss"] = st.boxenverlust().sek();          // was ein Stopp hier kostet (ab 0.3.6) ...
    sess["pit_loss_n"] = st.boxenverlust().stopps();    // ... aus so vielen gemessenen, 0 = Schaetzung
    if (st.motionTime() > 0)   // VirtualCam: wann die Positionen kamen (Zwischenbilder)
        sess["motion_t"] = std::round(st.motionTime() * 1000.0) / 1000.0;
    out["session"] = sess;
    out["race_control"] = rc;
    out["focus_index"] = focus;
    out["start_lights"] = QJsonObject{{"num", sl.num}, {"out", sl.out}, {"age", slAge}};
    out["final_classification"] = fin;
    out["quali_results"] = quali;
    out["settings"] = settings;
    out["udp"] = QJsonObject{{"got", st.rxFormat()}, {"want", EXPECTED_FORMAT}};
    out["regie"] = regie;
    return out;
}

QMap<int, double> pointsSystem(const QJsonObject& cfg)
{
    // "points_system": {"1": 25, "2": 18, ...} - Position -> Punkte, auch ueber P10
    // hinaus. Eine Liste [25, 18, ...] (Index 0 = P1) geht auch. Ungueltige
    // Eintraege fallen weg; bleibt nichts uebrig, gilt der Standard.
    QMap<int, double> t;
    const QJsonValue v = cfg.value("points_system");
    auto nehmen = [&t](int pos, const QJsonValue& p) {
        const auto d = py::toFloat(p);
        if (pos >= 1 && pos <= POINTS_MAX_POS && d && std::isfinite(*d) && *d >= 0)
            t[pos] = *d;
    };
    if (v.isObject()) {
        const QJsonObject o = v.toObject();
        for (auto it = o.begin(); it != o.end(); ++it) {
            bool ok = false;
            const int pos = it.key().trimmed().toInt(&ok);
            if (ok)
                nehmen(pos, it.value());
        }
    } else if (v.isArray()) {
        const QJsonArray a = v.toArray();
        for (int i = 0; i < a.size(); ++i)
            nehmen(i + 1, a.at(i));
    }
    return t;
}

QString wmName(const QJsonObject& fahrer, const QStringList& namen)
{
    const QString name = fahrer.value("name").toString();
    const QString ign = fahrer.value("in_game_name").toString();
    if (!ign.isEmpty() && namen.contains(ign))
        return ign;
    if (name.isEmpty() || namen.contains(name))
        return name;
    for (const QString& n : namen)
        if (n.contains(name, Qt::CaseInsensitive))
            return n;
    return QString();
}

QJsonObject calculateChampionship(const RaceState& st, const QString& champPath)
{
    // Gesamtpunkte = base_points + Punkte fuer die aktuelle Rennposition.
    bool ok = false;
    const QJsonObject cfg = json::readObject(champPath, &ok);
    if (!ok)
        return QJsonObject{{"title", ""}, {"standings", QJsonArray()}, {"teams", QJsonArray()}};
    // Eigene Punkteliste der Liga (ab 0.3.1) - ohne bleibt es bei 25-18-15-...
    const QMap<int, double> eigene = pointsSystem(cfg);
    // Die Liste gilt fuer ein ganzes Rennen; im Sprint zaehlt 8-7-6-... (ab 0.3.6)
    const bool sprint = st.session().is_sprint;
    // Dieses Rennen steckt schon in base_points ("Rennen uebernehmen"): nicht noch einmal zaehlen
    const bool gewertet = cfg.value("gewertet").toArray().contains(QString::number(st.sessionUid()));
    auto punkte = [&](int pos) -> double {
        if (gewertet)
            return 0.0;
        if (eigene.isEmpty() || sprint)
            return championshipPoints(pos, sprint);
        return eigene.value(pos, 0.0);
    };
    // Nach Auto-Index geordnet, damit der Teilstring-Abgleich immer denselben
    // Treffer liefert (QHash hat keine feste Reihenfolge).
    QList<int> idx = st.drivers().keys();
    std::sort(idx.begin(), idx.end());
    QMap<QString, int> live;
    QStringList namen;
    for (int i : idx) {
        const Driver& d = st.drivers()[i];
        const QString nm = d.name.trimmed();
        if (!nm.isEmpty() && d.position > 0) {
            if (!live.contains(nm))
                namen << nm;
            live[nm] = d.position;
        }
    }
    QList<QJsonObject> standings;
    for (const QJsonValue& v : cfg.value("drivers").toArray()) {
        const QJsonObject drv = v.toObject();
        const QString name = drv.value("name").toString();
        const double base = drv.value("base_points").toDouble();
        const int pos = live.value(wmName(drv, namen), 0);
        const double livePts = pos > 0 ? punkte(pos) : 0.0;
        QJsonObject sRow;
        sRow["name"] = name;
        sRow["team"] = drv.value("team").toString();
        sRow["base_points"] = base;
        sRow["live_points"] = livePts;
        sRow["total_points"] = base + livePts;
        if (pos > 0)
            sRow["live_position"] = pos;
        else
            sRow["live_position"] = QJsonValue::Null;
        standings.append(sRow);
    }
    std::stable_sort(standings.begin(), standings.end(), [](const QJsonObject& a, const QJsonObject& b) {
        const double ta = a.value("total_points").toDouble(), tb = b.value("total_points").toDouble();
        if (ta != tb)
            return ta > tb;
        return a.value("base_points").toDouble() > b.value("base_points").toDouble();
    });
    QJsonArray arr;
    for (const QJsonObject& r : standings)
        arr.append(r);

    // Team-WM (ab 0.3.1): Summe der Fahrer je Team. Ein Eintrag in "teams" der
    // Datei ersetzt die Basis-Summe - fuer Ligen, in denen Fahrer gewechselt haben
    // und die Fahrerpunkte nicht mehr zum Team passen.
    struct Team {
        QString name;
        double base = 0, live = 0;
        bool fest = false;
    };
    QList<Team> teams;
    auto teamFuer = [&teams](const QString& name) -> Team& {
        for (Team& t : teams)
            if (t.name.compare(name, Qt::CaseInsensitive) == 0)
                return t;
        teams.append(Team{name});
        return teams.last();
    };
    for (const QJsonValue& v : cfg.value("teams").toArray()) {
        const QJsonObject t = v.toObject();
        const QString name = t.value("name").toString().trimmed();
        const auto base = py::toFloat(t.value("base_points"));
        if (name.isEmpty() || !base || !std::isfinite(*base))
            continue;
        Team& team = teamFuer(name);
        team.base = *base;
        team.fest = true;
    }
    for (const QJsonObject& r : standings) {
        const QString name = r.value("team").toString().trimmed();
        if (name.isEmpty())
            continue;
        Team& team = teamFuer(name);
        if (!team.fest)
            team.base += r.value("base_points").toDouble();
        team.live += r.value("live_points").toDouble();
    }
    std::stable_sort(teams.begin(), teams.end(), [](const Team& a, const Team& b) {
        const double ta = a.base + a.live, tb = b.base + b.live;
        if (ta != tb)
            return ta > tb;
        return a.base > b.base;
    });
    QJsonArray teamArr;
    for (const Team& t : teams)
        teamArr.append(QJsonObject{{"team", t.name}, {"base_points", t.base}, {"live_points", t.live},
                                   {"total_points", t.base + t.live}});

    QJsonObject system;
    if (eigene.isEmpty()) {
        for (int p = 1; p <= 10; ++p)
            system[QString::number(p)] = championshipPoints(p);
    } else {
        for (auto it = eigene.begin(); it != eigene.end(); ++it)
            system[QString::number(it.key())] = it.value();
    }
    // Titel der Team-Ansicht: "teams_title" aus der Datei, sonst aus dem Titel
    // abgeleitet ("Fahrerwertung" -> "Teamwertung", "GFL WM" -> "GFL WM · Teams").
    const QString titel = cfg.value("title").toString(QStringLiteral("Championship"));
    QString teamTitel = cfg.value("teams_title").toString().trimmed();
    if (teamTitel.isEmpty()) {
        teamTitel = titel;
        if (teamTitel.contains(QLatin1String("Fahrer"), Qt::CaseInsensitive))
            teamTitel.replace(QLatin1String("Fahrer"), QLatin1String("Team"), Qt::CaseInsensitive);
        else
            teamTitel += QStringLiteral(" · Teams");
    }
    return QJsonObject{{"title", titel},
                       {"teams_title", teamTitel},
                       {"standings", arr},
                       {"teams", teamArr},
                       {"points_system", system},
                       {"custom_points", !eigene.isEmpty()}};
}

QJsonObject trackJson(RaceState& st)
{
    const TrackOutline& o = st.outline();
    TrackLearner& l = st.learner();
    const int tl = st.session().track_length;
    QJsonValue curProg = QJsonValue::Null;
    const auto ref = l.refIdx();
    if (ref && st.drivers().contains(*ref) && tl > 0) {
        const Driver& dd = st.drivers().value(*ref);
        curProg = py::round(dd.lap_num + dd.lap_distance / tl, 3);
    }
    // Lernfortschritt 0..1 - wie weit ist das Referenzauto auf seiner Runde?
    QJsonValue lernt = QJsonValue::Null;
    if (!curProg.isNull() && l.startProg())
        lernt = py::round(std::clamp(curProg.toDouble() - *l.startProg(), 0.0, 1.0), 3);
    QJsonArray pts;
    for (const TrackPt& p : o.pts)
        pts.append(QJsonArray{p.x, p.z, p.frac, p.sector});
    // Boxengasse: der gelernte Weg beginnt erst an der Einfahrtslinie - vorn und hinten
    // schraeg an die Kontur anschliessen (Abzweig ein Stueck davor, Einmuendung danach).
    QJsonArray pit;
    const QList<QPointF>& bg = st.boxengasse().punkte();
    const int n = int(o.pts.size());
    auto anschluss = [&](QPointF q, int richtung) -> std::optional<QPointF> {
        int best = -1;
        double bestD = 80.0;
        for (int i = 0; i < n; ++i) {
            const double d = std::hypot(o.pts[i].x - q.x(), o.pts[i].z - q.y());
            if (d < bestD) {
                bestD = d;
                best = i;
            }
        }
        if (best < 0)
            return std::nullopt;
        double weg = 0.0;
        for (int k = 0; k < n && weg < std::min(150.0, bestD * 2.5); ++k) {
            const int j = (best + richtung + n) % n;
            weg += std::hypot(o.pts[j].x - o.pts[best].x, o.pts[j].z - o.pts[best].z);
            best = j;
        }
        return QPointF(o.pts[best].x, o.pts[best].z);
    };
    if (bg.size() >= 2) {
        if (const auto a = anschluss(bg.first(), -1))
            pit.append(QJsonArray{py::round(a->x(), 1), py::round(a->y(), 1)});
        for (const QPointF& p : bg)
            pit.append(QJsonArray{py::round(p.x(), 1), py::round(p.y(), 1)});
        if (const auto b = anschluss(bg.last(), 1))
            pit.append(QJsonArray{py::round(b->x(), 1), py::round(b->y(), 1)});
    }
    QJsonObject dbg;
    dbg["ref_idx"] = ref ? QJsonValue(*ref) : QJsonValue::Null;
    dbg["start_prog"] = l.startProg() ? QJsonValue(*l.startProg()) : QJsonValue::Null;
    dbg["cur_prog"] = curProg;
    dbg["dist_m"] = static_cast<int>(std::lround(l.dist()));
    dbg["tl"] = tl;
    QJsonObject raus{{"pts", pts}, {"done", o.done}, {"ver", st.verBasis() + o.ver}, {"lernt", lernt},
                     {"punkte", o.pts.size()}, {"pit", pit}, {"pit_ver", st.verBasis() + st.boxengasse().ver()}, {"_dbg", dbg}};
    // Gemessene Raender (Strecke einmessen, ab 0.3.6) - die VirtualCam legt den Asphalt dazwischen.
    const SessionInfo& s = st.session();
    const TrackEntry* e = s.has_track_id ? st.tracks().eintrag(s.track_id) : nullptr;
    if (e && (tl <= 0 || std::abs(e->len - tl) <= TRACK_LEN_TOL)) {
        for (const auto& [key, rand] : {std::pair<const char*, const QList<TrackPt>*>{"rand_l", &e->randL},
                                        std::pair<const char*, const QList<TrackPt>*>{"rand_r", &e->randR}}) {
            if (rand->isEmpty())
                continue;
            QJsonArray a;
            for (const TrackPt& p : *rand)
                a.append(QJsonArray{p.x, p.z, p.frac});
            raus[QLatin1String(key)] = a;
        }
    }
    return raus;
}

QJsonObject tracksJson(const RaceState& st)
{
    const SessionInfo& s = st.session();
    QSet<int> ids;
    const TrackStore& ts = st.tracks();
    for (auto it = ts.user().cbegin(); it != ts.user().cend(); ++it)
        ids.insert(it.key());
    for (auto it = ts.builtin().cbegin(); it != ts.builtin().cend(); ++it)
        ids.insert(it.key());
    QList<int> sorted(ids.begin(), ids.end());
    std::sort(sorted.begin(), sorted.end());
    QJsonArray raus;
    for (int tid : sorted) {
        const bool eigen = ts.istEigen(tid);
        const TrackEntry* e = ts.eintrag(tid);
        const TrackInfo info = trackInfo(tid);
        QJsonObject r;
        r["id"] = tid;
        r["name"] = info.name;
        r["land"] = info.land;
        r["colors"] = QJsonArray::fromStringList(info.colors);
        r["len"] = e->len;
        r["raender"] = !e->randL.isEmpty() && !e->randR.isEmpty();
        r["box"] = boxBekannt(*e);
        r["pts"] = e->pts.size();
        r["rot"] = e->rot ? QJsonValue(*e->rot) : QJsonValue::Null;
        r["flip"] = e->flip ? QJsonValue(*e->flip) : QJsonValue::Null;
        r["quelle"] = eigen ? QStringLiteral("eigen") : QStringLiteral("mitgeliefert");
        r["aktiv"] = s.has_track_id && tid == s.track_id;
        raus.append(r);
    }
    QJsonArray fehlt;
    for (int tid : STRECKEN_IM_SPIEL) {
        const TrackInfo info = trackInfo(tid);
        if (!ids.contains(tid))
            fehlt.append(QJsonObject{{"id", tid}, {"name", info.name}, {"land", info.land}, {"colors", QJsonArray::fromStringList(info.colors)}});
    }
    QJsonObject out;
    out["tracks"] = raus;
    out["fehlt"] = fehlt;
    out["aktuell"] = s.has_track_id ? QJsonValue(s.track_id) : QJsonValue::Null;
    out["aktuell_name"] = s.has_track_id ? trackInfo(s.track_id).name : QString();
    return out;
}

QJsonObject lapPositionsJson(const RaceState& st)
{
    QJsonObject meta;
    for (const Driver& d : st.drivers())
        if (st.validParticipants().isEmpty() || st.validParticipants().contains(d.index))
            meta[QString::number(d.index)] = QJsonObject{{"name", d.name}, {"team", d.team}};
    QJsonObject laps;
    for (auto it = st.lapPositions().cbegin(); it != st.lapPositions().cend(); ++it) {
        QJsonObject row;
        for (auto c = it.value().cbegin(); c != it.value().cend(); ++c)
            row[QString::number(c.key())] = c.value();
        laps[QString::number(it.key())] = row;
    }
    return QJsonObject{{"laps", laps}, {"drivers", meta}};
}

}  // namespace kers::server
