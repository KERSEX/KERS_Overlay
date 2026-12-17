#include "highlights.h"

#include "constants.h"
#include "packets.h"
#include "race_state.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace kers::server {

namespace {

constexpr double PROBE_SEK = 0.25;
constexpr double VERLAUF_SEK = 10.0;
constexpr double FAHRT_KMH = 100.0;       // so schnell war das Auto vor dem Unfall ...
constexpr double STEHT_KMH = 40.0;        // ... und so langsam danach (keine Kurve im Kalender)
constexpr double EBENBUERTIG = 0.6;       // langsamer war der Ueberholte: Dreher oder Havarist, kein Duell
constexpr double UNFALL_SEK = 15.0;       // so lange erklaert ein Unfall, was danach passiert

bool rennen(const RaceState& st) { return st.session().type >= 15 && st.session().type <= 17; }

}  // namespace

void Highlights::leeren()
{
    m_verlauf.clear();
    m_verdacht.clear();
    m_offen.clear();
    m_unfall.clear();
    m_sc.clear();
}

void Highlights::merken(double t, int runde, const QString& text)
{
    m_offen.append({t, runde, text});
}

bool Highlights::warInBox(int idx) const
{
    const QList<Probe> v = m_verlauf.value(idx);
    return std::any_of(v.begin(), v.end(), [](const Probe& p) { return p.box; });
}

double Highlights::tempoUm(int idx, double t) const
{
    double tempo = 0.0, naechste = 1e9;
    for (const Probe& p : m_verlauf.value(idx)) {
        if (std::abs(p.t - t) < naechste) {
            naechste = std::abs(p.t - t);
            tempo = p.tempo;
        }
    }
    return tempo;
}

bool Highlights::hatFolgen(const RaceState& st, const Verdacht& v, int idx) const
{
    const Driver dr = st.drivers().value(idx);
    if (dr.in_pit || warInBox(idx))
        return false;
    double vorher = 0.0, danach = 1e9;
    for (const Probe& p : m_verlauf.value(idx)) {
        if (p.t <= v.t + 0.5)
            vorher = std::max(vorher, p.tempo);
        else
            danach = std::min(danach, p.tempo);
    }
    const int platz = idx == v.a ? v.platzA : v.platzB;
    return dr.dnf || (vorher > FAHRT_KMH && danach < STEHT_KMH) || (platz > 0 && dr.position - platz >= 3);
}

void Highlights::feed(int packetId, const QByteArray& d, const RaceState& st, double now)
{
    const int b = HEADER_SIZE + 4;
    const QString code = packetId == 3 ? QString::fromLatin1(d.mid(HEADER_SIZE, 4)) : QString();
    if (code == QLatin1String("SSTA"))
        leeren();
    if (!rennen(st))
        return;
    const QHash<int, Driver>& autos = st.drivers();
    const int runde = st.session().current_lap;

    if ((code == QLatin1String("OVTK") || code == QLatin1String("COLL")) && d.size() >= b + 2) {
        const int x = u8(d, b), y = u8(d, b + 1);
        if (x != y && autos.contains(x) && autos.contains(y)) {
            const Driver &a = autos[x], &o = autos[y];
            const bool kollision = code == QLatin1String("COLL");
            // Runde 1 und Safety Car: da wechseln die Plaetze ohne Kampf. Ein Sprung ueber mehrere
            // Plaetze ist keine Ueberholung, sondern eine neu sortierte Wertung.
            if (kollision ? m_regeln.kollision
                          : m_regeln.ueberholen && runde > 1 && st.session().safety_car_status == QLatin1String("none")
                                && std::abs(a.position - o.position) == 1) {
                // Geht es hin und her, zaehlt der letzte Wechsel
                m_verdacht.removeIf([&](const Verdacht& v) {
                    return v.kollision == kollision && ((v.a == x && v.b == y) || (v.a == y && v.b == x));
                });
                m_verdacht.append({kollision, x, y, now, runde, a.position, o.position});
            }
        }
    } else if (code == QLatin1String("RTMT") && m_regeln.kollision && d.size() >= b + 1) {
        const int x = u8(d, b);
        if (autos.contains(x) && !autos[x].in_pit && !autos[x].finished && !warInBox(x) && now - m_unfall.value(x, -1e12) > UNFALL_SEK)
            merken(now, runde, QStringLiteral("Ausfall: %1").arg(autos[x].name));
    } else if (code == QLatin1String("RDFL") && m_regeln.safetyCar) {
        merken(now, runde, QStringLiteral("Rote Flagge"));
    }

    if (packetId != 2)                                 // LapData: Plaetze, Box, Runde sind frisch
        return;
    const QString sc = st.session().safety_car_status;
    if (sc != m_sc) {
        if (m_regeln.safetyCar && (sc == QLatin1String("sc") || sc == QLatin1String("vsc")) && m_sc == QLatin1String("none"))
            merken(now, runde, sc == QLatin1String("sc") ? QStringLiteral("Safety Car") : QStringLiteral("Virtuelles Safety Car"));
        m_sc = sc;
    }
    for (const Driver& dr : autos) {
        QList<Probe>& v = m_verlauf[dr.index];
        if (!v.isEmpty() && now - v.last().t < PROBE_SEK)
            continue;
        v.append({now, static_cast<double>(dr.speed), dr.position, dr.in_pit});
        while (now - v.first().t > VERLAUF_SEK)
            v.removeFirst();
    }

    for (int i = 0; i < m_verdacht.size();) {
        const Verdacht v = m_verdacht.at(i);
        const Driver a = autos.value(v.a), o = autos.value(v.b);
        const double alter = now - v.t;
        bool fertig = false;
        if (v.kollision) {
            if (hatFolgen(st, v, v.a) || hatFolgen(st, v, v.b)) {
                // Derselbe Unfall, noch eine Beruehrung: einmal reicht
                if (v.t - m_unfall.value(v.a, -1e12) > UNFALL_SEK || v.t - m_unfall.value(v.b, -1e12) > UNFALL_SEK)
                    merken(v.t, v.runde, QStringLiteral("Unfall: %1 und %2").arg(a.name, o.name));
                m_unfall[v.a] = m_unfall[v.b] = v.t;
                fertig = true;
            }
            fertig = fertig || alter > FOLGEN_SEK;
        } else if (alter >= HAELT_SEK) {
            const auto faehrt = [](const Driver& x) { return !x.in_pit && !x.dnf && !x.dsq && !x.finished; };
            const bool duell = tempoUm(v.b, v.t) >= EBENBUERTIG * tempoUm(v.a, v.t)
                && v.t - m_unfall.value(v.b, -1e12) > UNFALL_SEK;
            if (faehrt(a) && faehrt(o) && !warInBox(v.a) && !warInBox(v.b) && duell && a.position > 0
                && a.position < o.position && a.position <= m_regeln.bisPlatz && a.laps_down == o.laps_down)
                merken(v.t, v.runde, QStringLiteral("%1 überholt %2 um P%3").arg(a.name, o.name).arg(a.position));
            fertig = true;
        }
        if (fertig)
            m_verdacht.removeAt(i);
        else
            ++i;
    }
}

QList<Highlights::Ereignis> Highlights::faellig(double now)
{
    if (m_offen.isEmpty() || now < m_offen.first().t + m_regeln.nachlauf || now < m_letzterClip + ABSTAND_SEK)
        return {};
    m_letzterClip = now;
    return std::exchange(m_offen, {});
}

}  // namespace kers::server
