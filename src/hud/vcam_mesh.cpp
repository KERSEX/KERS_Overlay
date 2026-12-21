#include "vcam_mesh.h"

#include <QJsonArray>

#include <algorithm>
#include <array>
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

// Teamfarbene Teile: die Eckfarbe ist die Helligkeit (Weiss = volle Teamfarbe),
// der Shader multipliziert sie mit der Instanzfarbe.

/// Querschnitt: Mitte (x, y) bei z, halbe Breite b, halbe Hoehe h.
struct Schnitt {
    float z, x, y, b, h;
};

/// Sechsflaechner aus 8 Ecken: 0-3 ein Ende, 4-7 das andere (je unten links, unten
/// rechts, oben rechts, oben links). Flach schattiert - Keile, Fluegelblaetter, Platten.
void koerper(VcMesh& m, const std::array<QVector3D, 8>& p, QColor farbe, bool teamfarbe)
{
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
            ecke(m, q[i], n, farbe, teamfarbe ? 1.f : 0.f);
    }
}

/// Keil zwischen zwei Rechteck-Querschnitten (Boden, Diffusor).
void keil(VcMesh& m, Schnitt a, Schnitt e, QColor farbe, bool teamfarbe)
{
    koerper(m,
            {QVector3D{a.x - a.b, a.y - a.h, a.z}, {a.x + a.b, a.y - a.h, a.z}, {a.x + a.b, a.y + a.h, a.z},
             {a.x - a.b, a.y + a.h, a.z}, {e.x - e.b, e.y - e.h, e.z}, {e.x + e.b, e.y - e.h, e.z},
             {e.x + e.b, e.y + e.h, e.z}, {e.x - e.b, e.y + e.h, e.z}},
            farbe, teamfarbe);
}

struct Stil {
    QColor farbe = Qt::white;
    bool team = false;
    QColor unten;          // Unterseite (Normale nach unten), ungueltig = farbe
    QColor deckel;         // beide Enden, ungueltig = farbe
    float rund = 2.f;      // Superellipse: 2 = Ellipse, 4 = fast eckig
    int um = 16;           // Punkte je Ring
};

/// Glatter Koerper durch Querschnitte (Superellipsen entlang z): Nase, Monocoque,
/// Seitenkaesten, Airbox, Helm, Reifen. Weich schattiert, Enden geschlossen.
/// `lage` dreht/verschiebt das Ganze (Raeder, Rohre).
void rumpf(VcMesh& m, const QList<Schnitt>& s, const Stil& st, const QMatrix4x4& lage = QMatrix4x4())
{
    const int n = int(s.size()), u = st.um;
    if (n < 2 || u < 3)
        return;
    const float e = 2.f / st.rund;
    QVector<QVector3D> p(n * u);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < u; ++j) {
            const float w = 6.2831853f * float(j) / float(u);
            const float c = std::cos(w), sn = std::sin(w);
            p[i * u + j] = {s[i].x + s[i].b * std::copysign(std::pow(std::abs(c), e), c),
                            s[i].y + s[i].h * std::copysign(std::pow(std::abs(sn), e), sn), s[i].z};
        }
    }
    auto P = [&](int i, int j) { return p[std::clamp(i, 0, n - 1) * u + (j + u) % u]; };
    // Normale = Umfang x Laenge: Ringe laufen gegen den Uhrzeigersinn, bei aufsteigendem z zeigt das nach aussen.
    const float vz = s.last().z >= s.first().z ? 1.f : -1.f;
    QVector<QVector3D> nv(n * u);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < u; ++j)
            nv[i * u + j] = QVector3D::crossProduct(P(i, j + 1) - P(i, j - 1), P(i + 1, j) - P(i - 1, j)).normalized() * vz;

    auto setze = [&](QVector3D q, QVector3D nn, QColor c, bool team) {
        ecke(m, lage.map(q), lage.mapVector(nn).normalized(), c, team ? 1.f : 0.f);
    };
    for (int i = 0; i + 1 < n; ++i) {
        for (int j = 0; j < u; ++j) {
            const int a = i * u + j, b = i * u + (j + 1) % u, c = (i + 1) * u + (j + 1) % u, d = (i + 1) * u + j;
            const bool drunter = st.unten.isValid() && (nv[a] + nv[b] + nv[c] + nv[d]).y() < -1.2f;   // Mittel < -0,3
            for (const int k : {a, b, c, a, c, d})
                setze(p[k], nv[k], drunter ? st.unten : st.farbe, st.team && !drunter);
        }
    }
    const QColor dk = st.deckel.isValid() ? st.deckel : st.farbe;
    for (const int i : {0, n - 1}) {
        const QVector3D mitte(s[i].x, s[i].y, s[i].z);
        const QVector3D nn(0, 0, (i == 0 ? -1.f : 1.f) * vz);
        for (int j = 0; j < u; ++j) {
            setze(mitte, nn, dk, st.team && !st.deckel.isValid());
            setze(P(i, j), nn, dk, st.team && !st.deckel.isValid());
            setze(P(i, j + 1), nn, dk, st.team && !st.deckel.isValid());
        }
    }
}

/// Rohr von a nach b: Halo, Querlenker, Spiegelhalter.
void rohr(VcMesh& m, QVector3D a, QVector3D b, float r, QColor farbe, int um = 6)
{
    const QVector3D z = (b - a).normalized();
    const QVector3D x =
        QVector3D::crossProduct(std::abs(z.y()) > 0.9f ? QVector3D(1, 0, 0) : QVector3D(0, 1, 0), z).normalized();
    const QVector3D y = QVector3D::crossProduct(z, x);
    const QMatrix4x4 lage(x.x(), y.x(), z.x(), a.x(), x.y(), y.y(), z.y(), a.y(), x.z(), y.z(), z.z(), a.z(), 0, 0, 0, 1);
    rumpf(m, {{0, 0, 0, r, r}, {(b - a).length(), 0, 0, r, r}}, {farbe, false, {}, {}, 2.f, um}, lage);
}

/// Ein Profil eines Fluegelblatts bei x: Vorderkante (z, y), Hinterkante (z, y), Dicke.
struct Profil {
    float x, zv, yv, zh, yh, d;
};

/// Fluegelblatt, links und rechts gleich: Profile von der Mitte (x = 0) nach aussen.
void blatt(VcMesh& m, const QList<Profil>& pr, QColor farbe, bool teamfarbe)
{
    for (const float s : {1.f, -1.f}) {
        for (int i = 0; i + 1 < pr.size(); ++i) {
            std::array<QVector3D, 8> p;
            for (int k = 0; k < 2; ++k) {
                const Profil& q = pr[i + k];
                p[k * 4 + 0] = {q.x * s, q.yv - q.d / 2, q.zv};
                p[k * 4 + 1] = {q.x * s, q.yh - q.d / 2, q.zh};
                p[k * 4 + 2] = {q.x * s, q.yh + q.d / 2, q.zh};
                p[k * 4 + 3] = {q.x * s, q.yv + q.d / 2, q.zv};
            }
            koerper(m, p, farbe, teamfarbe);
        }
    }
}

struct ZY {
    float z, y;
};

/// Senkrechte Platte bei x, Dicke d (Endplatten, Leitbleche, Pylon): Ecken vorn unten,
/// vorn oben, hinten oben, hinten unten.
void platte(VcMesh& m, float x, float d, ZY vu, ZY vo, ZY ho, ZY hu, QColor farbe, bool teamfarbe)
{
    std::array<QVector3D, 8> p;
    for (int k = 0; k < 2; ++k) {
        const float px = x + (k ? d : -d) / 2;
        p[k * 4 + 0] = {px, vu.y, vu.z};
        p[k * 4 + 1] = {px, hu.y, hu.z};
        p[k * 4 + 2] = {px, ho.y, ho.z};
        p[k * 4 + 3] = {px, vo.y, vo.z};
    }
    koerper(m, p, farbe, teamfarbe);
}

}  // namespace

std::shared_ptr<const VcMesh> vcCarMesh()
{
    // Nach den 2026er Regeln (FIA-Bilder, Massstab ueber den Radstand): 3,4 m Radstand,
    // 1,9 m breit, ~5,3 m lang, Raeder 0,71 m ohne Abdeckungen, Frontfluegel 1,78 m mit
    // drei Elementen, Leitbleche vor den Seitenkaesten, kein Beam-Wing, grosser Diffusor,
    // rote Lichter an den Heckfluegel-Endplatten.
    // Ursprung: zwischen den Achsen am Boden, Nase nach +z. Die Kameras in vcam.cpp:
    // Onboard (0 / 1,25 / -0,42) ueber Helm, Halo und Vorderraeder, Heck (0 / 1,45 / -0,35)
    // ueber Airbox und Heckfluegel.
    auto m = std::make_shared<VcMesh>();
    VcMesh& a = *m;
    const QColor team(Qt::white), teamDunkel(150, 150, 150);     // Instanzfarbe voll / gedaempft
    const QColor kohle(24, 26, 32), reifen(18, 18, 20), felge(58, 60, 66), halo(44, 46, 54), rot(255, 40, 40);
    const float vA = 1.70f, hA = -1.70f;                         // Achsen

    // Rumpf: Crashstruktur, Motorabdeckung, Monocoque, Nase (bis auf das Hauptblatt)
    rumpf(a,
          {{-2.36f, 0, 0.32f, 0.05f, 0.06f}, {-2.15f, 0, 0.34f, 0.08f, 0.10f}, {-1.75f, 0, 0.38f, 0.12f, 0.17f},
           {-1.20f, 0, 0.42f, 0.18f, 0.25f}, {-0.65f, 0, 0.46f, 0.24f, 0.32f}, {-0.20f, 0, 0.44f, 0.29f, 0.30f},
           {0.30f, 0, 0.40f, 0.30f, 0.27f}, {0.85f, 0, 0.40f, 0.27f, 0.27f}, {1.30f, 0, 0.42f, 0.20f, 0.22f},
           {1.70f, 0, 0.40f, 0.14f, 0.16f}, {2.15f, 0, 0.31f, 0.10f, 0.11f}, {2.55f, 0, 0.22f, 0.075f, 0.08f},
           {2.86f, 0, 0.15f, 0.05f, 0.05f}},
          {team, true, kohle, {}, 2.8f, 20});
    // Seitenkaesten: hoher Einlass vorn (dunkel), fallen nach hinten ab und laufen schmal zu
    for (const float s : {1.f, -1.f}) {
        rumpf(a,
              {{-1.60f, 0.19f * s, 0.21f, 0.04f, 0.11f}, {-1.10f, 0.27f * s, 0.24f, 0.09f, 0.15f},
               {-0.45f, 0.38f * s, 0.31f, 0.15f, 0.18f}, {0.20f, 0.46f * s, 0.39f, 0.20f, 0.18f},
               {0.70f, 0.48f * s, 0.44f, 0.21f, 0.15f}, {0.95f, 0.46f * s, 0.47f, 0.19f, 0.12f}},
              {team, true, kohle, kohle, 3.5f, 20});
    }
    // Airbox ueber dem Fahrer, vorn der Einlass
    rumpf(a,
          {{-1.02f, 0, 0.62f, 0.10f, 0.08f}, {-0.52f, 0, 0.80f, 0.16f, 0.12f}, {-0.17f, 0, 0.86f, 0.15f, 0.13f},
           {0.0f, 0, 0.87f, 0.13f, 0.12f}},
          {team, true, {}, kohle, 2.4f, 16});

    // Boden, Leitbleche vor den Seitenkaesten, Diffusor
    const QList<Schnitt> boden = {{-1.55f, 0, 0.045f, 0.55f, 0.015f}, {-1.30f, 0, 0.045f, 0.60f, 0.015f},
                                  {-0.70f, 0, 0.045f, 0.70f, 0.015f}, {0.80f, 0, 0.045f, 0.70f, 0.015f},
                                  {1.12f, 0, 0.045f, 0.50f, 0.015f}};
    for (int i = 0; i + 1 < boden.size(); ++i)
        keil(a, boden[i], boden[i + 1], kohle, false);
    keil(a, {-2.25f, 0, 0.30f, 0.52f, 0.012f}, {-1.55f, 0, 0.06f, 0.52f, 0.012f}, kohle, false);
    for (const float s : {1.f, -1.f}) {
        platte(a, 0.52f * s, 0.02f, {-1.55f, 0.03f}, {-1.55f, 0.10f}, {-2.25f, 0.34f}, {-2.25f, 0.03f}, kohle, false);
        platte(a, 0.70f * s, 0.02f, {1.12f, 0.03f}, {1.12f, 0.28f}, {0.62f, 0.34f}, {0.62f, 0.03f}, kohle, false);
    }

    // Cockpit: Oeffnung, Helm mit Visier, Lenkrad, Halo, Spiegel
    vcAddBox(a, {0, 0.655f, 0.40f}, {0.42f, 0.04f, 0.86f}, kohle, false);
    QList<Schnitt> helm;
    for (int i = 0; i <= 8; ++i) {
        const float t = -1.f + 2.f * float(i) / 8.f;
        const float r = std::max(0.01f, 0.125f * std::sqrt(std::max(0.f, 1.f - t * t)));
        helm.append({0.15f + 0.125f * t, 0, 0.80f, r, r});
    }
    rumpf(a, helm, {QColor(228, 230, 236), false, {}, {}, 2.f, 14});
    vcAddBox(a, {0, 0.815f, 0.27f}, {0.17f, 0.045f, 0.03f}, kohle, false);
    vcAddBox(a, {0, 0.70f, 0.52f}, {0.26f, 0.11f, 0.03f}, kohle, false);
    for (const float s : {1.f, -1.f}) {
        const QList<QVector3D> bogen = {{0.25f * s, 0.66f, -0.02f}, {0.27f * s, 0.86f, 0.08f}, {0.27f * s, 0.92f, 0.28f},
                                        {0.22f * s, 0.93f, 0.50f},  {0.12f * s, 0.935f, 0.66f}, {0, 0.935f, 0.72f}};
        for (int i = 0; i + 1 < bogen.size(); ++i)
            rohr(a, bogen[i], bogen[i + 1], 0.028f, halo, 8);
        rohr(a, {0.28f * s, 0.62f, 0.74f}, {0.38f * s, 0.69f, 0.74f}, 0.012f, kohle);
        vcAddBox(a, {0.44f * s, 0.70f, 0.74f}, {0.14f, 0.06f, 0.05f}, kohle, false);   // dunkel: hebt sich onboard ab
    }
    rohr(a, {0, 0.935f, 0.72f}, {0, 0.64f, 0.98f}, 0.03f, halo, 8);

    // Frontfluegel: Hauptblatt + zwei bewegliche Klappen, zu den Enden hin steiler
    blatt(a, {{0, 2.87f, 0.075f, 2.57f, 0.09f, 0.025f}, {0.45f, 2.85f, 0.07f, 2.53f, 0.09f, 0.025f},
              {0.87f, 2.78f, 0.09f, 2.46f, 0.13f, 0.025f}}, kohle, false);
    blatt(a, {{0, 2.58f, 0.11f, 2.42f, 0.17f, 0.02f}, {0.45f, 2.55f, 0.11f, 2.38f, 0.19f, 0.02f},
              {0.87f, 2.48f, 0.16f, 2.31f, 0.26f, 0.02f}}, team, true);
    blatt(a, {{0, 2.43f, 0.19f, 2.31f, 0.26f, 0.02f}, {0.45f, 2.40f, 0.21f, 2.27f, 0.29f, 0.02f},
              {0.87f, 2.33f, 0.28f, 2.21f, 0.36f, 0.02f}}, teamDunkel, true);
    for (const float s : {1.f, -1.f})
        platte(a, 0.885f * s, 0.02f, {2.84f, 0.03f}, {2.84f, 0.16f}, {2.18f, 0.40f}, {2.18f, 0.03f}, kohle, false);

    // Heckfluegel: Hauptblatt + bewegliche Klappe, Endplatten mit Licht, Pylon; Ruecklicht
    blatt(a, {{0, -1.97f, 0.80f, -2.24f, 0.84f, 0.035f}, {0.545f, -1.97f, 0.80f, -2.24f, 0.84f, 0.035f}}, kohle, false);
    blatt(a, {{0, -2.20f, 0.88f, -2.43f, 0.95f, 0.03f}, {0.545f, -2.20f, 0.88f, -2.43f, 0.95f, 0.03f}}, team, true);
    for (const float s : {1.f, -1.f}) {
        platte(a, 0.555f * s, 0.02f, {-1.92f, 0.50f}, {-1.92f, 0.96f}, {-2.47f, 0.99f}, {-2.47f, 0.62f}, teamDunkel, true);
        vcAddBox(a, {0.555f * s, 0.80f, -2.475f}, {0.03f, 0.12f, 0.015f}, rot, false);
    }
    platte(a, 0, 0.06f, {-2.00f, 0.36f}, {-2.00f, 0.80f}, {-2.18f, 0.82f}, {-2.18f, 0.34f}, kohle, false);
    vcAddBox(a, {0, 0.32f, -2.37f}, {0.10f, 0.05f, 0.02f}, rot, false);

    // Raeder (vorn schmaler): Reifen mit runder Schulter, Felge, Nabe
    struct Rad {
        float z, x, breite;
    };
    for (const Rad& r : {Rad{vA, 0.785f, 0.30f}, Rad{hA, 0.75f, 0.38f}}) {
        const float w = r.breite / 2.f;
        const QList<Schnitt> schnitte = {{-w, 0, 0, 0.235f, 0.235f},           {-w, 0, 0, 0.325f, 0.325f},
                                         {-w + 0.025f, 0, 0, 0.352f, 0.352f}, {0, 0, 0, 0.355f, 0.355f},
                                         {w - 0.025f, 0, 0, 0.352f, 0.352f},  {w, 0, 0, 0.325f, 0.325f},
                                         {w, 0, 0, 0.235f, 0.235f}};
        for (const float s : {1.f, -1.f}) {
            QMatrix4x4 lage;
            lage.translate(r.x * s, 0.355f, r.z);
            lage.rotate(90.f * s, 0, 1, 0);                    // Ringachse nach aussen
            rumpf(a, schnitte, {reifen, false, {}, felge, 2.f, 24}, lage);
            rumpf(a, {{w, 0, 0, 0.07f, 0.07f}, {w + 0.02f, 0, 0, 0.06f, 0.06f}}, {QColor(150, 152, 160), false, {}, {}, 2.f, 10},
                  lage);
        }
    }

    // Aufhaengung: vorn Doppelquerlenker + Schub- und Spurstange, hinten dasselbe mit Zugstange
    for (const float s : {1.f, -1.f}) {
        auto stab = [&](QVector3D p, QVector3D q) {
            rohr(a, {p.x() * s, p.y(), p.z()}, {q.x() * s, q.y(), q.z()}, 0.016f, kohle);
        };
        stab({0.62f, 0.47f, vA}, {0.17f, 0.55f, vA + 0.28f});
        stab({0.62f, 0.47f, vA}, {0.17f, 0.53f, vA - 0.28f});
        stab({0.64f, 0.20f, vA}, {0.13f, 0.24f, vA + 0.32f});
        stab({0.64f, 0.20f, vA}, {0.13f, 0.22f, vA - 0.32f});
        stab({0.60f, 0.22f, vA - 0.04f}, {0.15f, 0.58f, vA - 0.12f});
        stab({0.62f, 0.33f, vA + 0.12f}, {0.15f, 0.36f, vA + 0.14f});
        stab({0.55f, 0.50f, hA}, {0.12f, 0.48f, hA + 0.30f});
        stab({0.55f, 0.50f, hA}, {0.10f, 0.46f, hA - 0.30f});
        stab({0.57f, 0.19f, hA}, {0.12f, 0.20f, hA + 0.35f});
        stab({0.57f, 0.19f, hA}, {0.10f, 0.20f, hA - 0.32f});
        stab({0.55f, 0.48f, hA + 0.04f}, {0.12f, 0.22f, hA + 0.15f});
        stab({0.57f, 0.32f, hA - 0.18f}, {0.12f, 0.32f, hA - 0.20f});
    }
    return m;
}

namespace {

/// Ein flaches Viereck (zwei Dreiecke), Normale nach oben.
void viereck(VcMesh& m, QVector3D a, QVector3D b, QVector3D c, QVector3D d, QColor farbe)
{
    // Am Stueck statt ecke() je Punkt: die Strecke hat 100.000 davon und wird im Fahren neu gebaut.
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
