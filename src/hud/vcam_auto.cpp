// VirtualCam: das Auto - ein Formel-1-Wagen nach den 2026er Regeln, ganz aus Code (keine
// Modelldatei, keine Lizenz) - und die Lackierungen der Teams.
//
// Masse nach Fotos, Massstab ueber den Radstand: 3,4 m Radstand, 1,9 m breit, ~5,4 m lang,
// Raeder 0,71 m. Ursprung zwischen den Achsen am Boden, Nase nach +z. Die Kameras in vcam.cpp
// haengen daran: Onboard (0 / 1,25 / -0,42) ueber Helm, Halo und Vorderraeder, Heck
// (0 / 1,45 / -0,35) ueber Motorabdeckung und Heckfluegel.
#include "vcam_mesh.h"

#include <QHash>

#include <algorithm>
#include <cmath>

namespace kers::hud {

namespace {

using P = QVector3D;

/// Woraus eine Flaeche ist - steht als Farbe.a in jeder Ecke: ganze Zahl = Art, Rest = halber
/// Glanz (vcam.vert). Bei Lack, Akzent, Fluegel und Reifenring ist `farbe` nur die Helligkeit.
struct Stoff {
    QColor farbe;
    float art;
};
const Stoff LACK{QColor(255, 255, 255), 1.45f}, AKZENT{QColor(255, 255, 255), 2.45f};
const Stoff FLUEGEL{QColor(255, 255, 255), 3.40f}, KLAPPE{QColor(255, 255, 255), 5.40f}, RING{QColor(255, 255, 255), 4.05f};
const Stoff KARBON{QColor(26, 28, 33), 0.25f}, DUNKEL{QColor(9, 10, 12), 0.f}, GUMMI{QColor(24, 24, 26), 0.06f};
const Stoff METALL{QColor(96, 100, 110), 0.35f}, LICHT{QColor(255, 45, 45), 0.f};

void ecke(VcMesh& m, P p, P n, const Stoff& s)
{
    m.vertices << p.x() << p.y() << p.z() << n.x() << n.y() << n.z()
               << float(s.farbe.redF()) << float(s.farbe.greenF()) << float(s.farbe.blueF()) << s.art;
}

/// Haut ueber Ringe mit je u Punkten: weich schattiert, Normalen nach aussen, Enden zu. Stoff
/// je Ring bis zum naechsten (der letzte gilt weiter), beiderseits von Punkt 0 `kante`, wenn
/// angegeben. Zwei gleiche Ringe = harte Kante.
void haut(VcMesh& m, const QVector<P>& p, int u, const QList<Stoff>& stoff, const Stoff& deckel, const Stoff* kante = nullptr)
{
    const int n = int(p.size()) / u;
    auto q = [&](int i, int j) { return p[std::clamp(i, 0, n - 1) * u + (j + u) % u]; };
    QVector<P> nv(p.size()), mitte(n);
    P schwer;
    float aussen = 0;
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < u; ++j)
            mitte[i] += q(i, j) / float(u);
        schwer += mitte[i] / float(n);
        for (int j = 0; j < u; ++j) {
            nv[i * u + j] = P::crossProduct(q(i, j + 1) - q(i, j - 1), q(i + 1, j) - q(i - 1, j)).normalized();
            aussen += P::dotProduct(nv[i * u + j], q(i, j) - mitte[i]);
        }
    }
    for (P& v : nv)
        v *= aussen < 0 ? -1.f : 1.f;
    for (int i = 0; i + 1 < n; ++i) {
        for (int j = 0; j < u && p[i * u] != p[(i + 1) * u]; ++j) {      // zwischen gleichen Ringen ist nichts
            const int a = i * u + j, b = i * u + (j + 1) % u;
            const Stoff& hier = kante && (j == 0 || j == u - 1) ? *kante : stoff[std::min(i, int(stoff.size()) - 1)];
            for (const int k : {a, b, b + u, a, b + u, a + u})
                ecke(m, p[k], nv[k], hier);
        }
    }
    for (const int i : {0, n - 1}) {
        P nn;                                    // ganzer Rand: zwei Punkte liegen bei flachen Profilen auf einer Linie
        for (int j = 0; j < u; ++j)
            nn += P::crossProduct(q(i, j) - mitte[i], q(i, j + 1) - mitte[i]);
        nn = nn.normalized() * (P::dotProduct(nn, mitte[i] - schwer) < 0 ? -1.f : 1.f);
        if (std::abs(mitte[i].x()) < .001f && std::abs(nn.x()) > .9f)
            continue;                            // hier stoesst das Spiegelbild an, ein Deckel gaebe eine Naht
        for (int j = 0; j < u; ++j)
            for (const P& e : {mitte[i], q(i, j), q(i, j + 1)})
                ecke(m, e, nn, deckel);
    }
}

/// Querschnitt bei z: Mitte x, von `unten` bis `oben`, halbe Breite b auf halber Hoehe; an der
/// Ober-/Unterkante o- bzw. u-mal so breit.
struct Schnitt {
    float z, x, unten, oben, b, o = 1, u = 1;
};

/// Koerper durch Querschnitte, dazwischen rund weitergefuehrt (je `teile` Ringe).
/// eck: 2 = Ellipse, 4 = fast eckig.
void rumpf(VcMesh& m, const QList<Schnitt>& s, const Stoff& stoff, const Stoff& deckel, float eck, int um, int teile)
{
    const int n = int(s.size());
    QVector<P> p;
    auto ring = [&](const Schnitt& q) {
        for (int j = 0; j < um; ++j) {
            const float w = 6.2831853f * float(j) / float(um), c = std::cos(w), sn = std::sin(w);
            const float t = std::copysign(std::pow(std::abs(sn), 2.f / eck), sn);
            const float b = q.b * (1.f + std::abs(t) * ((t > 0 ? q.o : q.u) - 1.f));
            p.append({q.x + b * std::copysign(std::pow(std::abs(c), 2.f / eck), c),
                      (q.unten + q.oben + t * (q.oben - q.unten)) / 2.f, q.z});
        }
    };
    auto steigung = [&](int i, float Schnitt::*f) {
        const Schnitt &a = s[std::max(i - 1, 0)], &b = s[std::min(i + 1, n - 1)];
        return (b.*f - a.*f) / (b.z - a.z);
    };
    for (int i = 0; i + 1 < n; ++i) {
        for (int k = 0; k < teile; ++k) {
            const float t = float(k) / float(teile), h = s[i + 1].z - s[i].z;
            Schnitt q = s[i];
            q.z += h * t;
            for (float Schnitt::*f : {&Schnitt::x, &Schnitt::unten, &Schnitt::oben, &Schnitt::b, &Schnitt::o, &Schnitt::u})
                q.*f = (1 + 2 * t) * (1 - t) * (1 - t) * s[i].*f + t * t * (3 - 2 * t) * s[i + 1].*f
                       + h * t * (1 - t) * ((1 - t) * steigung(i, f) - t * steigung(i + 1, f));
            ring(q);
        }
    }
    ring(s.last());
    haut(m, p, um, {stoff}, deckel);
}

/// Weicher Bogen von b nach c, a und d sind die Nachbarn davor und dahinter (Catmull-Rom).
template <typename T>
T bogen(const T& a, const T& b, const T& c, const T& d, float t)
{
    return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}

/// Rohr entlang `weg` (dazwischen rund, je `teile` Ringe), halb a breit und b hoch: Halo,
/// Cockpitrand, Querlenker. Der Weg darf nicht senkrecht laufen.
void rohr(VcMesh& m, const QList<P>& weg, float a, float b, const Stoff& stoff, int um = 6, int teile = 1)
{
    const int n = int(weg.size());
    QVector<P> r;
    for (int i = 0; i + 1 < n; ++i) {
        for (int k = 0; k < teile; ++k)
            r.append(bogen(weg[std::max(i - 1, 0)], weg[i], weg[i + 1], weg[std::min(i + 2, n - 1)], float(k) / float(teile)));
    }
    r.append(weg.last());
    QVector<P> p;
    for (int i = 0; i < r.size(); ++i) {
        const P laengs = (r[std::min(i + 1, int(r.size()) - 1)] - r[std::max(i - 1, 0)]).normalized();
        const P quer = P::crossProduct({0, 1, 0}, laengs).normalized(), hoch = P::crossProduct(laengs, quer);
        for (int j = 0; j < um; ++j) {
            const float w = 6.2831853f * float(j) / float(um);
            p.append(r[i] + quer * (a * std::cos(w)) + hoch * (b * std::sin(w)));
        }
    }
    haut(m, p, um, {stoff}, stoff);
}

/// Fluegelblatt durch Profile (Vorder- und Hinterkante, Dicke), dazwischen rund weitergefuehrt.
/// Laeuft die Spannweite um die Ecke, wird daraus eine Endplatte mit Fussblech. Stoff je
/// Abschnitt (der letzte gilt weiter), Vorderkante in Karbon.
struct Profil {
    P vorn, hinten;
    float d;
};
void blatt(VcMesh& m, const QList<Profil>& s, const QList<Stoff>& stoff, float woelbung = .35f)
{
    // Lage auf der Sehne und halbe Dicke: Vorderkante, oben nach hinten, unten zurueck
    static constexpr float LAGE[9] = {0, .08f, .35f, .7f, 1, 1, .7f, .35f, .08f};
    static constexpr float DICK[9] = {0, .35f, .5f, .35f, .08f, -.08f, -.35f, -.5f, -.35f};
    const int n = int(s.size()), teile = n > 2 ? 4 : 1;
    QList<Profil> r;
    QList<Stoff> je;
    for (int i = 0; i + 1 < n; ++i) {
        const Profil &a = s[std::max(i - 1, 0)], &b = s[i], &c = s[i + 1], &d = s[std::min(i + 2, n - 1)];
        for (int k = 0; k < teile; ++k) {
            const float t = float(k) / float(teile);
            r.append({bogen(a.vorn, b.vorn, c.vorn, d.vorn, t), bogen(a.hinten, b.hinten, c.hinten, d.hinten, t), bogen(a.d, b.d, c.d, d.d, t)});
            je.append(stoff[std::min(i, int(stoff.size()) - 1)]);
        }
    }
    r.append(s.last());
    QVector<P> p;
    for (int i = 0; i < r.size(); ++i) {
        const Profil &a = r[std::max(i - 1, 0)], &b = r[std::min(i + 1, int(r.size()) - 1)];
        const P sehne = r[i].hinten - r[i].vorn;
        const P hoch = P::crossProduct(b.vorn + b.hinten - a.vorn - a.hinten, sehne).normalized();
        for (int k = 0; k < 9; ++k) {
            const float t = LAGE[k];                                                   // hohl nach oben
            p.append(r[i].vorn + sehne * t + hoch * (r[i].d * DICK[k] - woelbung * sehne.length() * t * (1 - t)));
        }
    }
    haut(m, p, 9, je, je.last(), &KARBON);
}

/// Platte mit konvexem Umriss: Endplatten, Leitbleche, Boden, Finne.
void platte(VcMesh& m, const QList<P>& umriss, float dicke, const Stoff& stoff)
{
    const int n = int(umriss.size());
    P mitte, nn;
    for (const P& p : umriss)
        mitte += p / float(n);
    for (int i = 0; i < n; ++i)
        nn += P::crossProduct(umriss[i] - mitte, umriss[(i + 1) % n] - mitte);
    nn.normalize();
    for (int i = 0; i < n; ++i) {
        const P a = umriss[i], b = umriss[(i + 1) % n];
        for (const P& d : {nn * (dicke / 2), nn * (-dicke / 2)})
            for (const P& p : {mitte, a, b})
                ecke(m, p + d, d.normalized(), stoff);
        P k = P::crossProduct(b - a, nn).normalized();
        k *= P::dotProduct(k, a - mitte) < 0 ? -1.f : 1.f;
        const P d = nn * (dicke / 2);
        for (const P& p : {a + d, b + d, b - d, a + d, b - d, a - d})
            ecke(m, p, k, stoff);
    }
}

/// Rad mit der Aussenseite nach +x: Reifen mit farbigem Ring, Felge mit Speichen.
void rad(VcMesh& m, P mitte, float w)
{
    struct Ring {
        float x, r;
        Stoff stoff;
    };
    const Stoff topf{QColor(16, 17, 20), 0.15f}, kante{QColor(70, 73, 82), 0.35f};
    const QList<Ring> ringe = {
        {-w + .05f, .08f, DUNKEL}, {-w + .05f, .225f, DUNKEL}, {-w, .235f, GUMMI}, {-w, .30f, GUMMI},
        {-w + .02f, .336f, GUMMI}, {-w + .055f, .352f, GUMMI}, {0, .355f, GUMMI}, {w - .055f, .352f, GUMMI},
        {w - .02f, .336f, GUMMI}, {w - .001f, .300f, RING}, {w, .275f, GUMMI}, {w - .004f, .240f, kante},
        {w - .004f, .240f, kante}, {w - .008f, .224f, topf}, {w - .008f, .224f, topf}, {w - .07f, .205f, topf},
        {w - .085f, .06f, METALL}, {w - .085f, .06f, METALL}, {w - .03f, .045f, METALL}};
    const int um = 32;
    QVector<P> p;
    QList<Stoff> stoff;
    for (const Ring& r : ringe) {
        stoff.append(r.stoff);
        for (int j = 0; j < um; ++j) {
            const float a = 6.2831853f * float(j) / float(um);
            p.append(mitte + P(r.x, r.r * std::sin(a), r.r * std::cos(a)));
        }
    }
    haut(m, p, um, stoff, METALL);
    for (int k = 0; k < 9; ++k) {
        const float a = 6.2831853f * float(k) / 9.f;
        const P laengs(0, std::sin(a), std::cos(a)), quer(0, std::cos(a), -std::sin(a));
        const P innen = mitte + P(w - .045f, 0, 0) + laengs * .04f, aussen = mitte + P(w - .02f, 0, 0) + laengs * .226f;
        platte(m, {innen - quer * .016f, innen + quer * .016f, aussen + quer * .010f, aussen - quer * .010f}, .012f, METALL);
    }
}

}  // namespace

std::shared_ptr<const VcMesh> vcCarMesh()
{
    auto netz = std::make_shared<VcMesh>();
    VcMesh& m = *netz;
    const float vA = 1.70f, hA = -1.70f;                         // Achsen

    // Monocoque und Nase, hinten bis zur Crashstruktur
    rumpf(m,
          {{-2.38f, 0, .30f, .40f, .045f}, {-2.10f, 0, .26f, .44f, .07f}, {-1.70f, 0, .16f, .48f, .12f},
           {-1.10f, 0, .10f, .56f, .22f}, {-.45f, 0, .09f, .66f, .31f}, {.10f, 0, .09f, .70f, .335f, .85f},
           {.55f, 0, .10f, .705f, .310f, .82f}, {.95f, 0, .13f, .70f, .250f, .78f}, {1.35f, 0, .20f, .67f, .195f, .75f},
           {1.70f, 0, .25f, .61f, .160f, .74f}, {2.05f, 0, .240f, .51f, .135f, .76f}, {2.40f, 0, .198f, .395f, .118f, .8f},
           {2.62f, 0, .172f, .320f, .108f, .85f}, {2.77f, 0, .158f, .268f, .100f, .88f}, {2.845f, 0, .158f, .240f, .088f, .9f},
           {2.88f, 0, .168f, .226f, .068f, .9f}, {2.895f, 0, .186f, .208f, .030f, .9f}},
          LACK, DUNKEL, 3.f, 24, 3);
    // Motorabdeckung mit Lufteinlass ueber dem Fahrer; die Finne laeuft bis vor den Heckfluegel
    rumpf(m,
          {{-1.62f, 0, .30f, .62f, .07f, .3f, 1.6f}, {-1.20f, 0, .30f, .78f, .105f, .3f, 1.9f},
           {-.80f, 0, .34f, .91f, .135f, .4f, 2.0f}, {-.45f, 0, .45f, .985f, .150f, .6f, 1.8f},
           {-.24f, 0, .60f, 1.005f, .140f, .8f, 1.4f}},
          LACK, DUNKEL, 2.6f, 20, 3);
    rumpf(m, {{-.27f, 0, .80f, 1.015f, .145f, .85f, .8f}, {-.19f, 0, .81f, 1.005f, .130f, .85f, .8f}}, AKZENT, DUNKEL, 2.6f, 20, 1);
    platte(m, {{0, .97f, -.60f}, {0, .895f, -1.72f}, {0, .60f, -1.66f}, {0, .60f, -1.0f}}, .016f, LACK);
    // Kameratraeger auf dem Einlass
    rumpf(m, {{-.36f, 0, 1.0f, 1.10f, .025f}, {-.24f, 0, 1.0f, 1.10f, .025f}}, KARBON, KARBON, 3.f, 8, 1);
    rumpf(m, {{-.37f, 0, 1.085f, 1.115f, .115f}, {-.23f, 0, 1.09f, 1.115f, .115f}}, KARBON, KARBON, 3.f, 12, 1);

    // Cockpit: Oeffnung, Rand mit Kopfpolster, Helm mit Visier, Lenkrad
    platte(m, {{0, .712f, .80f}, {.13f, .712f, .73f}, {.215f, .712f, .48f}, {.235f, .712f, .15f}, {.2f, .712f, -.12f},
               {-.2f, .712f, -.12f}, {-.235f, .712f, .15f}, {-.215f, .712f, .48f}, {-.13f, .712f, .73f}}, .01f, DUNKEL);
    rohr(m, {{.20f, .76f, -.20f}, {.262f, .735f, .0f}, {.268f, .705f, .28f}, {.235f, .695f, .55f}, {.135f, .70f, .78f},
             {0, .705f, .86f}, {-.135f, .70f, .78f}, {-.235f, .695f, .55f}, {-.268f, .705f, .28f}, {-.262f, .735f, .0f},
             {-.20f, .76f, -.20f}}, .045f, .045f, LACK, 10, 2);
    rohr(m, {{.17f, .765f, .22f}, {.175f, .80f, .05f}, {.12f, .83f, -.10f}, {0, .84f, -.15f}, {-.12f, .83f, -.10f},
             {-.175f, .80f, .05f}, {-.17f, .765f, .22f}}, .04f, .055f, KARBON, 8, 2);
    {
        const Stoff weiss{QColor(196, 199, 207), 0.35f}, visier{QColor(14, 15, 20), 0.5f};
        QVector<P> p;
        QList<Stoff> stoff;
        for (int i = 0; i <= 16; ++i) {
            const float a = 3.1415927f * (0.02f + 0.96f * float(i) / 16.f);
            stoff.append(i < 3 ? AKZENT : i < 6 ? weiss : i < 8 ? AKZENT : i < 11 ? weiss : visier);
            for (int j = 0; j < 24; ++j) {
                const float w = 6.2831853f * float(j) / 24.f;
                p.append({.122f * std::sin(a) * std::cos(w), .815f + .125f * std::sin(a) * std::sin(w), .15f - .138f * std::cos(a)});
            }
        }
        haut(m, p, 24, stoff, visier);
    }
    rumpf(m, {{.50f, 0, .66f, .775f, .13f, .7f}, {.53f, 0, .66f, .775f, .13f, .7f}}, KARBON, METALL, 4.f, 12, 1);

    // Halo: Buegel ueber dem Fahrer, Strebe vorn in der Mitte
    rohr(m, {{.262f, .72f, -.20f}, {.285f, .85f, -.05f}, {.275f, .91f, .16f}, {.225f, .925f, .42f}, {.12f, .925f, .63f},
             {0, .925f, .70f}, {-.12f, .925f, .63f}, {-.225f, .925f, .42f}, {-.275f, .91f, .16f}, {-.285f, .85f, -.05f},
             {-.262f, .72f, -.20f}}, .030f, .026f, KARBON, 10, 3);
    rohr(m, {{0, .92f, .69f}, {0, .84f, .82f}, {0, .68f, .97f}}, .022f, .035f, KARBON, 8, 3);
    platte(m, {{0, .62f, 1.56f}, {0, .70f, 1.55f}, {0, .70f, 1.51f}, {0, .62f, 1.49f}}, .010f, KARBON);   // Staurohr

    // Boden und Diffusor
    platte(m, {{.30f, .045f, 1.10f}, {.52f, .045f, .86f}, {.74f, .045f, .52f}, {.75f, .045f, -.75f}, {.60f, .045f, -1.22f},
               {.50f, .045f, -1.55f}, {-.50f, .045f, -1.55f}, {-.60f, .045f, -1.22f}, {-.75f, .045f, -.75f},
               {-.74f, .045f, .52f}, {-.52f, .045f, .86f}, {-.30f, .045f, 1.10f}}, .03f, KARBON);
    platte(m, {{.50f, .06f, -1.55f}, {.50f, .30f, -2.22f}, {-.50f, .30f, -2.22f}, {-.50f, .06f, -1.55f}}, .02f, KARBON);
    rumpf(m, {{-2.395f, 0, .315f, .385f, .035f}, {-2.37f, 0, .315f, .385f, .035f}}, LICHT, LICHT, 4.f, 8, 1);

    // Ab hier die linke Haelfte (+x); die rechte ist ihr Spiegelbild.
    VcMesh h;
    // Seitenkasten: breiter Einlass, darunter stark eingezogen, faellt nach hinten ab
    rumpf(h,
          {{-1.80f, .15f, .13f, .27f, .05f}, {-1.45f, .22f, .10f, .345f, .11f, .8f, .9f}, {-1.05f, .31f, .09f, .435f, .17f, .8f, .8f},
           {-.60f, .40f, .09f, .53f, .215f, .85f, .66f}, {-.15f, .465f, .12f, .60f, .245f, .88f, .55f},
           {.22f, .49f, .20f, .635f, .240f, .9f, .60f}, {.48f, .495f, .36f, .65f, .222f, .92f, .8f},
           {.60f, .49f, .455f, .645f, .205f, .94f, .9f}},
          LACK, DUNKEL, 3.4f, 22, 3);
    // Leitbleche vor dem Seitenkasten, Kante des Bodens
    platte(h, {{.60f, .05f, 1.02f}, {.61f, .30f, 1.00f}, {.67f, .37f, .74f}, {.70f, .34f, .56f}, {.70f, .05f, .52f}}, .014f, KARBON);
    platte(h, {{.45f, .05f, 1.06f}, {.46f, .24f, 1.04f}, {.52f, .30f, .78f}, {.52f, .05f, .74f}}, .012f, KARBON);
    platte(h, {{.61f, .20f, 1.0f}, {.70f, .20f, .92f}, {.76f, .20f, .58f}, {.69f, .20f, .56f}}, .010f, KARBON);
    platte(h, {{.745f, .05f, .30f}, {.745f, .10f, .20f}, {.745f, .10f, -.65f}, {.745f, .05f, -.75f}}, .010f, KARBON);
    platte(h, {{.50f, .03f, -1.50f}, {.50f, .16f, -1.55f}, {.50f, .36f, -2.22f}, {.50f, .10f, -2.26f}}, .014f, KARBON);
    // Spiegel: Traeger, Gehaeuse, Glas nach hinten
    rohr(h, {{.26f, .69f, .62f}, {.50f, .735f, .66f}}, .018f, .008f, KARBON);
    rumpf(h, {{.61f, .57f, .70f, .775f, .095f}, {.645f, .57f, .695f, .78f, .10f}, {.70f, .57f, .71f, .765f, .075f}}, LACK,
          {QColor(150, 165, 185), 0.5f}, 3.5f, 12, 1);

    // Frontfluegel: Hauptblatt, zwei Klappen mit Buckel, die zur Nase hin spitz auslaufen
    blatt(h, {{{0, .090f, 2.86f}, {0, .105f, 2.595f}, .026f}, {{.12f, .090f, 2.86f}, {.12f, .105f, 2.595f}, .026f},
              {{.30f, .078f, 2.815f}, {.30f, .105f, 2.56f}, .026f}, {{.46f, .070f, 2.755f}, {.46f, .108f, 2.515f}, .025f},
              {{.60f, .078f, 2.695f}, {.60f, .122f, 2.48f}, .022f}, {{.704f, .095f, 2.655f}, {.704f, .140f, 2.465f}, .018f}},
          {KARBON, FLUEGEL});
    blatt(h, {{{.115f, .128f, 2.61f}, {.115f, .145f, 2.54f}, .012f}, {{.28f, .130f, 2.575f}, {.28f, .175f, 2.43f}, .016f},
              {{.45f, .135f, 2.53f}, {.45f, .205f, 2.34f}, .018f}, {{.60f, .150f, 2.495f}, {.60f, .225f, 2.315f}, .016f},
              {{.704f, .165f, 2.48f}, {.704f, .225f, 2.32f}, .014f}}, {KARBON});
    blatt(h, {{{.125f, .165f, 2.545f}, {.125f, .182f, 2.49f}, .010f}, {{.27f, .195f, 2.445f}, {.27f, .255f, 2.30f}, .014f},
              {{.41f, .225f, 2.365f}, {.41f, .325f, 2.17f}, .016f}, {{.54f, .240f, 2.335f}, {.54f, .345f, 2.14f}, .016f},
              {{.62f, .241f, 2.33f}, {.62f, .327f, 2.158f}, .014f}, {{.704f, .235f, 2.335f}, {.704f, .285f, 2.195f}, .012f}},
          {FLUEGEL, FLUEGEL, FLUEGEL, FLUEGEL, KLAPPE});
    // Endplatte von oben nach unten, geht rund in das gewellte Fussblech ueber; aussen ein Leitblech.
    // Sie endet bei z = 2,10: ab 2,06 wuerde der Shader sie mit den Raedern einschlagen.
    blatt(h, {{{.724f, .405f, 2.24f}, {.735f, .405f, 2.13f}, .014f}, {{.718f, .378f, 2.42f}, {.732f, .360f, 2.12f}, .014f},
              {{.713f, .310f, 2.56f}, {.728f, .280f, 2.11f}, .014f}, {{.710f, .225f, 2.645f}, {.724f, .195f, 2.10f}, .014f},
              {{.709f, .105f, 2.692f}, {.722f, .100f, 2.10f}, .014f}, {{.730f, .048f, 2.70f}, {.748f, .070f, 2.10f}, .014f},
              {{.788f, .045f, 2.68f}, {.810f, .080f, 2.10f}, .014f}, {{.845f, .098f, 2.64f}, {.865f, .125f, 2.10f}, .014f},
              {{.897f, .096f, 2.59f}, {.910f, .138f, 2.11f}, .014f}, {{.930f, .045f, 2.53f}, {.935f, .105f, 2.12f}, .012f}},
          {FLUEGEL, FLUEGEL, FLUEGEL, FLUEGEL, KARBON}, .04f);
    blatt(h, {{{.715f, .300f, 2.42f}, {.715f, .305f, 2.32f}, .014f}, {{.925f, .312f, 2.31f}, {.925f, .320f, 2.24f}, .010f}}, {KARBON}, 0);
    // Stege von der Nase zum Hauptblatt
    blatt(h, {{{.084f, .215f, 2.78f}, {.084f, .215f, 2.62f}, .024f}, {{.092f, .090f, 2.74f}, {.092f, .095f, 2.59f}, .020f}}, {KARBON}, 0);

    // Heckfluegel: drei Blaetter, geschwungene Endplatte mit Licht, zwei Schwanenhaelse
    blatt(h, {{{0, .80f, -1.90f}, {0, .835f, -2.20f}, .035f}, {{.54f, .81f, -1.90f}, {.54f, .845f, -2.20f}, .035f}}, {KARBON});
    blatt(h, {{{0, .855f, -2.16f}, {0, .905f, -2.35f}, .025f}, {{.54f, .865f, -2.16f}, {.54f, .915f, -2.35f}, .025f}}, {FLUEGEL});
    blatt(h, {{{0, .915f, -2.32f}, {0, .975f, -2.47f}, .022f}, {{.54f, .925f, -2.32f}, {.54f, .985f, -2.47f}, .022f}}, {KLAPPE});
    platte(h, {{.55f, .93f, -1.84f}, {.55f, 1.0f, -2.51f}, {.545f, .74f, -2.52f}, {.52f, .56f, -2.38f}, {.50f, .50f, -2.18f},
               {.52f, .60f, -1.96f}, {.545f, .76f, -1.84f}}, .014f, FLUEGEL);
    platte(h, {{.552f, .95f, -2.52f}, {.552f, .76f, -2.525f}, {.552f, .76f, -2.505f}, {.552f, .95f, -2.50f}}, .022f, LICHT);
    platte(h, {{.09f, .40f, -1.78f}, {.09f, .86f, -1.86f}, {.09f, .91f, -1.96f}, {.09f, .86f, -2.04f}, {.09f, .42f, -1.96f}}, .014f, KARBON);

    // Raeder (vorn schmaler) und Aufhaengung: je zwei Dreieckslenker, Schub- und Spurstange
    rad(h, {.81f, .355f, vA}, .140f);
    rad(h, {.7625f, .355f, hA}, .1875f);
    for (const QList<P>& stab : QList<QList<P>>{
             {{.68f, .49f, vA}, {.12f, .46f, vA + .26f}}, {{.68f, .49f, vA}, {.17f, .54f, vA - .30f}},
             {{.68f, .20f, vA}, {.10f, .27f, vA + .30f}}, {{.68f, .20f, vA}, {.15f, .25f, vA - .34f}},
             {{.67f, .23f, vA - .03f}, {.14f, .53f, vA - .10f}}, {{.68f, .33f, vA + .13f}, {.12f, .36f, vA + .16f}},
             {{.60f, .51f, hA}, {.12f, .47f, hA + .34f}}, {{.60f, .51f, hA}, {.08f, .45f, hA - .30f}},
             {{.60f, .20f, hA}, {.14f, .20f, hA + .38f}}, {{.60f, .20f, hA}, {.08f, .27f, hA - .32f}},
             {{.60f, .49f, hA + .05f}, {.12f, .24f, hA + .18f}}, {{.60f, .33f, hA - .16f}, {.08f, .34f, hA - .20f}}})
        rohr(h, stab, .026f, .010f, KARBON);
    // Bremstrommeln fuellen die Raeder innen
    rohr(h, {{.60f, .355f, vA}, {.74f, .355f, vA}}, .19f, .19f, KARBON, 16);
    rohr(h, {{.50f, .355f, hA}, {.65f, .355f, hA}}, .20f, .20f, KARBON, 16);

    m.vertices.reserve(m.vertices.size() + 2 * h.vertices.size());
    for (const float s : {1.f, -1.f}) {
        for (qsizetype i = 0; i < h.vertices.size(); ++i)
            m.vertices.append(h.vertices[i] * (i % VcMesh::FLOATS == 0 || i % VcMesh::FLOATS == 3 ? s : 1.f));
    }

    // Gleiche Ecken nur einmal: sonst rechnet die Karte im Schnitt jede viermal.
    auto fertig = std::make_shared<VcMesh>();
    QHash<QByteArrayView, int> nummer;
    for (qsizetype i = 0; i < m.vertices.size(); i += VcMesh::FLOATS) {
        const float* v = m.vertices.constData() + i;
        const QByteArrayView bytes(reinterpret_cast<const char*>(v), VcMesh::FLOATS * sizeof(float));
        const int nr = nummer.value(bytes, fertig->count());
        if (nr == fertig->count()) {
            nummer.insert(bytes, nr);
            for (int k = 0; k < VcMesh::FLOATS; ++k)
                fertig->vertices << v[k];
        }
        fertig->index << quint16(nr);
    }
    return fertig;
}

VcLack vcLack(const QString& team, QColor farbe)
{
    // Nach den echten 2026ern (Sauber: 2025). In der Seitenansicht trennt eine Linie von vorn
    // (z1, y1) nach hinten (z2, y2) zwei Farben: `vorn` liegt darueber, `hinten` darunter.
    struct Muster {
        QRgb vorn, hinten, akzent, fluegel;
        float z1, y1, z2, y2;
        float streifen;            // halbe Breite des Zierstreifens in Akzentfarbe, -1 = keiner
        float nase;                // ab diesem z ist die Nase in Akzentfarbe, 9 = nie
        float klappe = 0;          // 1 = oberste Heckklappe und Ende der Frontklappe in Akzentfarbe (dunkle Autos erkennen)
    };
    static const QHash<QString, Muster> muster = {
        {"Mercedes", {0xaab3bb, 0x262b34, 0x27f4d2, 0x242932, 2.75f, .12f, -.6f, .80f, .026f, 9, 1}},
        {"McLaren", {0xff8000, 0x1d1f24, 0x1d1f24, 0xff8000, 2.6f, .0f, -.6f, .62f, -1, 9}},
        {"Red Bull", {0xe1062c, 0x22398a, 0xffc906, 0x222c55, 2.05f, 0, 1.95f, 1, -1, 2.32f}},
        {"Ferrari", {0xdad8d4, 0xdc0814, 0x1c1d22, 0x24262c, 1.1f, .66f, -1.5f, .62f, -1, 9}},
        {"Williams", {0x1e3de6, 0x6cc6ff, 0xf2f6ff, 0x1d2440, .9f, .30f, -1.7f, .52f, .012f, 9, 1}},
        {"Aston Martin", {0x12866a, 0x14191a, 0xd7ff3c, 0x0f6b55, 2.75f, .18f, -1.7f, .36f, .014f, 9, 1}},
        {"Alpine", {0xff7ab8, 0x1c2fb0, 0xf4f6ff, 0x2036c8, 1.6f, .30f, 0, .95f, -1, 9}},
        {"Haas", {0xd6d8dc, 0x202329, 0xe6002b, 0xd6d8dc, 2.6f, .05f, -1.2f, .52f, .02f, 2.45f, 1}},
        {"RB", {0xdadde6, 0x2a4fe0, 0xffc400, 0x232731, 2.6f, 0, -1.4f, .55f, -1, 2.4f}},
        {"Audi", {0x8b9098, 0x26282e, 0xff2d00, 0x26282e, 2.4f, 0, .2f, .9f, .02f, 9, 1}},
        {"Cadillac", {0xc2c6ce, 0x20232a, 0xdcdee2, 0xc2c6ce, 1.6f, .2f, 1.2f, .7f, -1, 9}},
        {"Sauber", {0x2de04b, 0x20242a, 0x2de04b, 0x20242a, 2.6f, 0, -.8f, .75f, -1, 9, 1}},
    };
    const Muster t = muster.value(team, {farbe.rgb(), 0x23262e, 0xf0f2f6, farbe.rgb(), 2.6f, .05f, -1.2f, .52f, -1, 9});
    auto rgba = [](QRgb c, float a) { return QVector4D(float(qRed(c)) / 255.f, float(qGreen(c)) / 255.f, float(qBlue(c)) / 255.f, a); };
    const QVector2D quer = QVector2D(t.z1 - t.z2, t.y2 - t.y1).normalized();     // senkrecht zur Linie, nach oben/vorn
    return {rgba(t.vorn, t.streifen), rgba(t.hinten, t.nase), rgba(t.akzent, 0), rgba(t.fluegel, t.klappe),
            {0, quer.x(), quer.y(), -(quer.x() * t.y1 + quer.y() * t.z1)}};
}

}  // namespace kers::hud
