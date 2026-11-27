#include "vcam_mesh.h"

#include <cmath>

namespace kers::hud {

namespace {

void ecke(VcMesh& m, QVector3D p, QVector3D n, QColor c, float team)
{
    m.vertices << p.x() << p.y() << p.z() << n.x() << n.y() << n.z()
               << float(c.redF()) << float(c.greenF()) << float(c.blueF()) << team;
}

}  // namespace

void vcAddBox(VcMesh& m, QVector3D mitte, QVector3D groesse, QColor farbe, bool teamfarbe)
{
    const QVector3D h = groesse / 2.f;
    const float team = teamfarbe ? 1.f : 0.f;
    // Teamfarbene Teile tragen Weiss als Eckfarbe - der Shader multipliziert mit der Instanzfarbe.
    const QColor c = teamfarbe ? QColor(Qt::white) : farbe;
    // Je Seite: Normale, dann zwei Achsen in der Flaeche.
    struct Seite {
        QVector3D n, u, v;
    };
    static const Seite seiten[6] = {
        {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},  {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},  {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}},
    };
    for (const Seite& s : seiten) {
        const QVector3D z = mitte + s.n * h;
        const QVector3D u = s.u * h;
        const QVector3D v = s.v * h;
        const QVector3D a = z - u - v, b = z + u - v, cc = z + u + v, d = z - u + v;
        for (const QVector3D& p : {a, b, cc, a, cc, d})
            ecke(m, p, s.n, c, team);
    }
}

namespace {

/// Querschnitt eines Keils: Mitte (x, y) bei z, halbe Breite b, halbe Hoehe h.
struct Schnitt {
    float z, x, y, b, h;
};

/// Koerper aus zwei Rechteck-Querschnitten (hinten -> vorn): so laufen Nase und
/// Seitenkaesten spitz zu und faellt die Motorabdeckung ab. Flach schattiert.
void keil(VcMesh& m, Schnitt a, Schnitt e, QColor farbe, bool teamfarbe)
{
    const float team = teamfarbe ? 1.f : 0.f;
    const QColor c = teamfarbe ? QColor(Qt::white) : farbe;
    const QVector3D p[8] = {
        {a.x - a.b, a.y - a.h, a.z}, {a.x + a.b, a.y - a.h, a.z}, {a.x + a.b, a.y + a.h, a.z}, {a.x - a.b, a.y + a.h, a.z},
        {e.x - e.b, e.y - e.h, e.z}, {e.x + e.b, e.y - e.h, e.z}, {e.x + e.b, e.y + e.h, e.z}, {e.x - e.b, e.y + e.h, e.z},
    };
    QVector3D mitte;
    for (const QVector3D& q : p)
        mitte += q / 8.f;
    static const int flaechen[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 3, 7, 4}, {1, 5, 6, 2}, {0, 4, 5, 1}, {3, 2, 6, 7}};
    for (const auto& f : flaechen) {
        const QVector3D q[4] = {p[f[0]], p[f[1]], p[f[2]], p[f[3]]};
        QVector3D n = QVector3D::crossProduct(q[2] - q[0], q[3] - q[1]).normalized();
        if (QVector3D::dotProduct(n, (q[0] + q[1] + q[2] + q[3]) / 4.f - mitte) < 0)
            n = -n;                                  // nach aussen
        for (const int i : {0, 1, 2, 0, 2, 3})
            ecke(m, q[i], n, c, team);
    }
}

/// Zylinder um `achse` (Einheitsvektor): Reifen, Felgen, Helm. Mantel weich schattiert.
void zylinder(VcMesh& m, QVector3D mitte, QVector3D achse, float r, float laenge, QColor farbe, int n = 16)
{
    const QVector3D u =
        QVector3D::crossProduct(achse, std::abs(achse.y()) > 0.9f ? QVector3D(1, 0, 0) : QVector3D(0, 1, 0)).normalized();
    const QVector3D v = QVector3D::crossProduct(achse, u);
    const QVector3D halb = achse * (laenge / 2.f);
    auto rand = [&](int i) {
        const float w = float(i) / float(n) * 6.2831853f;
        return u * std::cos(w) + v * std::sin(w);
    };
    for (int i = 0; i < n; ++i) {
        const QVector3D d0 = rand(i), d1 = rand(i + 1);
        const QVector3D a0 = mitte + d0 * r - halb, a1 = mitte + d1 * r - halb;
        const QVector3D b0 = mitte + d0 * r + halb, b1 = mitte + d1 * r + halb;
        ecke(m, a0, d0, farbe, 0.f); ecke(m, a1, d1, farbe, 0.f); ecke(m, b1, d1, farbe, 0.f);
        ecke(m, a0, d0, farbe, 0.f); ecke(m, b1, d1, farbe, 0.f); ecke(m, b0, d0, farbe, 0.f);
        for (const float s : {1.f, -1.f}) {          // Deckel
            const QVector3D z = mitte + halb * s;
            ecke(m, z, achse * s, farbe, 0.f);
            ecke(m, z + d0 * r, achse * s, farbe, 0.f);
            ecke(m, z + d1 * r, achse * s, farbe, 0.f);
        }
    }
}

}  // namespace

std::shared_ptr<const VcMesh> vcCarMesh()
{
    // Grob ein 2026er Auto: 5,4 m lang, 1,9 m breit, Radstand 3,35 m, Raeder 0,72 m.
    // Was die Kameras brauchen, sitzt fest: Onboard (0 / 1,25 / -0,42) schaut ueber
    // Helm, Halo, Lenkrad und Vorderreifen; Heck (0 / 1,45 / -0,35) ueber Motorabdeckung,
    // Finne und Heckfluegel.
    auto m = std::make_shared<VcMesh>();
    VcMesh& a = *m;
    const QColor dunkel(24, 26, 32);                 // Kohlefaser
    const QColor reifen(16, 16, 18);
    const QColor felge(92, 94, 102);
    const QColor halo(44, 46, 54);                   // heller als die Reifen
    const QVector3D quer(1, 0, 0), hoch(0, 1, 0);

    // Rumpf (Teamfarbe)
    keil(a, {-0.25f, 0, 0.50f, 0.36f, 0.24f}, {1.35f, 0, 0.48f, 0.25f, 0.20f}, {}, true);     // Monocoque
    keil(a, {1.35f, 0, 0.46f, 0.22f, 0.17f}, {3.05f, 0, 0.24f, 0.09f, 0.07f}, {}, true);      // Nase, faellt ab
    keil(a, {-1.45f, 0, 0.36f, 0.33f, 0.16f}, {0.35f, 0, 0.50f, 0.70f, 0.20f}, {}, true);     // Seitenkaesten
    keil(a, {-0.75f, 0, 0.86f, 0.20f, 0.27f}, {-0.35f, 0, 0.86f, 0.17f, 0.27f}, {}, true);    // Airbox
    keil(a, {-2.15f, 0, 0.45f, 0.10f, 0.10f}, {-0.75f, 0, 0.80f, 0.24f, 0.28f}, {}, true);    // Motorabdeckung
    keil(a, {-2.30f, 0, 0.82f, 0.012f, 0.12f}, {-0.90f, 0, 1.02f, 0.012f, 0.10f}, {}, true);  // Finne
    for (const float x : {0.5f, -0.5f})
        vcAddBox(a, {x, 0.56f, 0.36f}, {0.36f, 0.14f, 0.03f}, dunkel, false);                // Kuehleinlaesse
    vcAddBox(a, {0, 1.03f, -0.34f}, {0.16f, 0.12f, 0.02f}, dunkel, false);                   // Airbox-Einlass

    // Boden, Diffusor, Regenlicht
    keil(a, {-2.0f, 0, 0.06f, 0.50f, 0.03f}, {0.9f, 0, 0.06f, 0.75f, 0.03f}, dunkel, false);
    keil(a, {-2.6f, 0, 0.16f, 0.50f, 0.10f}, {-1.9f, 0, 0.10f, 0.50f, 0.05f}, dunkel, false);
    vcAddBox(a, {0, 0.36f, -2.63f}, {0.1f, 0.05f, 0.02f}, QColor(255, 40, 40), false);

    // Cockpit: Rand, Fahrer, Lenkrad, Halo, Spiegel
    vcAddBox(a, {0, 0.735f, 0.2f}, {0.42f, 0.04f, 0.8f}, dunkel, false);
    zylinder(a, {0, 0.85f, 0.08f}, hoch, 0.12f, 0.2f, QColor(228, 230, 236), 12);           // Helm
    vcAddBox(a, {0, 0.88f, 0.195f}, {0.2f, 0.06f, 0.02f}, dunkel, false);                   // Visier
    vcAddBox(a, {0, 0.8f, 0.5f}, {0.28f, 0.14f, 0.04f}, dunkel, false);                     // Lenkrad
    for (const float x : {0.27f, -0.27f})
        vcAddBox(a, {x, 0.97f, 0.25f}, {0.045f, 0.045f, 0.8f}, halo, false);                // Halo-Buegel
    vcAddBox(a, {0, 0.97f, 0.68f}, {0.585f, 0.045f, 0.06f}, halo, false);                  // Halo vorn
    vcAddBox(a, {0, 0.85f, 0.72f}, {0.06f, 0.2f, 0.06f}, halo, false);                     // Mittelstrebe
    for (const float s : {1.f, -1.f}) {
        vcAddBox(a, {0.40f * s, 0.80f, 0.62f}, {0.16f, 0.07f, 0.05f}, {}, true);            // Spiegel
        vcAddBox(a, {0.30f * s, 0.77f, 0.62f}, {0.10f, 0.02f, 0.02f}, dunkel, false);
    }

    // Frontfluegel: Hauptblatt, schraeger Flap, Endplatten
    vcAddBox(a, {0, 0.09f, 3.22f}, {1.85f, 0.03f, 0.42f}, dunkel, false);
    keil(a, {2.98f, 0, 0.18f, 0.87f, 0.015f}, {3.18f, 0, 0.12f, 0.87f, 0.015f}, {}, true);
    for (const float s : {1.f, -1.f})
        vcAddBox(a, {0.93f * s, 0.15f, 3.2f}, {0.03f, 0.2f, 0.5f}, dunkel, false);

    // Heckfluegel: Hauptblatt, Flap, Endplatten, Pylon, Beam-Wing
    vcAddBox(a, {0, 0.93f, -2.47f}, {1.0f, 0.05f, 0.32f}, dunkel, false);
    vcAddBox(a, {0, 1.06f, -2.40f}, {1.0f, 0.04f, 0.2f}, {}, true);
    for (const float s : {1.f, -1.f})
        vcAddBox(a, {0.52f * s, 0.82f, -2.42f}, {0.03f, 0.56f, 0.56f}, dunkel, false);
    vcAddBox(a, {0, 0.62f, -2.35f}, {0.05f, 0.5f, 0.08f}, dunkel, false);
    vcAddBox(a, {0, 0.40f, -2.45f}, {0.8f, 0.04f, 0.14f}, dunkel, false);

    // Raeder mit Felge und Querlenkern (vorn schmaler)
    struct Rad { float z, x, breite; };
    for (const Rad& r : {Rad{1.75f, 0.80f, 0.30f}, Rad{-1.6f, 0.78f, 0.38f}}) {
        for (const float s : {1.f, -1.f}) {
            zylinder(a, {r.x * s, 0.36f, r.z}, quer, 0.36f, r.breite, reifen, 18);
            zylinder(a, {(r.x + r.breite / 2.f + 0.005f) * s, 0.36f, r.z}, quer, 0.22f, 0.012f, felge, 12);
            const float innen = r.z > 0 ? 0.2f : 0.34f, aussen = r.x - r.breite / 2.f;
            for (const float y : {0.29f, 0.46f})
                vcAddBox(a, {(innen + aussen) / 2.f * s, y, r.z}, {aussen - innen, 0.025f, 0.06f}, dunkel, false);
        }
    }
    return m;
}

namespace {

/// Ein flaches Viereck (zwei Dreiecke), Normale nach oben.
void viereck(VcMesh& m, QVector3D a, QVector3D b, QVector3D c, QVector3D d, QColor farbe)
{
    for (const QVector3D& p : {a, b, c, a, c, d})
        ecke(m, p, {0, 1, 0}, farbe, 0.f);
}

/// Linke Seite zur Fahrtrichtung t (rechtshaendig, y oben): y x t.
QVector3D links(QVector3D t)
{
    return QVector3D(t.z(), 0, -t.x()).normalized();
}

}  // namespace

std::shared_ptr<const VcMesh> vcStreckenNetz(const QList<QVector3D>& p, int startIdx, float breite)
{
    auto m = std::make_shared<VcMesh>();
    const int n = int(p.size());
    if (n < 3)
        return m;
    const QColor asphalt(48, 52, 60);
    const QColor linie(205, 210, 220);
    const QColor boden(20, 24, 29);
    const float h = breite / 2.f;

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
    for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        const QVector3D li = links(tangente(i)), lj = links(tangente(j));
        // Band
        viereck(*m, p[i] + li * h, p[i] - li * h, p[j] - lj * h, p[j] + lj * h, asphalt);
        // Randlinien (0,5 m breit, knapp ueber dem Band)
        const QVector3D hoch(0, 0.05f, 0);
        for (const float s : {1.f, -1.f}) {
            viereck(*m, p[i] + li * (s * h) + hoch, p[i] + li * (s * (h - 0.5f)) + hoch,
                    p[j] + lj * (s * (h - 0.5f)) + hoch, p[j] + lj * (s * h) + hoch, linie);
        }
    }
    // Start/Ziel: weisser Strich quer, 2 m lang
    const int s = ((startIdx % n) + n) % n;
    const QVector3D t = tangente(s), l = links(t), hoch(0, 0.08f, 0);
    viereck(*m, p[s] + l * h + hoch, p[s] - l * h + hoch, p[s] - l * h + t * 2.f + hoch,
            p[s] + l * h + t * 2.f + hoch, QColor(240, 240, 240));
    return m;
}

}  // namespace kers::hud
