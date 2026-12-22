#include "vcam_mesh.h"

#include <QJsonArray>

#include <algorithm>
#include <array>
#include <cmath>

namespace kers::hud {

namespace {

/// Ein flaches Viereck (zwei Dreiecke), Normale nach oben.
void viereck(VcMesh& m, QVector3D a, QVector3D b, QVector3D c, QVector3D d, QColor farbe)
{
    // Am Stueck statt Wert fuer Wert: die Strecke hat 100.000 Ecken und wird im Fahren neu gebaut.
    const qsizetype alt = m.vertices.size();
    m.vertices.resizeForOverwrite(alt + 6 * VcMesh::FLOATS);
    float* v = m.vertices.data() + alt;
    const float r = float(farbe.redF()), g = float(farbe.greenF()), bl = float(farbe.blueF());
    for (const QVector3D& p : {a, b, c, a, c, d})
        for (const float w : {p.x(), p.y(), p.z(), 0.f, 1.f, 0.f, r, g, bl, 0.f})
            *v++ = w;
}

/// Linke Seite zur Fahrtrichtung t (rechtshaendig, y oben): y x t.
QVector3D links(QVector3D t)
{
    return QVector3D(t.z(), 0, -t.x()).normalized();
}

}  // namespace

QList<QVector2D> vcRandAbstaende(const QList<QVector3D>& p, const QList<double>& frac,
                                 const QList<VcRandPt>& randA, const QList<VcRandPt>& randB, float breite)
{
    const int n = int(p.size());
    const float h = breite / 2.f;
    QList<QVector2D> raus(n, QVector2D(h, h));
    if (n < 10 || frac.size() != n)
        return raus;
    auto sortiert = [](QList<VcRandPt> r) {
        r.removeIf([](const VcRandPt& q) { return q.frac < 0 || q.frac > 1; });
        std::sort(r.begin(), r.end(), [](const VcRandPt& a, const VcRandPt& b) { return a.frac < b.frac; });
        return r;
    };
    const QList<VcRandPt> a = sortiert(randA), b = sortiert(randB);
    if (a.size() < 20 || b.size() < 20)
        return raus;
    // Randpunkt beim Rundenanteil f: zwischen den Nachbarn, ueber die Ziellinie hinweg.
    auto bei = [](const QList<VcRandPt>& r, double f) {
        const auto it = std::lower_bound(r.begin(), r.end(), f, [](const VcRandPt& q, double v) { return q.frac < v; });
        const VcRandPt& hi = it == r.end() ? r.first() : *it;
        const VcRandPt& lo = it == r.begin() ? r.last() : *(it - 1);
        const double fh = hi.frac < lo.frac ? hi.frac + 1.0 : hi.frac;
        const double ff = f < lo.frac ? f + 1.0 : f;
        const double t = fh > lo.frac ? std::clamp((ff - lo.frac) / (fh - lo.frac), 0.0, 1.0) : 0.0;
        return QVector2D(float(lo.x + (hi.x - lo.x) * t), float(lo.z + (hi.z - lo.z) * t));
    };
    // Je Konturpunkt: seitlicher Abstand beider Raender entlang links(). Liegt ein Randpunkt
    // weit vor oder hinter dem Konturpunkt, passt der Rundenanteil dort nicht.
    QList<float> da(n), db(n);
    QList<bool> ok(n, false);
    for (int i = 0; i < n; ++i) {
        if (frac[i] < 0 || frac[i] > 1)
            continue;
        const QVector3D t3 = (p[(i + 1) % n] - p[(i - 1 + n) % n]).normalized(), l3 = links(t3);
        const QVector2D c(p[i].x(), p[i].z()), t(t3.x(), t3.z()), l(l3.x(), l3.z());
        const QVector2D qa = bei(a, frac[i]) - c, qb = bei(b, frac[i]) - c;
        da[i] = QVector2D::dotProduct(qa, l);
        db[i] = QVector2D::dotProduct(qb, l);
        ok[i] = std::abs(QVector2D::dotProduct(qa, t)) < 25.f && std::abs(QVector2D::dotProduct(qb, t)) < 25.f;
    }
    // Welcher Rand auf der links()-Seite liegt, entscheidet die Mehrheit - nicht die Achsen.
    int mehr = 0;
    for (int i = 0; i < n; ++i)
        if (ok[i])
            mehr += da[i] > db[i] ? 1 : -1;
    QList<float> plus(n, h), minus(n, h);
    for (int i = 0; i < n; ++i) {
        const float l = mehr >= 0 ? da[i] : db[i], r = mehr >= 0 ? -db[i] : -da[i];
        // 4 bis 40 m breit, die Kontur hoechstens 3 m neben dem Asphalt (Ideallinie ueber den Randstein)
        if (ok[i] && l + r >= 4.f && l + r <= 40.f && l >= -3.f && r >= -3.f) {
            plus[i] = l;
            minus[i] = r;
        }
    }
    // Glaetten: gleitender Mittelwert ueber 9 Punkte (~45 m), im Kreis - die Messfahrt
    // schlingert, die Strecke nicht.
    for (int i = 0; i < n; ++i) {
        float sp = 0, sm = 0;
        for (int k = -4; k <= 4; ++k) {
            sp += plus[(i + k + n) % n];
            sm += minus[(i + k + n) % n];
        }
        raus[i] = QVector2D(sp / 9.f, sm / 9.f);
    }
    return raus;
}

VcBau vcBauAus(const QJsonObject& o)
{
    VcBau b;
    for (int k : {0, 1}) {
        const QJsonArray a = o.value(k ? QLatin1String("r") : QLatin1String("l")).toArray();   // x, z, x, z ... in dm
        for (int i = 0; i + 1 < a.size(); i += 2)
            b.rand[k].append(QVector2D(float(a[i].toDouble() / 10), float(a[i + 1].toDouble() / 10)));
        b.streifen[k].resize(b.rand[k].size());
    }
    const int n = int(b.rand[0].size());
    if (n < 50 || b.rand[1].size() != n)
        return {};
    for (const QJsonValue& v : o.value(QLatin1String("f")).toArray()) {   // [Art, Seite, ab Punkt, Breiten in dm ...]
        const QJsonArray f = v.toArray();
        const int art = f.at(0).toInt(-1), seite = f.at(1).toInt(-1), ab = f.at(2).toInt(-1);
        if (art < 0 || art > 2 || seite < 0 || seite > 1 || ab < 0)
            continue;
        for (int i = 3; i < f.size() && ab + i - 3 < n; ++i)
            b.streifen[seite][ab + i - 3][size_t(art)] = float(std::clamp(f[i].toDouble() / 10, 0.0, 30.0));
    }
    // Punkte alle 4 m: auf Geraden genug, in engen Kurven eckig. Dort runde Zwischenpunkte.
    VcBau r;
    r.gelb = o.value(QLatin1String("gelb")).toBool();
    auto knick = [&](int k, int i) {
        const QVector2D u = b.rand[k][i] - b.rand[k][(i + n - 1) % n], v = b.rand[k][(i + 1) % n] - b.rand[k][i];
        return std::abs(std::atan2(u.x() * v.y() - u.y() * v.x(), QVector2D::dotProduct(u, v))) * 57.3f;
    };
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        const float grad = std::max({knick(0, i), knick(0, j), knick(1, i), knick(1, j)});
        const int teile = grad > 12 ? 4 : grad > 4 ? 2 : 1;
        for (int q = 0; q < teile; ++q) {
            const float t = float(q) / teile;
            for (int k : {0, 1}) {                      // Catmull-Rom durch die Nachbarn
                const QVector2D p0 = b.rand[k][(i + n - 1) % n], p1 = b.rand[k][i], p2 = b.rand[k][j], p3 = b.rand[k][(i + 2) % n];
                r.rand[k].append(p1 + 0.5f * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0))));
                std::array<float, 3> w;
                for (size_t a = 0; a < 3; ++a)
                    w[a] = b.streifen[k][i][a] + (b.streifen[k][j][a] - b.streifen[k][i][a]) * t;
                r.streifen[k].append(w);
            }
            r.anteil.append((i + double(t)) / n);
            r.farbe.append(teile == 1 ? 0 : 2 * q < teile ? 1 : 2);
        }
    }
    return r;
}

std::shared_ptr<const VcMesh> vcStreckenNetz(const QList<QVector3D>& p, int startIdx, const QList<VcKurve>& kurven,
                                             const QList<QVector3D>& gasse, float breite,
                                             const QList<QVector2D>& raender, const VcBau* bau)
{
    auto m = std::make_shared<VcMesh>();
    const int n = int(p.size());
    if (n < 3)
        return m;
    const QColor asphalt(48, 52, 60);
    const QColor linie(205, 210, 220);
    const QColor boden(20, 24, 29);
    const float h = breite / 2.f;
    if (bau && bau->rand[0].size() != n)
        bau = nullptr;
    if (bau)
        m->vertices.reserve(qsizetype(n) * 64 * VcMesh::FLOATS);

    // Boden: unter dem tiefsten Punkt, 6 km Rand um die Strecke
    float minX = p[0].x(), maxX = minX, minZ = p[0].z(), maxZ = minZ, minY = p[0].y();
    for (const QVector3D& q : p) {
        minX = std::min(minX, q.x()); maxX = std::max(maxX, q.x());
        minZ = std::min(minZ, q.z()); maxZ = std::max(maxZ, q.z());
        minY = std::min(minY, q.y());
    }
    const float r = 6000.f, y0 = minY - 0.6f;   // Rand bis hinter den Horizont
    viereck(*m, {minX - r, y0, minZ - r}, {maxX + r, y0, minZ - r}, {maxX + r, y0, maxZ + r},
            {minX - r, y0, maxZ + r}, boden);

    auto tangente = [&](int i) { return (p[(i + 1) % n] - p[(i - 1 + n) % n]).normalized(); };
    // Rand bei Punkt i auf Seite s (+1 = links(), -1 = andere), e Meter weiter nach aussen:
    // gemessen (Strecke einmessen) oder halbe Breite um die Kontur.
    const bool gemessen = raender.size() == n;
    auto kante = [&](int i, float s, float e) {
        if (bau) {
            const QVector2D a = bau->rand[s > 0 ? 0 : 1][i];
            const QVector2D q = a + (a - bau->rand[s > 0 ? 1 : 0][i]).normalized() * e;
            return QVector3D(q.x(), p[i].y(), q.y());
        }
        const float d = gemessen ? (s > 0 ? raender[i].x() : raender[i].y()) : h;
        return p[i] + links(tangente(i)) * (s * (d + e));
    };
    const QColor rot(205, 38, 38), weiss(226, 228, 232);
    // Vermessen: neben dem Asphalt liegen Randstein, gruene Flaeche und Kies, danach bis 1,4 m Boden.
    // Rand von Streifen b (0..4) bei Punkt i; laeuft einer aus, endet er spitz.
    auto aussen = [&](int i, float s, int b) {
        const std::array<float, 3>& w = bau->streifen[s > 0 ? 0 : 1][i];
        const float e = (b > 0 ? w[0] : 0) + (b > 1 ? w[1] : 0) + (b > 2 ? w[2] : 0);
        return b > 3 ? std::max(e, 1.4f) : e;
    };
    const QColor flaeche[] = {bau && bau->gelb ? QColor(226, 184, 20) : weiss, QColor(28, 104, 88), QColor(122, 106, 80), boden};
    const float lage[] = {0.04f, -0.12f, -0.12f, -0.15f};
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        // Band
        viereck(*m, kante(i, 1, 0), kante(i, -1, 0), kante(j, -1, 0), kante(j, 1, 0), asphalt);
        // Randlinien (0,5 m breit, knapp ueber dem Band)
        const QVector3D hoch(0, 0.05f, 0);
        for (const float s : {1.f, -1.f}) {
            viereck(*m, kante(i, s, 0) + hoch, kante(i, s, -0.5f) + hoch, kante(j, s, -0.5f) + hoch,
                    kante(j, s, 0) + hoch, linie);
        }
        // Daneben 1,4 m Rand (fuer die Randsteine) und darunter eine Wand bis zum Boden:
        // die Strecke steht auf "Gelaende". Ohne sah man hoeher gelegene Stuecke von unten
        // als schwebendes Band (Fabian 28.11.: "man sieht die Strecke durch").
        const QVector3D tiefer(0, -0.15f, 0);   // unter der Boxengasse (-0,08): wo sie dicht daneben liegt, bleibt sie sichtbar
        for (const float s : {1.f, -1.f}) {
            if (bau) {
                for (int b = 0; b < 4; ++b) {
                    const float i0 = aussen(i, s, b), i1 = aussen(i, s, b + 1), j0 = aussen(j, s, b), j1 = aussen(j, s, b + 1);
                    if (i1 <= i0 && j1 <= j0)
                        continue;
                    const QVector3D y(0, lage[b], 0);
                    const QVector3D a0 = kante(i, s, i0) + y, a1 = kante(i, s, i1) + y, b0 = kante(j, s, j0) + y, b1 = kante(j, s, j1) + y;
                    if (b == 0 && bau->farbe[i] > 0) {
                        viereck(*m, a0, a1, b1, b0, bau->farbe[i] == 1 ? rot : flaeche[0]);
                    } else if (b == 0) {                    // Randstein: zwei Streifen je Abschnitt (~2 m)
                        const QVector3D m0 = (a0 + b0) / 2.f, m1 = (a1 + b1) / 2.f;
                        viereck(*m, a0, a1, m1, m0, rot);
                        viereck(*m, m0, m1, b1, b0, flaeche[0]);
                    } else {
                        viereck(*m, a0, a1, b1, b0, flaeche[b]);
                    }
                }
                const QVector3D wi = kante(i, s, aussen(i, s, 4)) + tiefer, wj = kante(j, s, aussen(j, s, 4)) + tiefer;
                viereck(*m, wi, QVector3D(wi.x(), y0, wi.z()), QVector3D(wj.x(), y0, wj.z()), wj, boden);
                continue;
            }
            const QVector3D ai = kante(i, s, 0) + tiefer, aj = kante(j, s, 0) + tiefer;
            const QVector3D bi = kante(i, s, 1.4f) + tiefer, bj = kante(j, s, 1.4f) + tiefer;
            viereck(*m, ai, bi, bj, aj, boden);
            viereck(*m, bi, QVector3D(bi.x(), y0, bi.z()), QVector3D(bj.x(), y0, bj.z()), bj, boden);
        }
    }
    // Randsteine: innen ueber die ganze Kurve, aussen vom Scheitel bis zum Ausgang -
    // 1,4 m breit neben dem Band, rot und weiss im Wechsel (zwei Streifen je Abschnitt).
    auto randstein = [&](int i, float seite) {
        const int j = (i + 1) % n;
        const QVector3D hoch(0, 0.04f, 0);
        const QVector3D a0 = kante(i, seite, 0) + hoch, a1 = kante(i, seite, 1.4f) + hoch;
        const QVector3D b0 = kante(j, seite, 0) + hoch, b1 = kante(j, seite, 1.4f) + hoch;
        const QVector3D m0 = (a0 + b0) / 2.f, m1 = (a1 + b1) / 2.f;
        viereck(*m, a0, a1, m1, m0, rot);
        viereck(*m, m0, m1, b1, b0, weiss);
    };
    auto entlang = [n](int von, int bis, const auto& f) {
        for (int i = von, k = 0; k < n; i = (i + 1) % n, ++k) {
            f(i);
            if (i == bis)
                break;
        }
    };
    for (const VcKurve& k : kurven) {
        const float innen = k.links ? 1.f : -1.f;            // links() zeigt nach links
        entlang(k.von, k.bis, [&](int i) { randstein(i, innen); });
        entlang(k.scheitel, (k.bis + 2) % n, [&](int i) { randstein(i, -innen); });
    }

    // Boxengasse: offener Weg, 10 m breit, etwas dunkler und knapp unter der Strecke -
    // an den Anschluessen liegt die Strecke oben.
    const int g = int(gasse.size());
    if (g >= 2) {
        const QColor boxAsphalt(42, 46, 54);
        auto tg = [&](int i) { return (gasse[std::min(i + 1, g - 1)] - gasse[std::max(i - 1, 0)]).normalized(); };
        const QVector3D tief(0, -0.08f, 0), linieHoch(0, -0.06f, 0);   // Abstaende fuer die Tiefe der Onboard (nah 5 cm)
        for (int i = 0; i + 1 < g; ++i) {
            const QVector3D li = links(tg(i)), lj = links(tg(i + 1));
            viereck(*m, gasse[i] + li * 5.f + tief, gasse[i] - li * 5.f + tief, gasse[i + 1] - lj * 5.f + tief,
                    gasse[i + 1] + lj * 5.f + tief, boxAsphalt);
            for (const float s : {1.f, -1.f}) {
                viereck(*m, gasse[i] + li * (s * 5.f) + linieHoch, gasse[i] + li * (s * 4.7f) + linieHoch,
                        gasse[i + 1] + lj * (s * 4.7f) + linieHoch, gasse[i + 1] + lj * (s * 5.f) + linieHoch, linie);
                const QVector3D a = gasse[i] + li * (s * 5.f) + tief, b = gasse[i + 1] + lj * (s * 5.f) + tief;
                viereck(*m, a, QVector3D(a.x(), y0, a.z()), QVector3D(b.x(), y0, b.z()), b, boden);   // Wand wie oben
            }
        }
    }

    // Start/Ziel: weisser Strich quer, 2 m lang
    const int s = ((startIdx % n) + n) % n;
    const QVector3D t = tangente(s), hoch(0, 0.08f, 0);
    viereck(*m, kante(s, 1, 0) + hoch, kante(s, -1, 0) + hoch, kante(s, -1, 0) + t * 2.f + hoch,
            kante(s, 1, 0) + t * 2.f + hoch, QColor(240, 240, 240));
    return m;
}

}  // namespace kers::hud
