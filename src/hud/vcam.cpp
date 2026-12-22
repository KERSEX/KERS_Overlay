#include "vcam.h"

#include "extras.h"
#include "models.h"
#include "theme.h"
#include "vcam_mesh.h"

#include <QJsonArray>

#include <algorithm>
#include <cmath>

namespace kers::hud {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr double ENG_S = 0.5;          // so eng ist ein Kampf fuer Onboard/Heck
constexpr float GEGNER_MAX_M = 70.f;   // so weit um das Kamera-Auto herum muss ein Gegner ins Bild
// Unfall-Wiederholung erst so viel spaeter - faehrt er bis dahin in die Box, war es nur
// das Bremsen fuer die Einfahrt (Spa: Einfahrtsstrasse ~8 s bis zur Linie).
constexpr double UNFALL_WARTE_S = 8.0;
constexpr double BILD_B = 478.0;       // Bildgroesse in VirtualCam.qml (Schilder-Masse)
constexpr double BILD_H = 269.0;

const VcCar* finde(const QList<VcCar>& autos, int idx)
{
    for (const VcCar& c : autos)
        if (c.idx == idx)
            return &c;
    return nullptr;
}

/// Wie viel ein Platz wert ist: P1 25 Punkte, dann je Platz 1,25 weniger.
double platzWert(int p)
{
    return p > 0 ? std::max(0.0, 25.0 * (1.0 - (p - 1) / 20.0)) : 0.0;
}

double winkelDiff(double a, double b)
{
    double d = a - b;
    while (d > PI)
        d -= 2 * PI;
    while (d < -PI)
        d += 2 * PI;
    return d;
}

QVector3D vorwaerts(double kurs)
{
    return QVector3D(float(std::sin(kurs)), 0.f, float(std::cos(kurs)));
}

/// Rundenanteil von `von` bis `nach` in Fahrtrichtung (0..1).
double voraus(double von, double nach)
{
    const double d = nach - von;
    return d - std::floor(d);
}

}  // namespace

// ── Auto-Regie ───────────────────────────────────────────────────────────────
void VcDirector::setSpielkamera(const QString& art)
{
    // Geschaetzt - das Spiel sagt nicht, was seine Kamera zeigt. Lieber zu viel sperren.
    // Fabian 29.11.: "deutlich kleiner" (vorher 300/300/150, 300/80/100, 250/40/50).
    sperren = art != QLatin1String("ignorieren");
    if (art == QLatin1String("onboard")) {               // Cockpit/T-Kamera: nach vorn, hinten nur die Spiegel
        sichtVorM = 100;
        sichtHintenM = 15;
        sichtLuftM = 25;
    } else if (art == QLatin1String("verfolger")) {      // Verfolger/Heli des Spiels: kaum nach hinten
        sichtVorM = 120;
        sichtHintenM = 30;
        sichtLuftM = 40;
    } else {                                             // TV-Kameras: rundum
        sichtVorM = 120;
        sichtHintenM = 120;
        sichtLuftM = 60;
    }
}

void VcDirector::reset()
{
    m_motiv = VcMotiv{};
    m_seit = 0;
    m_platz.clear();
    m_manoever.clear();
    m_frisch.clear();
    m_gesperrt.clear();
    m_gaps.clear();
}

bool VcDirector::sichtbar(const VcCar& c, const VcCar* fokus, double streckeM, bool warGesperrt) const
{
    if (!sperren || !fokus)
        return false;
    if (c.idx == fokus->idx)
        return true;
    // Raum, nicht Rennposition: ein Ueberrundeter neben dem Fokus ist genauso im Bild.
    const double f = warGesperrt ? freiFaktor : 1.0;
    if ((c.p - fokus->p).length() < sichtLuftM * f)
        return true;
    if (streckeM > 0) {
        double d = std::fmod(c.lapDist - fokus->lapDist, streckeM);   // > 0: vor dem Fokus-Auto
        if (d > streckeM / 2)
            d -= streckeM;
        else if (d < -streckeM / 2)
            d += streckeM;
        if (d >= 0 ? d < sichtVorM * f : -d < sichtHintenM * f)
            return true;
    }
    return false;
}

void VcDirector::merkeUeberholen(const QList<VcCar>& autos, double nowMs, double streckeM)
{
    // Positionstausch zweier Autos: A war hinter B, jetzt hat A Bs alten Platz und
    // B den von A. Boxenstopps ausgenommen - dort verliert einer viele Plaetze auf
    // einmal, ohne dass irgendwo ueberholt wurde.
    // Ausserdem nur nah beieinander auf der Strecke (Strafen, Rueckblenden und
    // Ausfaelle tauschen auch Plaetze) und nicht unter SC/VSC/Start.
    m_frisch.clear();
    for (const VcCar& a : autos) {
        const int vorher = m_platz.value(a.idx, 0);
        if (!kaempfe || vorher <= 0 || a.pos <= 0 || a.pos >= vorher || a.inPit || a.imZiel)
            continue;
        for (const VcCar& b : autos) {
            if (b.idx == a.idx || b.inPit || b.imZiel || m_platz.value(b.idx, 0) != a.pos || b.pos != vorher)
                continue;
            double d = std::abs(a.lapDist - b.lapDist);
            if (streckeM > 0) {
                d = std::fmod(d, streckeM);
                d = std::min(d, streckeM - d);
            }
            if (d < 60) {
                m_manoever.append({a.idx, b.idx, a.pos, nowMs});
                m_frisch.append(m_manoever.last());
            }
        }
    }
    m_platz.clear();
    for (const VcCar& c : autos)
        m_platz.insert(c.idx, c.pos);
    m_manoever.erase(std::remove_if(m_manoever.begin(), m_manoever.end(),
                                    [nowMs](const Manoever& m) { return nowMs - m.t > UEBERHOL_MS; }),
                     m_manoever.end());
}

void VcDirector::merkeAbstaende(const QList<VcCar>& autos, double nowMs)
{
    // Alle 0,5 s je Auto Abstand und Platz - daraus "rueckt naeher" (12 s Verlauf).
    QSet<int> da;
    for (const VcCar& c : autos) {
        da.insert(c.idx);
        QList<GapProbe>& g = m_gaps[c.idx];
        if (!g.isEmpty() && nowMs - g.last().t < 500)
            continue;
        g.append({nowMs, c.gapAhead, c.pos});
        while (!g.isEmpty() && nowMs - g.first().t > 12000)
            g.removeFirst();
    }
    for (auto it = m_gaps.begin(); it != m_gaps.end();)
        it = da.contains(it.key()) ? std::next(it) : m_gaps.erase(it);
}

bool VcDirector::rueckt(int idx, double gapJetzt, int pos, double nowMs) const
{
    // Vor 6-10 s auf demselben Platz mindestens 0,15 s weiter weg: der Angriff kommt.
    for (const GapProbe& g : m_gaps.value(idx))
        if (nowMs - g.t >= 6000 && nowMs - g.t <= 10000 && g.pos == pos && g.gap - gapJetzt >= 0.15)
            return true;
    return false;
}

QList<QPair<double, VcMotiv>> VcDirector::kandidaten(const QList<VcCar>& autos, const QSet<int>& gesperrt,
                                                     bool quali, double streckeM, double nowMs) const
{
    // Punkte = wie spannend: Art + Platz (P1 25, dann je Platz 1,25 weniger) + wie eng
    // + ob der Abstand schrumpft. Ein Kampf um P3 schlaegt so einen gleich engen um P15.
    QList<QPair<double, VcMotiv>> k;
    auto frei = [&](int idx) { return !gesperrt.contains(idx) && finde(autos, idx); };

    QList<VcCar> nachPlatz = autos;
    std::stable_sort(nachPlatz.begin(), nachPlatz.end(),
                     [](const VcCar& a, const VcCar& b) { return a.pos < b.pos; });
    // Runde 1: der Streamer ist ohnehin vorn - die Kamera gehoert ins Feld ab P10
    // (Fabian 29.11.). Ist dort keiner frei, doch das ganze Feld.
    const bool nurFeld = start && !quali
                         && std::any_of(nachPlatz.cbegin(), nachPlatz.cend(),
                                        [&](const VcCar& c) { return c.pos >= START_AB_PLATZ && frei(c.idx); });
    if (nurFeld)
        nachPlatz.erase(std::remove_if(nachPlatz.begin(), nachPlatz.end(),
                                       [](const VcCar& c) { return c.pos < START_AB_PLATZ; }),
                        nachPlatz.end());

    if (quali) {
        // Schnelle Runden: wer am weitesten ist, kommt zuerst ins Ziel.
        for (const VcCar& c : nachPlatz)
            if (c.hotlap && frei(c.idx))
                k.append({40.0 + 15.0 * (streckeM > 0 ? std::clamp(c.lapDist / streckeM, 0.0, 1.0) : 0.0),
                          VcMotiv{VcMotiv::Hotlap, {c.idx}, c.pos}});
    } else if (kaempfe) {
        for (const Manoever& m : m_manoever)
            if (frei(m.vorn) && frei(m.hinten) && (!nurFeld || m.platz >= START_AB_PLATZ))
                k.append({55.0 + platzWert(m.platz), VcMotiv{VcMotiv::Ueberholen, {m.vorn, m.hinten}, m.platz}});

        // Kampfgruppen: aufeinanderfolgende Plaetze mit weniger als KAMPF_S Abstand.
        for (int i = 0; i < nachPlatz.size();) {
            int j = i, engster = -1;
            double eng = 99;
            while (j + 1 < nachPlatz.size() && nachPlatz[j + 1].pos == nachPlatz[j].pos + 1
                   && nachPlatz[j + 1].gapAhead > 0 && nachPlatz[j + 1].gapAhead < KAMPF_S
                   && !nachPlatz[j].inPit && !nachPlatz[j + 1].inPit
                   && !nachPlatz[j].imZiel && !nachPlatz[j + 1].imZiel) {
                if (nachPlatz[j + 1].gapAhead < eng) {
                    eng = nachPlatz[j + 1].gapAhead;
                    engster = j + 1;
                }
                ++j;
            }
            if (j > i) {
                VcMotiv m{VcMotiv::Kampf, {}, nachPlatz[i].pos};
                bool ok = true;
                for (int x = i; x <= j; ++x) {
                    m.autos.append(nachPlatz[x].idx);
                    ok = ok && frei(nachPlatz[x].idx);
                }
                if (ok) {
                    const VcCar& h = nachPlatz[engster];
                    double p = 25.0 + 30.0 * std::clamp(1.0 - eng / KAMPF_S, 0.0, 1.0) + platzWert(nachPlatz[i].pos);
                    if (rueckt(h.idx, h.gapAhead, h.pos, nowMs))
                        p += 12;
                    if (m.autos.size() >= 3)
                        p += 5;
                    k.append({p, m});
                }
            }
            i = j + 1;
        }
    }
    if (!quali) {
        for (const VcCar& c : nachPlatz)
            if (c.inPit && !c.imZiel && frei(c.idx))
                k.append({30.0 + 0.6 * platzWert(c.pos), VcMotiv{VcMotiv::Box, {c.idx}, c.pos}});
        for (const VcCar& c : nachPlatz) {
            if (frei(c.idx)) {
                k.append({10.0 + platzWert(c.pos),
                          VcMotiv{c.pos == 1 ? VcMotiv::Fuehrender : VcMotiv::Fahrer, {c.idx}, c.pos}});
                break;
            }
        }
    }
    std::stable_sort(k.begin(), k.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    return k;
}

bool VcDirector::gueltig(const VcMotiv& m, const QList<VcCar>& autos, const QSet<int>& gesperrt, bool,
                         double nowMs) const
{
    if (m.art == VcMotiv::Keins)
        return false;
    QList<const VcCar*> cs;
    for (int idx : m.autos) {
        const VcCar* c = finde(autos, idx);
        if (!c || gesperrt.contains(idx))
            return false;          // weg oder jetzt im Spielbild -> sofort weg
        cs.append(c);
    }
    switch (m.art) {
    case VcMotiv::Kampf:
        // Nach der AKTUELLEN Reihenfolge pruefen - nach einem Ueberholen ist es derselbe Kampf.
        if (!kaempfe)
            return false;
        std::sort(cs.begin(), cs.end(), [](const VcCar* a, const VcCar* b) { return a->pos < b->pos; });
        for (int i = 1; i < cs.size(); ++i)
            if (cs[i]->pos != cs[i - 1]->pos + 1 || cs[i]->inPit || cs[i - 1]->inPit || cs[i]->imZiel || cs[i - 1]->imZiel
                || cs[i]->gapAhead > KAMPF_S + 0.5)
                return false;
        return true;
    case VcMotiv::Ueberholen: return kaempfe && nowMs - m_seit < HALT_MIN_MS;
    case VcMotiv::Box: return cs.first()->inPit;
    case VcMotiv::Hotlap: return cs.first()->hotlap;
    case VcMotiv::Fuehrender: return cs.first()->pos == 1;
    default: return true;
    }
}

VcMotiv VcDirector::waehle(const QList<VcCar>& autos, int focus, bool quali, double streckeM, double nowMs)
{
    merkeUeberholen(autos, nowMs, streckeM);
    merkeAbstaende(autos, nowMs);

    // Fokus unbekannt (Index 255) -> man weiss nicht, was im Spielbild ist. Dann
    // lieber gar nichts zeigen (Keins = Bild-im-Bild aus). Beim Ignorieren egal.
    const VcCar* fokus = finde(autos, focus);
    if (!fokus && sperren) {
        m_gesperrt.clear();
        if (m_motiv.art != VcMotiv::Keins) {
            m_motiv = VcMotiv{};
            m_seit = nowMs;
        }
        return m_motiv;
    }
    QSet<int> gesperrt;
    for (const VcCar& c : autos)
        if (sichtbar(c, fokus, streckeM, m_gesperrt.contains(c.idx)))
            gesperrt.insert(c.idx);
    m_gesperrt = gesperrt;

    // Ueberholen im gerade gezeigten Kampf: nur die Unterschrift wechselt (die Plaetze
    // aendern sich erst NACH dem Manoever - als neues Motiv kaeme es zu spaet).
    if (m_motiv.art == VcMotiv::Kampf) {
        for (const Manoever& m : m_manoever) {
            if (m.t >= nowMs && m_motiv.autos.contains(m.vorn) && m_motiv.autos.contains(m.hinten)
                && !gesperrt.contains(m.vorn) && !gesperrt.contains(m.hinten)) {
                m_motiv = VcMotiv{VcMotiv::Ueberholen, {m.vorn, m.hinten}, m.platz};
                m_seit = nowMs;
                return m_motiv;
            }
        }
    }

    const auto k = kandidaten(autos, gesperrt, quali, streckeM, nowMs);
    const double gehalten = nowMs - m_seit;
    double punkteJetzt = -1e9;
    for (const auto& [p, m] : k)
        if (m == m_motiv)
            punkteJetzt = p;

    // Nichts frei (alle im Spielbild) -> Keins, das Bild geht aus.
    VcMotiv neu = m_motiv;
    if (!gueltig(m_motiv, autos, gesperrt, quali, nowMs)) {
        neu = k.isEmpty() ? VcMotiv{} : k.first().second;
    } else if (gehalten >= HALT_MIN_MS && !k.isEmpty()) {
        if (k.first().first > punkteJetzt + WECHSEL_PUNKTE) {
            neu = k.first().second;
        } else if (gehalten >= HALT_MAX_MS) {
            for (const auto& [p, m] : k) {
                if (m != m_motiv) {
                    neu = m;
                    break;
                }
            }
        }
    }
    if (neu != m_motiv) {
        m_motiv = neu;
        m_seit = nowMs;
    }
    return m_motiv;
}

int vcFokus(VcMotiv::Art art, int anzahl)
{
    return art == VcMotiv::Kampf && anzahl >= 2 ? 1 : 0;
}

int vcKameraTraeger(bool heck, int fokus, int anzahl)
{
    if (heck)
        return fokus + 1 < anzahl ? fokus : std::max(0, fokus - 1);
    return fokus > 0 ? fokus : std::max(0, std::min(anzahl - 1, fokus + 1));
}

QString vcAutoKamera(VcMotiv::Art art, int schnitt, bool kurveNah, bool tvNah, bool eng)
{
    if (art == VcMotiv::Box)
        return schnitt % 2 ? QStringLiteral("vogel") : QStringLiteral("heli");
    if (kurveNah && tvNah)
        return QStringLiteral("tv");                    // vor/in der Kurve: die TV-Kamera dort
    // Gerade (Fabian: "auf der Geraden eher auch mal Heli"). Im engen Kampf zeigt die
    // Onboard des Angreifers den Vordermann, die Heckkamera des Vorderen den Angreifer.
    static const QStringList kampfEng = {"heli", "onboard", "tv", "heck"};
    static const QStringList kampf = {"heli", "verfolger", "tv"};
    static const QStringList runde = {"verfolger", "heli", "onboard", "tv"};
    static const QStringList fahrer = {"heli", "verfolger", "tv", "onboard"};
    const QStringList& folge = (art == VcMotiv::Kampf || art == VcMotiv::Ueberholen) ? (eng ? kampfEng : kampf)
                               : art == VcMotiv::Hotlap                               ? runde
                                                                                      : fahrer;
    const int i = std::max(0, schnitt) % int(folge.size());
    if (folge.at(i) == QLatin1String("tv") && !tvNah)
        return folge.at((i + 1) % folge.size());       // keine TV-Kamera in Reichweite
    return folge.at(i);
}

// ── Kurven und TV-Kameras ────────────────────────────────────────────────────
QList<VcKurve> vcKurven(const QList<QVector3D>& p)
{
    // Kruemmung je Punkt ueber +-20 m (Richtungsaenderung / Weg). Kurve = Radius unter
    // ~180 m; ein Richtungswechsel (Schikane) beginnt eine neue.
    QList<VcKurve> raus;
    const int n = int(p.size());
    if (n < 20)
        return raus;
    double gesamt = 0;
    for (int i = 0; i < n; ++i)
        gesamt += (p[(i + 1) % n] - p[i]).length();
    const int k = std::max(1, int(std::lround(20.0 / std::max(0.5, gesamt / n))));
    QVector<double> kappa(n, 0.0);
    QVector<bool> links(n, false);
    for (int i = 0; i < n; ++i) {
        QVector3D a = p[i] - p[(i - k + n) % n], b = p[(i + k) % n] - p[i];
        a.setY(0);
        b.setY(0);
        const double la = a.length(), lb = b.length();
        if (la < 1e-3 || lb < 1e-3)
            continue;
        const double c = std::clamp(double(QVector3D::dotProduct(a, b)) / (la * lb), -1.0, 1.0);
        kappa[i] = std::acos(c) / ((la + lb) / 2.0);
        links[i] = a.z() * b.x() - a.x() * b.z() > 0;     // wie links() in vcam_mesh.cpp
    }
    const double schwelle = 1.0 / 180.0;
    int start = -1;
    for (int i = 0; i < n && start < 0; ++i)
        if (kappa[i] < schwelle)
            start = i;
    if (start < 0)
        return raus;                                   // nur Kurve (Kreis) - keine einzelne
    int s = 1;
    while (s <= n) {
        const int i = (start + s) % n;
        if (kappa[i] < schwelle) {
            ++s;
            continue;
        }
        VcKurve kv;
        kv.von = kv.bis = kv.scheitel = i;
        int laenge = 0;
        while (s <= n) {
            const int j = (start + s) % n;
            if (kappa[j] < schwelle || links[j] != links[i])
                break;
            if (kappa[j] > kappa[kv.scheitel])
                kv.scheitel = j;
            kv.bis = j;
            ++laenge;
            ++s;
        }
        kv.links = links[kv.scheitel];
        if (laenge >= 2)
            raus.append(kv);
    }
    return raus;
}

QList<VcTvCam> vcTvKameras(const QList<QVector3D>& p, const QList<double>& fracs, const QList<VcKurve>& kurven,
                           double maxAbstandM)
{
    QList<VcTvCam> cams;
    const int n = int(p.size());
    if (n < 10)
        return cams;
    QVector<double> weg(n + 1, 0.0);                  // Weg entlang der Kontur
    for (int i = 0; i < n; ++i)
        weg[i + 1] = weg[i] + (p[(i + 1) % n] - p[i]).length();
    const double L = weg[n];
    const int k = std::max(1, int(std::lround(30.0 / std::max(1.0, L / n))));   // ~30 m Hebel
    auto linksVon = [&](int i) {
        QVector3D t = p[(i + k) % n] - p[(i - k + n) % n];
        t.setY(0);
        t.normalize();
        return QVector3D(t.z(), 0, -t.x());
    };
    auto wegVon = [&](int a, int b) {                  // a -> b in Fahrtrichtung
        const double d = weg[b] - weg[a];
        return d < 0 ? d + L : d;
    };
    auto indexBei = [&](double w) {
        w = std::fmod(w, L);
        return std::clamp(int(std::upper_bound(weg.begin(), weg.begin() + n, w) - weg.begin()) - 1, 0, n - 1);
    };

    struct Platz {
        int i;
        QVector3D aussen;
        float abstand;
    };
    QList<Platz> plaetze;
    // An jeder Kurve eine, aussen am Scheitel der laengsten - Schikanen (< 100 m
    // Gerade dazwischen) bekommen eine gemeinsame.
    for (int a = 0; a < kurven.size();) {
        int b = a, laengste = a;
        while (b + 1 < kurven.size() && wegVon(kurven[b].bis, kurven[b + 1].von) < 100) {
            ++b;
            if (wegVon(kurven[b].von, kurven[b].bis) > wegVon(kurven[laengste].von, kurven[laengste].bis))
                laengste = b;
        }
        const VcKurve& kv = kurven[laengste];
        const QVector3D li = linksVon(kv.scheitel);
        plaetze.append({kv.scheitel, kv.links ? -li : li, 28.f});
        a = b + 1;
    }
    std::sort(plaetze.begin(), plaetze.end(), [](const Platz& a, const Platz& b) { return a.i < b.i; });

    // Lange Geraden: alle maxAbstandM eine, abwechselnd links und rechts.
    QList<Platz> alle;
    bool seite = false;
    auto auffuellen = [&](double vonWeg, double strecke) {
        const int m = int(std::ceil(strecke / maxAbstandM)) - 1;
        for (int q = 1; q <= m; ++q) {
            const int i = indexBei(vonWeg + strecke * q / (m + 1));
            const QVector3D li = linksVon(i);
            seite = !seite;
            alle.append({i, seite ? li : -li, 25.f});
        }
    };
    if (plaetze.isEmpty()) {
        auffuellen(L - maxAbstandM / 2, L + maxAbstandM);   // ohne Kurven: gleichmaessig rundum
    } else {
        for (int a = 0; a < plaetze.size(); ++a) {
            alle.append(plaetze[a]);
            const double strecke =
                plaetze.size() == 1 ? L : wegVon(plaetze[a].i, plaetze[(a + 1) % plaetze.size()].i);
            if (strecke > maxAbstandM)
                auffuellen(weg[plaetze[a].i], strecke);
        }
    }
    // Hoehe: 20 m ueber dem hoechsten Punkt des Stuecks, das die Kamera filmt (TV_WEIT_M
    // davor und danach) - sonst schaut sie von unten auf das Band (Fabian: "man sieht
    // die Strecke durch") oder so flach darueber, dass es nur ein Strich ist.
    for (const Platz& q : std::as_const(alle)) {
        float oben = p[q.i].y();
        for (int j = indexBei(weg[q.i] - TV_WEIT_M + L), s = 0; s < n; j = (j + 1) % n, ++s) {
            oben = std::max(oben, p[j].y());
            if (wegVon(q.i, j) > TV_WEIT_M && wegVon(q.i, j) < L - TV_WEIT_M - 1)
                break;
        }
        QVector3D pos = p[q.i] + q.aussen.normalized() * q.abstand;
        pos.setY(oben + 20.f);
        cams.append({pos, q.i < fracs.size() && fracs[q.i] >= 0 ? fracs[q.i] : weg[q.i] / L});
    }
    std::sort(cams.begin(), cams.end(), [](const VcTvCam& a, const VcTvCam& b) { return a.frac < b.frac; });
    return cams;
}

void vcSchilderEntzerren(QList<QRectF>& r)
{
    for (int i = 1; i < r.size(); ++i) {
        for (int runde = 0; runde < 6; ++runde) {
            bool frei = true;
            for (int j = 0; j < i; ++j) {
                if (r[i].intersects(r[j])) {
                    r[i].moveBottom(r[j].top() - 0.005);   // ueber das andere
                    frei = false;
                }
            }
            if (frei)
                break;
        }
    }
}

VcProbe vcProbeBei(const QList<VcProbe>& pr, double t, double streckeM)
{
    if (pr.isEmpty())
        return {};
    if (pr.size() == 1 || t <= pr.first().t)
        return pr.first().t >= t ? pr.first() : pr.last();
    // letzte Probe <= t (dahinter: weiterrechnen). Binaer - der Verlauf reicht 25 s zurueck.
    const auto nach = std::upper_bound(pr.begin(), pr.end(), t, [](double z, const VcProbe& q) { return z < q.t; });
    const int i = std::clamp(int(nach - pr.begin()) - 1, 0, int(pr.size()) - 2);
    const VcProbe& a = pr[i];
    const VcProbe& b = pr[i + 1];
    const double lang = std::max(1e-6, b.t - a.t);
    const double u = std::min((t - a.t) / lang, 1.0 + 0.1 / lang);
    if ((b.p - a.p).length() > 60.f)     // Rueckblende/Box: springen statt gleiten
        return u < 0.5 ? a : b;
    VcProbe r;
    r.t = t;
    r.p = a.p + (b.p - a.p) * float(u);
    r.kurs = a.kurs + winkelDiff(b.kurs, a.kurs) * u;
    r.v = a.v + (b.v - a.v) * std::min(u, 1.0);
    r.dist = b.dist;
    if (a.dist >= 0 && b.dist >= 0) {
        double dd = b.dist - a.dist;
        if (streckeM > 0 && dd < -streckeM / 2)
            dd += streckeM;              // ueber Start/Ziel
        r.dist = a.dist + dd * u;
        if (streckeM > 0)
            r.dist = std::fmod(r.dist, streckeM);
    }
    return r;
}

double vcRundenMeter(double lapDist, const QVector3D& p, double streckeM, const QList<QVector3D>& kontur,
                     const QList<double>& fracs)
{
    if (streckeM <= 0 || (lapDist >= 0 && lapDist < streckeM - 1.0))
        return lapDist;
    // Festgeklemmt oder negativ: der naechste Konturpunkt mit Rundenanteil (hoechstens
    // 50 m daneben - weiter weg ist es die Boxengasse oder ein Notausgang).
    int best = -1;
    float bestQ = 50.f * 50.f;
    for (int i = 0; i < kontur.size() && i < fracs.size(); ++i) {
        const float dx = kontur[i].x() - p.x(), dz = kontur[i].z() - p.z();
        if (fracs[i] >= 0 && dx * dx + dz * dz < bestQ) {
            bestQ = dx * dx + dz * dz;
            best = i;
        }
    }
    return best >= 0 ? fracs[best] * streckeM : std::clamp(lapDist, 0.0, streckeM);
}

// ── Steuerung ────────────────────────────────────────────────────────────────
VirtualCam::VirtualCam(SharedState& shared, Config& cfg, Trackmap* track, QObject* parent)
    : QObject(parent)
    , m_shared(shared)
    , m_cfg(cfg)
    , m_track(track)
    , m_hSumme(BINS, 0.0)
    , m_hAnzahl(BINS, 0.0)
    , m_vSumme(BINS, 0.0)
    , m_vAnzahl(BINS, 0.0)
    , m_autoNetz(vcCarMesh())
{
    m_uhr.start();
}

QString VirtualCam::name(int idx) const
{
    if (const VcCar* c = finde(m_autos, idx))
        return c->name.toUpper();
    const auto z = m_zustand.constFind(idx);
    return z != m_zustand.cend() ? z->name.toUpper() : QString();
}

void VirtualCam::update(const QList<QJsonObject>& drivers, const QJsonObject& session, int focus, bool connected,
                        bool an, const QString& kameraWunsch, int ziel)
{
    // Neue Strecke -> Hoehen- und Tempoprofil vergessen (Quali -> Rennen behaelt sie).
    // Neue Strecke oder Session-Art -> Regie, Glaettung und Wiederholungen neu.
    const double strecke = jd(session, "track_length");
    const bool quali = jb(session, "is_quali");
    if (std::abs(strecke - m_streckeM) > 1) {
        for (QVector<double>* v : {&m_hSumme, &m_hAnzahl, &m_vSumme, &m_vAnzahl})
            std::fill(v->begin(), v->end(), 0.0);
        m_hBekannt = 0;
        m_hGebaut = -1;
    }
    if (std::abs(strecke - m_streckeM) > 1 || quali != m_quali) {
        m_regie.reset();
        m_zustand.clear();
        m_warteschlange.clear();
        m_wdh.reset();
        m_aus.clear();
        m_imZiel.clear();
        m_unfallT.clear();
    }
    m_streckeM = strecke;
    m_quali = quali;
    // Kein Kampf/Ueberholen unter SC/VSC/Einfuehrungsrunde. In Runde 1 ist das Feld dicht
    // (Spa: Ketten aus 11-15 Autos) und der Streamer ohnehin vorn - dort schaut die Regie
    // nur ins Feld ab P10 (Fabian 29.11.), da duerfen es Kaempfe sein.
    const bool gruen = js(session, "safety_car_status", QStringLiteral("none")) == QLatin1String("none");
    m_regie.kaempfe = gruen;
    m_regie.start = !quali && ji(session, "current_lap") <= 1;
    m_regie.setSpielkamera(m_cfg.s("vcam_spielkamera"));
    m_fokus = focus;
    m_kameraWunsch = kameraWunsch.isEmpty() ? QStringLiteral("auto") : kameraWunsch;
    m_ziel = ziel;

    // Probe = Positionen mit ihrer Zeit: Uhr des Spiels (motion_t), sonst jetzt.
    const double jetztS = m_uhr.nsecsElapsed() / 1e9;
    const bool mitZeit = session.contains(QLatin1String("motion_t"));
    const double probeT = mitZeit ? jd(session, "motion_t") : jetztS;
    if (m_neuesteT >= 0 && probeT < m_neuesteT - 1.0) {   // Server neu, Uhr zurueck
        m_zustand.clear();
        m_warteschlange.clear();
        m_wdh.reset();
        m_neuesteT = -1;
        m_offDa = false;
    }
    const bool neueProbe = m_neuesteT < 0 || probeT > m_neuesteT + 1e-4;   // sonst nur Rundendaten neu
    if (neueProbe) {
        if (m_neuesteT >= 0 && probeT - m_neuesteT < 0.5)
            m_takt += (probeT - m_neuesteT - m_takt) * 0.1;
        m_neuesteT = probeT;
        // Uhrenversatz = kuerzeste Laufzeit (gibt langsam nach); was spaeter kommt, ist Streuung.
        const double off = jetztS - probeT;
        if (!m_offDa || off - m_off > 1.0) {
            m_off = off;
            m_streu = 0;
            m_offDa = true;
        } else if (off < m_off) {
            m_off = off;
        } else {
            m_off += (off - m_off) * 0.01;
        }
        m_streu = std::max(off - m_off, m_streu * 0.99);
    }

    auto bin = [](double frac) { return std::clamp(int(frac * BINS), 0, BINS - 1); };
    m_autos.clear();
    QSet<int> da;
    QList<int> unfaelle, ausfaelle;
    QSet<int> inBox;                       // auch Ausgeschiedene (scheiden oft in der Box aus)
    int aufStrecke = 0, langsam = 0;
    for (const QJsonObject& d : drivers) {
        const int idx = ji(d, "index");
        if (jb(d, "in_pit"))
            inBox.insert(idx);
        // Im Ziel: faehrt nur noch die Auslaufrunde (Plaetze und Abstaende stehen) - kein
        // Kampf, Unfall oder Ausfall mehr (Spa 29.11.: "FIGHT FOR P2" nach der Zielflagge,
        // Spieler verlaesst danach das Spiel = "DNF"). Faehrt er wieder (neues Rennen), vergessen.
        const bool aus = jb(d, "dnf") || jb(d, "dsq");
        if (jb(d, "finished"))
            m_imZiel.insert(idx);
        else if (!aus)
            m_imZiel.remove(idx);
        // Ausgeschieden: einmal merken (auf der Strecke -> Wiederholung), dann raus.
        if (aus) {
            if (!m_aus.contains(idx)) {
                m_aus.insert(idx);
                if (jb(d, "dnf") && !jb(d, "in_pit") && !m_imZiel.contains(idx))
                    ausfaelle.append(idx);
            }
            continue;
        }
        m_aus.remove(idx);
        const QJsonArray xz = d.value(QLatin1String("pos_xz")).toArray();
        if (xz.size() < 2)
            continue;
        VcCar c;
        c.idx = idx;
        c.pos = ji(d, "position");
        c.name = js(d, "name");
        c.p = QVector3D(float(xz.at(0).toDouble()), float(jd(d, "pos_y")), float(xz.at(1).toDouble()));
        // Runde 1 in Spa: sonst "stuenden" die Autos 400 m lang an der Linie - mit deren
        // Hoehe (unter dem Band), Tempo-Vergleich (falscher Unfall) und TV-Kamera.
        c.lapDist = vcRundenMeter(jd(d, "lap_distance"), c.p, m_streckeM, m_kontur, m_konturFrac);
        c.gapAhead = jd(d, "gap_to_ahead");
        c.inPit = jb(d, "in_pit");
        c.imZiel = m_imZiel.contains(idx);
        c.hotlap = m_quali && m_shared.qualiStatus(d) == QLatin1String("track");
        const double tempo = jd(d, "speed");
        m_autos.append(c);
        da.insert(c.idx);

        Zustand& z = m_zustand[c.idx];
        z.weg = false;
        z.name = c.name;
        const bool erste = z.proben.isEmpty();
        // Ohne motion_t (alter Server) zaehlt nur, was sich bewegt hat - sonst stuenden
        // die Autos zwischen zwei Motion-Paketen auf der Stelle. Ein neues Auto bekommt immer
        // eine Probe: Die Fahrerliste kommt auch mal zwischen zwei Motion-Paketen (Absturz).
        if (erste || (neueProbe && (mitZeit || (c.p - z.proben.last().p).lengthSquared() > 1e-4f))) {
            VcProbe pr;
            pr.t = probeT;
            pr.p = c.p;
            pr.dist = std::max(0.0, c.lapDist);
            pr.v = tempo;
            pr.kurs = erste ? 0.0 : z.proben.last().kurs;
            if (d.contains(QLatin1String("heading")))
                pr.kurs = jd(d, "heading");
            else if (!erste && (c.p - z.proben.last().p).length() > 0.5f)
                pr.kurs = std::atan2(double(c.p.x() - z.proben.last().p.x()), double(c.p.z() - z.proben.last().p.z()));
            z.proben.append(pr);
            while (z.proben.size() > 2 && z.proben.first().t < probeT - VERLAUF_S)
                z.proben.removeFirst();
        }
        auto vec = [](const QColor& f) { return QVector4D(float(f.redF()), float(f.greenF()), float(f.blueF()), 1.f); };
        const QColor farbe(Theme::teamColors().value(js(d, "team"), QStringLiteral("#ffffff")));
        z.farbe = vec(farbe);
        z.lack = vcLack(js(d, "team"), farbe);
        z.reifen = vec(QColor(Theme::tyreColors().value(js(d, "compound"), QStringLiteral("#303236"))));
        z.logo = teamLogos().value(js(d, "team"));
        if (erste) {
            z.ist = c.p;
            z.kursIst = z.proben.last().kurs;
        }
        const double frac = m_streckeM > 0 ? std::fmod(std::max(0.0, c.lapDist) / m_streckeM, 1.0) : -1;
        // Hoehenprofil: nur fahrende Autos auf der Strecke
        if (!c.inPit && frac >= 0 && d.contains(QLatin1String("pos_y"))) {
            const int b = bin(frac);
            if (m_hAnzahl[b] == 0)
                ++m_hBekannt;
            m_hAnzahl[b] = std::min(m_hAnzahl[b] + 1, 30.0);
            m_hSumme[b] += (c.p.y() - m_hSumme[b]) / m_hAnzahl[b];   // laufender Mittelwert
        }
        // Tempoprofil: was ist hier normal? Daraus Unfall/Dreher - an dieser Stelle sonst
        // schnell, jetzt fast stehend, und vor 2 s noch normal unterwegs.
        if (gruen && !c.inPit && !c.imZiel && frac >= 0 && neueProbe && d.contains(QLatin1String("speed"))) {
            const int b = bin(frac);
            const double typ = m_vAnzahl[b] >= 5 ? m_vSumme[b] : 0.0;
            if (typ >= 60) {
                ++aufStrecke;
                if (tempo < typ * 0.5)
                    ++langsam;
                if (tempo < typ * 0.35 && probeT - m_unfallT.value(c.idx, -1e9) > 30) {
                    const VcProbe vorher = vcProbeBei(z.proben, probeT - 2.0, m_streckeM);
                    const int bv = bin(vorher.dist >= 0 && m_streckeM > 0 ? vorher.dist / m_streckeM : frac);
                    const double typV = m_vAnzahl[bv] >= 5 ? m_vSumme[bv] : 0.0;
                    if (typV >= 60 && vorher.v > typV * 0.6)
                        unfaelle.append(c.idx);
                }
            }
            if (tempo > 40 && (typ == 0 || tempo > typ * 0.5)) {
                m_vAnzahl[b] = std::min(m_vAnzahl[b] + 1, 30.0);
                m_vSumme[b] += (tempo - m_vSumme[b]) / m_vAnzahl[b];
            }
        }
    }
    // Wer fehlt, bleibt noch fuer Wiederholungen (ohne live gezeichnet zu werden).
    for (auto it = m_zustand.begin(); it != m_zustand.end();) {
        if (!da.contains(it.key())) {
            it->weg = true;
            if (it->proben.isEmpty() || it->proben.last().t < m_neuesteT - VERLAUF_S) {
                it = m_zustand.erase(it);
                continue;
            }
        }
        ++it;
    }

    // Motiv: Regie-Ziel oder Auto-Regie
    const double now = double(m_uhr.elapsed());
    const VcCar* manuell = finde(m_autos, ziel);
    m_motiv = manuell ? VcMotiv{VcMotiv::Fahrer, {ziel}, manuell->pos}
                      : m_regie.waehle(m_autos, focus, m_quali, m_streckeM, now);

    // Wiederholungen: nur was das Spielbild nicht gezeigt hat. Viele langsam auf einmal
    // (Start, SC noch nicht gemeldet, Stau nach einem Unfall) -> keine Einzel-Unfaelle.
    if (langsam <= std::max(2, aufStrecke / 4))
        for (int idx : std::as_const(unfaelle))
            unfallMerken(idx, probeT);
    for (int idx : std::as_const(ausfaelle))
        ausfallMerken(idx);
    if (!m_quali) {
        for (const VcDirector::Manoever& m : m_regie.frisch())
            if (!m_regie.gesperrt().contains(m.vorn) && !m_regie.gesperrt().contains(m.hinten)
                && (!m_regie.start || m.platz >= VcDirector::START_AB_PLATZ))   // Runde 1: vorn ist der Streamer
                wiederholungMerken({VcMotiv{VcMotiv::Ueberholen, {m.vorn, m.hinten}, m.platz},
                                    QStringLiteral("OVERTAKE FOR P%1 · %2").arg(m.platz).arg(name(m.vorn)),
                                    probeT - 5.0, probeT + 2.5, false, QString(), probeT + 2.7});
    }
    // Zu alt - oder gar kein Unfall: wer in die Box faehrt, bevor die Wiederholung dran
    // waere, hat nur fuer die Einfahrt gebremst (vor der Linie gilt er noch nicht als in
    // der Box; Spa 29.11.: "INCIDENT" vor der Bus-Stop-Schikane, Linie 8 s spaeter).
    m_warteschlange.erase(std::remove_if(m_warteschlange.begin(), m_warteschlange.end(),
                                         [this, &inBox](const Wiederholung& w) {
                                             return w.von < m_neuesteT - VERLAUF_S + 1
                                                    || (w.unfall && !w.motiv.autos.isEmpty()
                                                        && inBox.contains(w.motiv.autos.first()) && m_neuesteT < w.frei);
                                         }),
                          m_warteschlange.end());
    if (manuell && m_wdh) {                      // Regie hat ein Ziel gewaehlt -> sofort live
        m_wdh.reset();
        m_zwangSchnitt = true;
    }
    if (!manuell && !m_wdh && !m_warteschlange.isEmpty()) {
        const Wiederholung& w = m_warteschlange.first();
        const bool ueberholtLive = m_motiv.art == VcMotiv::Ueberholen && now - m_regie.seit() < 5000;
        if (m_neuesteT >= w.frei && now - m_wdhEndeMs >= 6000 && !ueberholtLive) {
            m_wdh = m_warteschlange.takeFirst();
            m_wdhStart = true;
            if (!m_wdh->unfall)
                m_ueberholWdhMs = now;
            // Kamera: die TV-Kamera am Ort, sonst Heli
            const auto z = m_zustand.constFind(m_wdh->motiv.autos.value(0, -1));
            const VcProbe ort = z != m_zustand.cend() ? vcProbeBei(z->proben, m_wdh->bis - 2.5, m_streckeM) : VcProbe{};
            const bool tv = ort.dist >= 0 && m_streckeM > 0 && tvAmOrt(ort.dist / m_streckeM);
            m_wdh->kamera = tv ? QStringLiteral("tv") : QStringLiteral("heli");
        }
    }

    // Auto-Kamera: neue Einstellung bei neuen Autos, sonst fruehestens nach SCHNITT_MIN_MS,
    // wenn die Lage kippt (Kurve <-> Gerade), die TV-Kamera vorn zu weit weg ist oder die
    // Einstellung SCHNITT_MAX_MS lief. Ein frisches Ueberholen wird nicht zerschnitten.
    QList<int> motivAutos = m_motiv.autos;
    std::sort(motivAutos.begin(), motivAutos.end());
    bool neuWaehlen = false;
    if (motivAutos != m_motivAutos) {
        m_motivAutos = motivAutos;
        m_motivSeit = now;
        m_schnittNr = 0;
        m_schnittSeit = now;
        neuWaehlen = true;
    }
    // Lage (Kurve, TV-Kamera in Reichweite) nach dem Auto, das die Kamera traegt.
    const QList<int> reihe = motivReihe(m_motiv);
    const VcCar* vorn = reihe.isEmpty() ? nullptr : finde(m_autos, reihe.first());
    const VcCar* fokusAuto = reihe.isEmpty() ? nullptr : finde(m_autos, reihe[vcFokus(m_motiv.art, int(reihe.size()))]);
    const double fracFokus = fokusAuto && m_streckeM > 0 ? std::fmod(std::max(0.0, fokusAuto->lapDist) / m_streckeM, 1.0) : -1;
    const bool kurve = fracFokus >= 0 && kurveNah(fracFokus);
    const bool tvNah = fracFokus >= 0 && tvVoraus(fracFokus) < TV_WEIT_M;
    bool eng = false;
    if (m_motiv.art == VcMotiv::Kampf || m_motiv.art == VcMotiv::Ueberholen)
        for (int idx : std::as_const(m_motiv.autos))
            if (const VcCar* c = finde(m_autos, idx); c && c != vorn && c->gapAhead > 0 && c->gapAhead < ENG_S)
                eng = true;
    const double lauf = now - m_schnittSeit;
    const bool ueberholtGerade = m_motiv.art == VcMotiv::Ueberholen && now - m_regie.seit() < 5000;
    if (!neuWaehlen && !ueberholtGerade && lauf >= SCHNITT_MIN_MS
        && (kurve != m_lageKurve || m_tvZuWeit || lauf >= SCHNITT_MAX_MS)) {
        ++m_schnittNr;
        m_schnittSeit = now;
        neuWaehlen = true;
    }
    m_tvZuWeit = false;
    if (neuWaehlen || m_autoKamera.isEmpty()) {
        m_autoKamera = vcAutoKamera(m_motiv.art, m_schnittNr, kurve, tvNah, eng);
        m_lageKurve = kurve;
    }
    m_kameraArt = m_kameraWunsch != QLatin1String("auto") ? m_kameraWunsch
                  : m_wdh                                 ? m_wdh->kamera
                                                          : m_autoKamera;
    titelSetzen();

    // Eingefrorenes Quali-Ergebnis: nichts faehrt mehr, Bild-im-Bild weg.
    // Keins (alles im Spielbild, Fokus unbekannt) -> aus - ausser es laeuft eine Wiederholung.
    // Strecke noch nicht gelernt -> aus wie die Trackmap, sonst fahren die Autos im Leeren.
    const bool sichtbar =
        an && connected && !(m_track && m_track->points().isEmpty()) && (m_motiv.art != VcMotiv::Keins || m_wdh) && !jb(session, "_quali_result");
    set_isVisible(sichtbar);   // VirtualCam.qml laesst tick() nur laufen, solange sichtbar
}

void VirtualCam::titelSetzen()
{
    set_replay(m_wdh.has_value());
    if (m_wdh) {
        set_titel(m_wdh->titel);
        return;
    }
    QString t;
    switch (m_motiv.art) {
    case VcMotiv::Kampf: t = QStringLiteral("FIGHT FOR P%1").arg(m_motiv.fuerPlatz); break;
    case VcMotiv::Ueberholen: t = QStringLiteral("OVERTAKE FOR P%1 · %2").arg(m_motiv.fuerPlatz).arg(name(m_motiv.autos.value(0))); break;
    case VcMotiv::Box: t = QStringLiteral("PIT STOP · %1").arg(name(m_motiv.autos.value(0))); break;
    case VcMotiv::Hotlap: t = QStringLiteral("HOT LAP · %1").arg(name(m_motiv.autos.value(0))); break;
    case VcMotiv::Fuehrender: t = QStringLiteral("LEADER · %1").arg(name(m_motiv.autos.value(0))); break;
    case VcMotiv::Fahrer: t = QStringLiteral("P%1 · %2").arg(m_motiv.fuerPlatz).arg(name(m_motiv.autos.value(0))); break;
    default: break;
    }
    set_titel(t);
}

void VirtualCam::wiederholungMerken(const Wiederholung& w)
{
    if (!w.unfall) {
        // Ueberholen: hoechstens eins in der Schlange (das um den besseren Platz) und
        // hoechstens eins je 30 s - sonst bestuende das Bild nur aus Wiederholungen.
        if (double(m_uhr.elapsed()) - m_ueberholWdhMs < 30000)
            return;
        for (Wiederholung& q : m_warteschlange) {
            if (!q.unfall) {
                if (w.motiv.fuerPlatz < q.motiv.fuerPlatz)
                    q = w;
                return;
            }
        }
        m_warteschlange.append(w);
        return;
    }
    // Unfall: zur selben Zeit an derselben Stelle -> ein Vorfall mit mehreren Autos.
    const int neu = w.motiv.autos.value(0, -1);
    for (Wiederholung& q : m_warteschlange) {
        const int alt = q.motiv.autos.value(0, -1);
        if (!q.unfall || std::abs(q.bis - w.bis) > 3.0 || q.motiv.autos.size() >= 2 || !m_zustand.contains(alt)
            || !m_zustand.contains(neu) || m_zustand[alt].proben.isEmpty() || m_zustand[neu].proben.isEmpty())
            continue;
        if ((m_zustand[alt].proben.last().p - m_zustand[neu].proben.last().p).length() < 80.f) {
            q.motiv.autos.append(neu);
            q.titel = QStringLiteral("INCIDENT · %1 / %2").arg(name(alt), name(neu));
            return;
        }
    }
    int pos = 0;                                   // vor die Ueberholmanoever
    while (pos < m_warteschlange.size() && m_warteschlange[pos].unfall)
        ++pos;
    m_warteschlange.insert(pos, w);
}

void VirtualCam::unfallMerken(int idx, double t)
{
    m_unfallT[idx] = t;
    if (m_regie.sperren && (idx == m_fokus || m_regie.gesperrt().contains(idx)))
        return;                                    // im Spielbild - die Zuschauer haben es gesehen
    wiederholungMerken({VcMotiv{VcMotiv::Fahrer, {idx}, 0}, QStringLiteral("INCIDENT · %1").arg(name(idx)), t - 6.0,
                        t + 3.0, true, QString(), t + 3.0 + UNFALL_WARTE_S});
}

void VirtualCam::ausfallMerken(int idx)
{
    // Auf der Strecke ausgeschieden (Fabian: nicht in der Boxengasse). War kurz davor
    // ein Unfall, zeigt dessen Wiederholung es schon.
    const auto z = m_zustand.constFind(idx);
    if (z == m_zustand.cend() || z->proben.isEmpty())
        return;
    const VcProbe zuletzt = z->proben.last();
    if (zuletzt.t - m_unfallT.value(idx, -1e9) < 30)
        return;
    m_unfallT[idx] = zuletzt.t;
    const VcCar* fokus = finde(m_autos, m_fokus);
    VcCar c;
    c.idx = idx;
    c.p = zuletzt.p;
    c.lapDist = std::max(0.0, zuletzt.dist);
    if (m_regie.sperren && (!fokus || m_regie.sichtbar(c, fokus, m_streckeM)))
        return;                                    // im Spielbild oder unklar
    wiederholungMerken({VcMotiv{VcMotiv::Fahrer, {idx}, 0}, QStringLiteral("DNF · %1").arg(name(idx)),
                        zuletzt.t - 10.0, zuletzt.t + 1.5, true, QString(), zuletzt.t + 1.7});
}

bool VirtualCam::kurveNah(double frac) const
{
    // In einer Kurve oder hoechstens 200 m davor.
    if (m_streckeM <= 0)
        return false;
    for (const VcKurve& k : m_kurven) {
        const double a = m_konturFrac.value(k.von, -1), b = m_konturFrac.value(k.bis, -1);
        if (a < 0 || b < 0)
            continue;
        if (voraus(frac, a) * m_streckeM < 200 || voraus(a, frac) <= voraus(a, b))
            return true;
    }
    return false;
}

double VirtualCam::tvVoraus(double frac) const
{
    // Wie weit die naechste TV-Kamera vorn ist (m) - die ersten 40 m zaehlen nicht.
    double best = 1e9;
    for (const VcTvCam& c : m_tv) {
        const double d = voraus(frac, c.frac) * m_streckeM;
        if (d >= 40)
            best = std::min(best, d);
    }
    return best;
}

bool VirtualCam::tvAmOrt(double frac) const
{
    for (const VcTvCam& c : m_tv) {
        const double d = voraus(frac, c.frac);
        if (std::min(d, 1.0 - d) * m_streckeM < TV_WEIT_M)
            return true;
    }
    return false;
}

void VirtualCam::profilRechnen()
{
    // Bekannte Bins uebernehmen, Luecken linear (ueber Start/Ziel hinweg) fuellen,
    // dann leicht glaetten (nur +-1 Bin: mehr rundet Senken wie Eau Rouge ab - die Autos
    // fuhren dann unter dem Band). Keine Daten -> flach auf 0.
    m_bandH = QVector<double>(BINS, 0.0);
    QList<int> bekannt;
    for (int i = 0; i < BINS; ++i)
        if (m_hAnzahl[i] > 0)
            bekannt.append(i);
    if (bekannt.isEmpty())
        return;
    for (int k = 0; k < bekannt.size(); ++k) {
        const int a = bekannt[k], b = bekannt[(k + 1) % bekannt.size()];
        const int lang = ((b - a + BINS - 1) % BINS) + 1;   // Schritte von a bis b (ganze Runde bei nur einem)
        for (int s = 0; s < lang; ++s)
            m_bandH[(a + s) % BINS] = m_hSumme[a] + (m_hSumme[b] - m_hSumme[a]) * s / lang;
    }
    QVector<double> glatt(BINS);
    for (int i = 0; i < BINS; ++i) {
        double sum = 0;
        for (int d = -1; d <= 1; ++d)
            sum += m_bandH[(i + d + BINS) % BINS];
        glatt[i] = sum / 3;
    }
    m_bandH = glatt;
}

double VirtualCam::hoehe(double frac) const
{
    if (m_bandH.isEmpty() || frac < 0)
        return 0.0;
    const double f = std::fmod(frac, 1.0) * BINS;
    const int i = std::clamp(int(f), 0, BINS - 1);
    const double t = f - i;
    return m_bandH[i] + (m_bandH[(i + 1) % BINS] - m_bandH[i]) * t;
}

void VirtualCam::baueStrecke()
{
    // Kontur und Boxengasse aus dem Trackmap-Baustein (pollt /api/track ohnehin),
    // Hoehe aus dem Profil (Boxengasse: vom naechsten Konturpunkt).
    const auto& pts = m_track ? m_track->points() : QList<Trackmap::Pt>{};
    profilRechnen();
    m_kontur.clear();
    m_konturFrac.clear();
    int start = 0;
    double startFrac = 2;
    for (int i = 0; i < pts.size(); ++i) {
        const double f = pts[i].frac >= 0 ? pts[i].frac : double(i) / pts.size();
        m_kontur.append(QVector3D(float(pts[i].x), float(hoehe(f)), float(pts[i].z)));
        m_konturFrac.append(f);
        if (pts[i].frac >= 0 && pts[i].frac < startFrac) {
            startFrac = pts[i].frac;
            start = i;
        }
    }
    QList<QVector3D> gasse;
    if (m_track && !m_kontur.isEmpty()) {
        for (const QPointF& q : m_track->pitPoints()) {
            float y = 0, best = 1e30f;
            for (const QVector3D& k : std::as_const(m_kontur)) {
                const float dx = k.x() - float(q.x()), dz = k.z() - float(q.y());
                if (dx * dx + dz * dz < best) {
                    best = dx * dx + dz * dz;
                    y = k.y();
                }
            }
            gasse.append(QVector3D(float(q.x()), y, float(q.y())));
        }
    }
    m_kurven = vcKurven(m_kontur);
    // Gemessene Raender (Strecke einmessen, ab 0.3.6): Asphalt dazwischen statt 12 m um die Kontur
    QList<VcRandPt> randA, randB;
    if (m_track) {
        for (const Trackmap::Pt& q : m_track->randLinks())
            randA.append(VcRandPt{float(q.x), float(q.z), q.frac});
        for (const Trackmap::Pt& q : m_track->randRechts())
            randB.append(VcRandPt{float(q.x), float(q.z), q.frac});
    }
    if (m_track && m_track->version() != m_konturVer)
        m_bau = vcBauAus(m_track->bau());
    if (const int nb = int(m_bau.rand[0].size())) {
        QList<QVector3D> mitte;
        for (int i = 0; i < nb; ++i) {
            const QVector2D m = (m_bau.rand[0][i] + m_bau.rand[1][i]) / 2.f;
            mitte.append(QVector3D(m.x(), float(hoehe(m_bau.anteil[i])), m.y()));
        }
        m_streckenNetz = vcStreckenNetz(mitte, 0, {}, gasse, 12.f, {}, &m_bau);
    } else {
        m_streckenNetz = vcStreckenNetz(m_kontur, start, m_kurven, gasse, 12.f,
                                        vcRandAbstaende(m_kontur, m_konturFrac, randA, randB));
    }
    const auto alt = m_tv.size();
    m_tv = vcTvKameras(m_kontur, m_konturFrac, m_kurven, 2 * TV_WEIT_M);
    if (m_tv.size() != alt)
        m_tvAktiv = -1;
    m_konturVer = m_track ? m_track->version() : -1;
    m_pitVer = m_track ? m_track->pitVersion() : -1;
    m_hGebaut = m_hBekannt;
    m_gebautMs = double(m_uhr.elapsed());
}

QMatrix4x4 VirtualCam::modell(const Zustand& z)
{
    QMatrix4x4 m;
    m.translate(z.ist);
    m.rotate(float(z.kursIst * 180.0 / PI), 0.f, 1.f, 0.f);
    m.rotate(float(-z.neigung * 180.0 / PI), 1.f, 0.f, 0.f);   // Drehung um x: -Winkel = Nase hoch
    return m;
}

QList<int> VirtualCam::motivReihe(const VcMotiv& m) const
{
    // Vorn zuerst - im Kampf nach dem aktuellen Platz (nach einem Tausch stimmt die
    // Reihenfolge der Liste nicht mehr). Unbekannte ans Ende.
    QList<int> r = m.autos;
    if (m.art == VcMotiv::Kampf) {
        auto platz = [this](int idx) {
            const VcCar* c = finde(m_autos, idx);
            return c && c->pos > 0 ? c->pos : 99;
        };
        std::stable_sort(r.begin(), r.end(), [&platz](int a, int b) { return platz(a) < platz(b); });
    }
    return r;
}

void VirtualCam::kameraRechnen(double dt, bool schnitt)
{
    const VcMotiv& motiv = bildMotiv();
    m_kameraTraeger = -1;
    QList<int> reihe;
    for (int idx : motivReihe(motiv))
        if (m_zustand.contains(idx))
            reihe.append(idx);
    if (reihe.isEmpty())
        return;                          // nichts zu zeigen - update() hat das Bild schon aus
    const QString& art = m_kameraArt;

    // Die Kamera traegt den Fokus (im Kampf der Zweite); ins Bild kommen seine direkten
    // Nachbarn im Motiv, hoechstens GEGNER_MAX_M weit - weiter weg waeren alle winzig.
    const int f = vcFokus(motiv.art, int(reihe.size()));
    const Zustand* fokus = &m_zustand[reihe[f]];
    const QVector3D ziel = fokus->ist;
    float spanne = 0;                    // so viel muss um den Fokus herum ins Bild
    for (int n : {f - 1, f + 1})
        if (n >= 0 && n < reihe.size())
            spanne = std::max(spanne, std::min((m_zustand[reihe[n]].ist - ziel).length(), GEGNER_MAX_M) * 2.f);
    const QVector3D oben(0, 1, 0);
    const bool amAuto = art == QLatin1String("onboard") || art == QLatin1String("heck");

    if (amAuto) {
        // Fest am Auto, mit Neigung. Onboard = T-Kamera ueber dem Helm: Blick nach vorn
        // ueber Halo, Lenkrad und Vorderreifen. Heck = auf der Airbox, Blick zurueck ueber
        // den Heckfluegel. Welches Auto: vcKameraTraeger (Onboard sieht den Gegner vor
        // sich, Heck den dahinter).
        const bool heck = art == QLatin1String("heck");
        m_kameraTraeger = reihe[vcKameraTraeger(heck, f, int(reihe.size()))];
        const Zustand& z = m_zustand[m_kameraTraeger];
        const QMatrix4x4 m = modell(z);
        m_augeSoll = m.map(heck ? QVector3D(0, 1.45f, -0.35f) : QVector3D(0, 1.25f, -0.42f));
        m_ziel3Soll = m.map(heck ? QVector3D(0, -0.67f, -12.35f) : QVector3D(0, -0.69f, 9.58f));   // 10-11 Grad nach unten
        m_fovSoll = heck ? 58.f : 52.f;
        m_kamKurs = z.kursIst;
        schnitt = true;                  // haengt starr am Auto, nichts nachziehen
    } else {
        // Blickrichtung zieht weich nach: Verfolger zuegig, Vogel ruhig, Heli traege.
        const double kKurs = art == QLatin1String("heli") ? 0.4 : art == QLatin1String("vogel") ? 1.0 : 1.5;
        if (schnitt)
            m_kamKurs = fokus->kursIst;
        else
            m_kamKurs += winkelDiff(fokus->kursIst, m_kamKurs) * (1.0 - std::exp(-dt * kKurs));
    }
    const QVector3D vor = vorwaerts(m_kamKurs);
    const QVector3D rechts(-vor.z(), 0, vor.x());

    if (amAuto) {
        // oben erledigt
    } else if (art == QLatin1String("vogel")) {
        // Fast senkrecht von oben (ganz senkrecht kippt lookAt), Fahrtrichtung = Bild-oben.
        const float h = std::max(45.f, (spanne + 20.f) * 1.5f);
        m_augeSoll = ziel - vor * (h * 0.18f) + oben * h;
        m_ziel3Soll = ziel + vor * 2.f;
        m_fovSoll = 40.f;
    } else if (art == QLatin1String("verfolger")) {
        m_augeSoll = ziel - vor * 40.f + oben * 30.f;
        m_ziel3Soll = ziel + vor * 8.f;
        m_fovSoll = 40.f;
    } else if (art == QLatin1String("heli")) {
        // Wie ein Hubschrauber: hoch, seitlich, langes Tele - fliegt weich hinterher (unten).
        m_augeSoll = ziel - vor * 70.f + rechts * 80.f + oben * 110.f;
        m_ziel3Soll = ziel;
        const float abstand = (m_augeSoll - m_ziel3Soll).length();
        m_fovSoll = std::clamp(float(2.0 * std::atan((spanne + 28.f) * 0.6f / abstand) * 180.0 / PI), 6.f, 40.f);
    } else {   // tv
        const double L = m_streckeM > 0 ? m_streckeM : 5000.0;
        auto vorM = [&](int i) { return voraus(std::max(0.0, fokus->frac), m_tv[i].frac) * L; };  // Kamera vor dem Auto
        auto hinterM = [&](int i) { return L - vorM(i); };                                            // Auto an ihr vorbei
        // Am liebsten faehrt das Auto auf eine Kamera zu (60 m bis TV_WEIT_M vor ihm), sonst
        // filmt die gerade passierte hinterher, sonst die naechste vorn (weit weg).
        auto rang = [&](int i) {
            const double v = vorM(i), h = hinterM(i);
            return v >= 60 && v <= TV_WEIT_M ? v : h <= TV_WEIT_M ? 1e5 + h : 2e5 + v;
        };
        if (!m_tv.isEmpty()) {
            int beste = 0;
            for (int i = 1; i < m_tv.size(); ++i)
                if (rang(i) < rang(beste))
                    beste = i;
            const bool gueltig = m_tvAktiv >= 0 && m_tvAktiv < m_tv.size();
            // Die aktive bleibt, solange das Auto auf sie zufaehrt (auch die letzten 60 m)
            // oder hinter ihr wegfaehrt und vorn keine in Reichweite ist.
            const bool bleibt = gueltig && !schnitt
                                && (vorM(m_tvAktiv) <= TV_WEIT_M
                                    || (hinterM(m_tvAktiv) <= TV_WEIT_M && rang(beste) >= 1e5));
            if (!bleibt && beste != m_tvAktiv) {
                schnitt = true;
                m_tvAktiv = beste;
            }
        }
        if (m_tv.isEmpty()) {
            m_augeSoll = ziel - vor * 60.f + oben * 48.f;
            m_ziel3Soll = ziel;
            m_fovSoll = 40.f;
        } else {
            // Weiter weg als TV_WEIT_M waere das Auto winzig -> die Auto-Kamera wechselt
            // (update() liest das Flag).
            if (std::min(vorM(m_tvAktiv), hinterM(m_tvAktiv)) > TV_WEIT_M)
                m_tvZuWeit = true;
            m_augeSoll = m_tv[m_tvAktiv].p;
            m_ziel3Soll = ziel + oben * 1.f;
            const float abstand = std::max(1.f, (m_augeSoll - m_ziel3Soll).length());
            m_fovSoll = std::clamp(float(2.0 * std::atan(std::max(16.f, spanne + 14.f) * 0.6f / abstand) * 180.0 / PI),
                                   5.f, 45.f);
        }
    }

    if (schnitt) {
        m_auge = m_augeSoll;
        m_ziel3 = m_ziel3Soll;
        m_fov = m_fovSoll;
        return;
    }
    // TV-Kamera steht fest und schwenkt leicht verzoegert, der Heli fliegt hinterher,
    // die mitfahrenden haengen am (schon geglaetteten) Auto.
    const float kAuge = art == QLatin1String("heli") ? 2.5f : 1000.f;
    const float kZiel = art == QLatin1String("tv") ? 10.f : 1000.f;
    m_auge += (m_augeSoll - m_auge) * float(1.0 - std::exp(-dt * kAuge));
    m_ziel3 += (m_ziel3Soll - m_ziel3) * float(1.0 - std::exp(-dt * kZiel));
    m_fov += (m_fovSoll - m_fov) * float(1.0 - std::exp(-dt * 4.0));
}

void VirtualCam::tick()
{
    const double now = m_uhr.nsecsElapsed() / 1e6;
    // vcam_fps begrenzt nach oben (0 = jedes Bild). 90 %: bei 120 auf 165 Hz jedes zweite
    // Bild gleichmaessig statt mal eins, mal zwei.
    static const QList<int> erlaubt = {0, 20, 25, 30, 40, 60, 120};
    const int fps = erlaubt.contains(m_cfg.i("vcam_fps")) ? m_cfg.i("vcam_fps") : 0;
    if (fps > 0 && now - m_letzterTick < 900.0 / fps)
        return;
    const double dt = std::clamp((now - m_letzterTick) / 1000.0, 0.0, 0.2);
    m_letzterTick = now;

    // Strecke neu bauen bei neuer Kontur/Boxengasse oder deutlich mehr Hoehenprofil
    // (hoechstens alle 2 s; die Autos stehen immer auf dem gebauten Band)
    if (m_track && (m_track->version() != m_konturVer || m_track->pitVersion() != m_pitVer
                    || (m_hBekannt - m_hGebaut >= 12 && now - m_gebautMs > 2000)))
        baueStrecke();

    // Wiedergabe-Uhr: so weit zurueck, dass die naechste Probe sicher schon da ist
    // (ein Takt + Streuung). Laeuft mit dem Bildschirm und gleicht nur weich nach.
    // Bei einer Wiederholung springt sie an den Anfang des Fensters und laeuft durch.
    const double verzug = std::clamp(m_takt + m_streu + 0.008, 0.02, 0.4);
    const double zielT = now / 1000.0 - m_off - verzug;
    if (m_wdh) {
        if (m_wdhStart) {
            m_spielT = m_wdh->von;
            m_wdhStart = false;
            m_zwangSchnitt = true;
            titelSetzen();
        } else {
            m_spielT += dt;
        }
        if (m_spielT >= m_wdh->bis) {
            m_wdh.reset();
            m_wdhEndeMs = double(m_uhr.elapsed());
            m_zwangSchnitt = true;
            m_spielT = zielT;
            m_kameraArt = m_kameraWunsch != QLatin1String("auto") ? m_kameraWunsch : m_autoKamera;
            titelSetzen();
        }
    } else if (m_spielT < 0 || std::abs(zielT - m_spielT) > 0.25) {
        m_spielT = zielT;
    } else {
        m_spielT += dt + (zielT - m_spielT - dt) * std::min(1.0, dt * 3.0);
    }

    // Autos zwischen zwei Proben (auf dem Band stehen, nicht darin oder darueber)
    const double k = 1.0 - std::exp(-dt * 12.0);
    for (Zustand& z : m_zustand) {
        if (z.proben.isEmpty())
            continue;
        const VcProbe s = vcProbeBei(z.proben, m_spielT, m_streckeM);
        z.ist = s.p;
        z.kursIst = s.kurs;
        // Einschlag aus der Kurvenfahrt (Radstand 3,4 m): Lenkwinkel schickt der Server nicht mit.
        const double dreh = winkelDiff(vcProbeBei(z.proben, m_spielT + 0.05, m_streckeM).kurs,
                                       vcProbeBei(z.proben, m_spielT - 0.05, m_streckeM).kurs) / 0.1;
        const double lenkung = s.v > 10 ? std::clamp(std::atan(3.4 * dreh / (s.v / 3.6)), -0.4, 0.4) : 0.0;
        z.lenkung += float((lenkung - z.lenkung) * k);
        z.frac = (s.dist >= 0 && m_streckeM > 0) ? std::fmod(s.dist / m_streckeM, 1.0) : -1;
        if (z.frac >= 0)
            z.ist.setY(float(hoehe(z.frac)));
        if (z.frac >= 0 && m_streckeM > 0) {
            const double d = 10.0 / m_streckeM;                                  // +-10 m
            const double soll = std::atan2(hoehe(z.frac + d) - hoehe(z.frac - d + 1.0), 20.0);
            z.neigung += (soll - z.neigung) * k;
        }
    }
    // Live nur das Feld von jetzt; in der Wiederholung alle, die zu der Zeit fuhren.
    auto zeigen = [this](const Zustand& z) {
        if (z.proben.isEmpty())
            return false;
        return m_wdh ? z.proben.first().t <= m_spielT + 0.5 && z.proben.last().t >= m_spielT - 3.0 : !z.weg;
    };

    // Kamera - Schnitt bei anderen Autos, anderer Kamera oder einem Sprung in der Zeit.
    // Kampf -> Ueberholen derselben zwei Autos bleibt eine Einstellung.
    const VcMotiv& motiv = bildMotiv();
    QList<int> autos = motiv.autos;
    std::sort(autos.begin(), autos.end());
    const bool schnitt = autos != m_kameraAutos || m_kameraArt != m_kameraFuer || m_zwangSchnitt;
    m_kameraAutos = autos;
    m_kameraFuer = m_kameraArt;
    m_zwangSchnitt = false;
    kameraRechnen(dt, schnitt);

    // Bild
    VcFrame f;
    f.view.lookAt(m_auge, m_ziel3, QVector3D(0, 1, 0));
    f.fovY = m_fov;
    const float abstand = (m_auge - m_ziel3).length();
    // Am Auto: Halo und Helm liegen Zentimeter vor der Linse.
    const bool onboard = m_kameraArt == QLatin1String("onboard"), heck = m_kameraArt == QLatin1String("heck");
    f.nearZ = (onboard || heck) ? 0.05f : std::clamp(abstand * 0.05f, 0.25f, 200.f);
    f.farZ = std::max(6000.f, abstand * 4.f);
    f.track = m_streckenNetz;
    f.car = m_autoNetz;
    // Das Kamera-Auto bekommt kein Schild (es steht hinter/unter der Linse).
    const int eigenes = onboard || heck ? m_kameraTraeger : -1;
    QMatrix4x4 proj;
    proj.perspective(m_fov, 16.f / 9.f, f.nearZ, f.farZ);
    const QMatrix4x4 vp = proj * f.view;
    const float rx = 4.f * std::hypot(1.f, proj(0, 0)), ry = 4.f * std::hypot(1.f, proj(1, 1));   // Auto + Schatten: 4 m um die Mitte
    for (auto it = m_zustand.cbegin(); it != m_zustand.cend(); ++it) {
        if (!zeigen(*it))
            continue;
        const QVector4D c = vp * QVector4D(it->ist, 1.f);
        if (std::abs(c.x()) > c.w() + rx || std::abs(c.y()) > c.w() + ry)
            continue;                    // nicht im Bild
        VcInstance in;
        in.model = modell(*it);
        in.lack = it->lack;
        in.lack.akzent.setW(it->lenkung);
        in.reifen = it->reifen;
        f.cars.append(in);
    }
    m_frame = f;

    // Namensschilder: Motiv-Autos + bis zu drei nahe; was sich ueberdeckt, rueckt nach oben.
    QList<QPair<float, int>> nah;
    for (auto it = m_zustand.cbegin(); it != m_zustand.cend(); ++it)
        if (zeigen(*it) && !motiv.autos.contains(it.key()) && it.key() != eigenes)
            nah.append({(it->ist - m_ziel3).length(), it.key()});
    std::sort(nah.begin(), nah.end());
    QList<int> beschriften;
    for (int idx : motiv.autos)
        if (idx != eigenes)
            beschriften.append(idx);
    for (int i = 0; i < nah.size() && i < 3 && nah[i].first < 150.f; ++i)
        beschriften.append(nah[i].second);
    QVariantList schilder;
    QList<QRectF> platz;
    for (int idx : std::as_const(beschriften)) {
        if (schilder.size() >= 6)          // so viele Plaetze hat VirtualCam.qml
            break;
        const auto z = m_zustand.constFind(idx);
        if (z == m_zustand.cend())
            continue;
        const VcCar* c = finde(m_autos, idx);
        // Von oben laege "ueber dem Auto" auf dem Auto - dort das Schild vor die Nase.
        const QVector3D anker = m_kameraArt == QLatin1String("vogel") ? z->ist + vorwaerts(z->kursIst) * 4.f
                                                                      : z->ist + QVector3D(0, 2.2f, 0);
        const QVector4D clip = vp * QVector4D(anker, 1.f);
        if (clip.w() <= 0.1f)
            continue;
        const float x = (clip.x() / clip.w() + 1.f) / 2.f;
        const float y = (1.f - clip.y() / clip.w()) / 2.f;
        if (x < -0.05f || x > 1.05f || y < -0.05f || y > 1.05f)
            continue;
        const QString text = c ? QStringLiteral("P%1 %2").arg(c->pos).arg(c->name.toUpper()) : z->name.toUpper();
        QVariantMap s;
        s.insert("x", x);
        s.insert("text", text);
        s.insert("farbe", QColor::fromRgbF(z->farbe.x(), z->farbe.y(), z->farbe.z()));
        s.insert("haupt", motiv.autos.contains(idx));
        // Einzeln fuers F1-TV-Design (Platzkaestchen, Teamlogo, Name wie im Tower)
        s.insert("pos", c ? c->pos : 0);
        s.insert("name", c ? c->name.toUpper() : z->name.toUpper());
        s.insert("logo", z->logo);
        schilder.append(s);
        // Groesse wie in VirtualCam.qml: 18 px hoch, Text (11 px) + 14 px breit, 4 px ueber dem Anker.
        const double b = (text.size() * 6.6 + 14.0) / BILD_B, h = 18.0 / BILD_H;
        platz.append(QRectF(x - b / 2, y - 4.0 / BILD_H - h, b, h));
    }
    vcSchilderEntzerren(platz);
    QVariantList drin;
    for (int i = 0; i < schilder.size(); ++i) {
        if (platz[i].top() < 0)
            continue;                    // ragte oben aus dem Bild in die Kopfzeile
        QVariantMap s = schilder[i].toMap();
        s.insert("y", platz[i].bottom() + 4.0 / BILD_H);
        drin.append(s);
    }
    m_schilder = drin;
    emit bildChanged();
}

}  // namespace kers::hud
