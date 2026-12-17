#include "pit_loss.h"

#include "jsonfile.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <utility>

namespace kers::server {

namespace {

constexpr double MARKE = 50.0;                   // m

double median(QList<double> v)
{
    std::sort(v.begin(), v.end());
    const qsizetype n = v.size();
    return n % 2 ? v.at(n / 2) : (v.at(n / 2 - 1) + v.at(n / 2)) / 2;
}

}  // namespace

PitLoss::PitLoss(const QString& datei)
    : m_datei(datei)
{
    const QJsonObject o = json::readObject(datei);
    for (auto it = o.begin(); it != o.end(); ++it)
        for (const QJsonValue& v : it.value().toArray())
            if (const double s = v.toDouble(); s >= 10 && s <= 45)
                m_werte[it.key().toInt()].append(s);
}

void PitLoss::strecke(int trackId, int laenge)
{
    if (trackId == m_track && laenge == m_laenge)
        return;
    m_track = trackId;
    m_laenge = laenge;
    sessionNeu();
}

void PitLoss::sessionNeu()
{
    m_autos.clear();
    m_gelb = -1;
}

double PitLoss::sek() const
{
    const QList<double> w = m_werte.value(m_track);
    return w.isEmpty() ? VORGABE : std::round(median(w) * 10) / 10;
}

void PitLoss::feed(int idx, int runde, double dist, bool inBox, double stand, bool gruen, double t)
{
    // ⚠ So herum gefragt, weil NaN bei jedem Vergleich "falsch" ergibt - sonst bliebe es haengen
    if (m_laenge < 1000 || runde < 1 || !(dist >= 0 && dist <= m_laenge + MARKE) || !(t >= 0 && t < 1e6))
        return;
    m_gelb = gruen ? std::min(m_gelb, t) : t;                   // min: nach einer Rueckblende nicht in der Zukunft
    const double l = m_laenge;
    const auto marke = [l](double weg) { return static_cast<int>(std::fmod(weg, l) / MARKE); };
    // Die naechste Marke hinter `weg`; jede Runde beginnt wieder bei 0.
    const auto naechste = [l](double weg) {
        const double runden = std::floor(weg / l) * l;
        return std::min(runden + (std::floor((weg - runden) / MARKE) + 1) * MARKE, runden + l);
    };

    Auto& a = m_autos[idx];
    const double weg = (runde - 1.0) * l + dist, neu = weg - a.weg;
    if (a.t < 0 || t < a.t || neu < -MARKE || neu > 300) {      // erste Probe, Rueckblende, Luecke
        a = Auto{};
        a.marken.fill(-1, static_cast<qsizetype>(l / MARKE) + 1);
        a.weg = weg;
    } else if (neu > 0) {
        for (double x = naechste(a.weg); x <= weg; x = naechste(x)) {
            const double tx = a.t + (x - a.weg) / neu * (t - a.t);
            a.marken[marke(x)] = tx;
            if (a.bis >= 0 && x >= a.bis) {
                a.bis = -1;
                messen(a, marke(x), tx);
            }
        }
        a.weg = weg;
    }
    if (inBox) {
        if (!a.inBox) {
            a.einfahrt = weg;
            a.stand = 0;
            a.bis = -1;
        }
        a.stand = std::max(a.stand, stand);
        a.boxT = t;
    } else if (a.inBox && a.einfahrt > VOR) {
        a.von = marke(a.einfahrt - VOR);
        a.vonT = a.marken.at(a.von);
        a.bis = weg + NACH;
    }
    a.inBox = inBox;
    a.t = t;
}

void PitLoss::messen(const Auto& a, int bis, double t)
{
    if (a.vonT <= m_gelb || a.vonT < 0)
        return;
    QList<double> andere;
    for (const Auto& b : std::as_const(m_autos)) {
        const double v = b.marken.at(a.von), e = b.marken.at(bis);
        const bool warInBox = b.boxT >= v && b.boxT <= e;       // auch der Stopper selbst
        if (v > m_gelb && v >= 0 && e > v && e - v < 90 && !warInBox)
            andere.append(e - v);
    }
    if (andere.size() < 3)
        return;
    const double s = t - a.vonT - median(andere) - (a.stand - STAND);
    if (s < 10 || s > 45)                                       // Dreher, langsam mit Schaden ...
        return;
    QList<double>& w = m_werte[m_track];
    w.append(std::round(s * 10) / 10);
    while (w.size() > MERKEN)
        w.removeFirst();
    qInfo().noquote() << QStringLiteral("[BOX] Stopp kostete %1 s, Median %2 s aus %3").arg(s, 0, 'f', 1).arg(sek()).arg(w.size());
    QJsonObject o;
    for (auto it = m_werte.cbegin(); it != m_werte.cend(); ++it) {
        QJsonArray l;
        for (double x : it.value())
            l.append(x);
        o[QString::number(it.key())] = l;
    }
    if (!json::writeObject(m_datei, o))
        qWarning().noquote() << "[BOX] nicht schreibbar:" << m_datei;
}

}  // namespace kers::server
