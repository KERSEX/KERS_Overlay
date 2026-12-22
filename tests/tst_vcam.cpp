// VirtualCam (ab 0.3.3): Auto-Regie und TV-Kameras.
//
// Fabians harte Regel: die Auto-Regie zeigt nie ein Auto, das man im Spielbild
// sehen kann - Fokus-Auto, seine Kampfgruppe und alles im Umkreis. Die Autos
// stehen hier auf einer Geraden (x = Rundenmeter), damit Luftlinie und
// Streckenabstand dasselbe sind.
#include "vcam.h"

#include "data_source.h"
#include "extras.h"
#include "theme.h"

#include <QtTest>

#include <cmath>

using namespace kers::hud;

namespace {

constexpr double L = 5000;

VcCar wagen(int idx, int pos, double lapDist, double gap, bool hotlap = false)
{
    VcCar c;
    c.idx = idx;
    c.pos = pos;
    c.name = QStringLiteral("F%1").arg(idx);
    c.p = QVector3D(float(lapDist), 0, 0);
    c.lapDist = lapDist;
    c.gapAhead = gap;
    c.hotlap = hotlap;
    return c;
}

struct TestQuelle : DataSource {
    QJsonObject antwort;
    void get(const QString&, JsonCb cb) override { cb(antwort); }
    void post(const QString&, const QJsonObject&, PostCb) override {}
};

/// Stadion: zwei 1000-m-Geraden (z = -+60), dazwischen Halbkreise mit 60 m Radius um
/// (+-500, 0), 7 m hoch, alle 5 m ein Punkt.
QList<QVector3D> stadion(bool linksherum)
{
    QList<QVector3D> p;
    for (double x = -500; x < 500; x += 5)
        p.append(QVector3D(float(x), 7, -60));
    for (int i = 0; i < 38; ++i) {
        const double a = -M_PI / 2 + M_PI * i / 38;
        p.append(QVector3D(float(500 + 60 * std::cos(a)), 7, float(60 * std::sin(a))));
    }
    for (double x = 500; x > -500; x -= 5)
        p.append(QVector3D(float(x), 7, 60));
    for (int i = 0; i < 38; ++i) {
        const double a = M_PI / 2 + M_PI * i / 38;
        p.append(QVector3D(float(-500 + 60 * std::cos(a)), 7, float(60 * std::sin(a))));
    }
    if (!linksherum)
        std::reverse(p.begin(), p.end());
    return p;
}

QList<double> gleichmaessig(qsizetype n)
{
    QList<double> f;
    for (qsizetype i = 0; i < n; ++i)
        f.append(double(i) / double(n));
    return f;
}

}  // namespace

class TestVcam : public QObject {
    Q_OBJECT
private slots:
    // Das Auto ist aus Code: ein Zahlendreher macht Loecher, Riesen oder schwarze Flaechen.
    void autoIstHeil()
    {
        const auto m = vcCarMesh();
        QVERIFY(!m->index.isEmpty() && m->index.size() % 3 == 0 && m->count() < 20000);
        QCOMPARE(int(*std::max_element(m->index.cbegin(), m->index.cend())), m->count() - 1);
        QVector3D klein(9, 9, 9), gross(-9, -9, -9);
        double schief = 0;
        for (int i = 0; i < m->count(); ++i) {
            const float* v = m->vertices.constData() + i * VcMesh::FLOATS;
            for (int k = 0; k < 3; ++k) {
                klein[k] = std::min(klein[k], v[k]);
                gross[k] = std::max(gross[k], v[k]);
            }
            schief += double(v[0]);
            QVERIFY2(std::abs(QVector3D(v[3], v[4], v[5]).length() - 1.f) < 0.01f, qPrintable(QStringLiteral("Ecke %1").arg(i)));
            QVERIFY(v[9] >= 0 && v[9] < 5.5f);
        }
        QVERIFY(std::abs(klein.y()) < 0.01f);                            // steht auf dem Boden
        QVERIFY(gross.x() < 0.96f && gross.x() > 0.93f && std::abs(klein.x() + gross.x()) < 0.001f);
        QVERIFY(gross.z() - klein.z() > 5.3f && gross.z() - klein.z() < 5.5f);
        QVERIFY(gross.y() < 1.2f);                                       // Onboard-Kamera (1,25) haengt darueber
        QVERIFY(std::abs(schief / m->count()) < 0.001);
    }

    void jedesTeamHatSeineLackierung()
    {
        const VcLack fremd = vcLack(QStringLiteral("Mein Team"), QColor(255, 0, 255));
        QCOMPARE(fremd.vorn.toVector3D(), QVector3D(1, 0, 1));
        const auto& farben = Theme::teamColors();
        for (auto it = farben.cbegin(); it != farben.cend(); ++it)       // Name vertippt = Farbe von KERS
            QVERIFY2(vcLack(it.key(), QColor(255, 0, 255)).vorn.toVector3D() != QVector3D(1, 0, 1), qPrintable(it.key()));
        // Mercedes: Nase oben silber, Seitenkasten dunkel
        const VcLack l = vcLack(QStringLiteral("Mercedes"), Qt::white);
        QVERIFY(QVector4D::dotProduct(l.ebene, {0, .5f, 2.f, 1}) > 0 && QVector4D::dotProduct(l.ebene, {0, .3f, -1.f, 1}) < 0);
    }

    // Spa -> Hungaroring (18.12.): die neue Strecke ist noch nicht gelernt. Vorher blieb Spa
    // stehen und die Autos fuhren in der VirtualCam querfeldein.
    void unbekannteStreckeZeigtNichtDieAlte()
    {
        Config cfg;
        SharedState shared(cfg);
        TestQuelle q;
        QJsonArray pts;
        for (int i = 0; i < 100; ++i)
            pts.append(QJsonArray{500 * std::cos(i * M_PI / 50), 500 * std::sin(i * M_PI / 50), i / 100.0, 0});
        q.antwort = {{"done", true}, {"pts", pts}, {"ver", 7}, {"pit", QJsonArray{QJsonArray{0, 0}, QJsonArray{9, 9}}}, {"pit_ver", 3}};
        Trackmap karte(cfg, &q);
        karte.start();
        QCOMPARE(karte.points().size(), 100);
        VirtualCam cam(shared, cfg, &karte);
        const QList<QJsonObject> autos = {
            {{"index", 0}, {"position", 1}, {"name", "A"}, {"pos_xz", QJsonArray{500, 0}}, {"lap_distance", 5}, {"speed", 200}},
            {{"index", 1}, {"position", 2}, {"name", "B"}, {"pos_xz", QJsonArray{-500, 0}}, {"lap_distance", 1570}, {"speed", 200}}};
        const QJsonObject session{{"track_length", 3142}, {"current_lap", 3}};
        cam.update(autos, session, 0, true, true, QStringLiteral("auto"), 1);
        QVERIFY(cam.isVisible());

        const int ver = karte.version();
        q.antwort = {{"done", false}, {"pts", QJsonArray{}}, {"ver", 8}, {"pit", QJsonArray{}}, {"pit_ver", 4}};
        karte.start();
        QVERIFY(karte.points().isEmpty() && karte.pitPoints().isEmpty());
        QVERIFY(karte.version() != ver);                     // VirtualCam baut neu
        cam.update(autos, session, 0, true, true, QStringLiteral("auto"), 1);
        QVERIFY(!cam.isVisible());                           // wie die Trackmap: erst wenn gelernt

        q.antwort = {{"done", true}, {"pts", pts}, {"ver", 9}, {"pit", QJsonArray{}}, {"pit_ver", 4}};
        karte.start();
        cam.update(autos, session, 0, true, true, QStringLiteral("auto"), 1);
        QVERIFY(cam.isVisible());
    }

    // Ein Auto taucht auf, waehrend keine neuere Position da ist (Fahrerliste kommt zwischen
    // zwei Motion-Paketen): griff auf eine leere Liste zu, KERS stuerzte ab.
    void neuesAutoOhneNeuePosition()
    {
        Config cfg;
        SharedState shared(cfg);
        VirtualCam cam(shared, cfg, nullptr);
        const QJsonObject session{{"track_length", 3142}, {"current_lap", 3}, {"motion_t", 1000.0}};
        const QJsonObject a{{"index", 0}, {"position", 1}, {"name", "A"}, {"pos_xz", QJsonArray{500, 0}}, {"lap_distance", 5}, {"speed", 200}};
        cam.update({}, session, 5, true, true, QStringLiteral("verfolger"), 0);
        cam.update({a}, session, 5, true, true, QStringLiteral("verfolger"), 0);
        cam.tick();
        QCOMPARE(cam.frame().cars.size(), 1);
    }

    // Ab Werk vermessen: Ring mit 15 m Kies aussen von Punkt 10 bis 19.
    void vermesseneStrecke()
    {
        auto ring = [](int n, double r, double e) {
            QJsonArray a;                                     // andersherum: aussen ist links
            for (int i = 0; i < n; ++i)
                a << std::round(10 * (r + e) * std::cos(-2 * M_PI * i / n)) << std::round(10 * (r + e) * std::sin(-2 * M_PI * i / n));
            return a;
        };
        QJsonArray kies{2, 0, 10};
        for (int i = 0; i < 10; ++i)
            kies << 150;
        const VcBau bau = vcBauAus({{"l", ring(200, 400, 7)}, {"r", ring(200, 400, -6)},
                                    {"f", QJsonArray{kies, QJsonArray{9, 9, 9, 9}, QJsonArray{0, 1, 198, 10, 10, 10, 10}}}});
        QCOMPARE(bau.rand[0].size(), 200);
        QCOMPARE(bau.streifen[0][10][2], 15.f);
        QCOMPARE(bau.streifen[0][20][2], 0.f);
        QCOMPARE(bau.streifen[1][199][0], 1.f);               // laeuft nicht ueber das Ende hinaus
        QCOMPARE(bau.streifen[1][0][0], 0.f);
        QList<QVector3D> mitte;
        for (int i = 0; i < 200; ++i)
            mitte.append(QVector3D((bau.rand[0][i].x() + bau.rand[1][i].x()) / 2, 0, (bau.rand[0][i].y() + bau.rand[1][i].y()) / 2));
        const auto netz = vcStreckenNetz(mitte, 0, {}, {}, 12.f, {}, &bau);
        float weit = 0;                                       // ohne die Bodenflaeche (6 km)
        for (int i = 0; i < netz->count(); ++i) {
            const float d = std::hypot(netz->vertices[i * VcMesh::FLOATS], netz->vertices[i * VcMesh::FLOATS + 2]);
            if (d < 2000)
                weit = std::max(weit, d);
        }
        QVERIFY2(std::abs(weit - 422) < 0.3f, qPrintable(QString::number(weit)));

        // Enge Kehre: Zwischenpunkte, und die liegen auf dem Bogen.
        const VcBau eng = vcBauAus({{"l", ring(60, 40, 7)}, {"r", ring(60, 40, -6)}});
        QVERIFY(eng.rand[0].size() >= 120 && eng.rand[0].size() == eng.anteil.size());
        for (const QVector2D& p : eng.rand[0])
            QVERIFY2(std::abs(p.length() - 47) < 0.15f, qPrintable(QString::number(p.length())));

        QVERIFY(vcBauAus({}).rand[0].isEmpty());
        QVERIFY(vcBauAus({{"l", ring(60, 40, 7)}, {"r", QJsonArray{1, 2}}}).rand[0].isEmpty());
    }

    // Die mitgelieferten: alle brauchbar, 7 bis 40 m breit.
    void mitgelieferteVermessung()
    {
        QFile f(QFileInfo(QFINDTESTDATA("../static/tracks.json")).dir().filePath("tracks_bau.json"));
        if (!f.open(QIODevice::ReadOnly))
            QSKIP("tracks_bau.json liegt nicht im Repo");
        const QJsonObject strecken = QJsonDocument::fromJson(f.readAll()).object();
        QCOMPARE(strecken.size(), 21);
        for (auto it = strecken.begin(); it != strecken.end(); ++it) {
            const VcBau b = vcBauAus(it.value().toObject());
            QVERIFY2(b.rand[0].size() > 700, qPrintable(it.key()));
            for (int i = 0; i < b.rand[0].size(); ++i) {
                const float w = (b.rand[0][i] - b.rand[1][i]).length();
                QVERIFY2(w > 6.5f && w < 40, qPrintable(QStringLiteral("%1 Punkt %2: %3 m").arg(it.key()).arg(i).arg(w)));
            }
        }
    }

    void zeigtNieDenFokusOderSeinenKampf()
    {
        VcDirector d;
        const QList<VcCar> autos = {
            wagen(1, 1, 4000, 0),     // Fuehrender, weit weg
            wagen(2, 2, 150, 3.0),    // 50 m vor dem Fokus - im Spielbild
            wagen(0, 3, 100, 0.4),    // Fokus, im Kampf mit 2
            wagen(5, 4, 2000, 4.0),
            wagen(6, 5, 1990, 0.8),   // Kampf 5/6 weit weg
        };
        const VcMotiv m = d.waehle(autos, 0, false, L, 1000);
        QCOMPARE(m.art, VcMotiv::Kampf);
        QCOMPARE(m.autos, (QList<int>{5, 6}));
        QCOMPARE(m.fuerPlatz, 4);
    }

    void fokusUnbekanntHeisstBildAus()
    {
        VcDirector d;
        const QList<VcCar> autos = {wagen(1, 1, 4000, 0), wagen(5, 2, 2000, 0.3)};
        QCOMPARE(d.waehle(autos, 255, false, L, 1000).art, VcMotiv::Keins);
    }

    void autoKameraNachLage()
    {
        // Vor/in der Kurve mit Kamera in Reichweite: TV - egal welche Einstellung dran ist.
        QCOMPARE(vcAutoKamera(VcMotiv::Kampf, 1, true, true, false), QStringLiteral("tv"));
        QCOMPARE(vcAutoKamera(VcMotiv::Fahrer, 3, true, true, false), QStringLiteral("tv"));
        // Gerade: Heli, Verfolger, TV ...
        QCOMPARE(vcAutoKamera(VcMotiv::Kampf, 0, false, true, false), QStringLiteral("heli"));
        QCOMPARE(vcAutoKamera(VcMotiv::Kampf, 1, false, true, false), QStringLiteral("verfolger"));
        QCOMPARE(vcAutoKamera(VcMotiv::Kampf, 2, false, true, false), QStringLiteral("tv"));
        QCOMPARE(vcAutoKamera(VcMotiv::Kampf, 2, false, false, false), QStringLiteral("heli"));   // keine TV in Reichweite
        // ... im engen Kampf Onboard des Angreifers und Heck des Vorderen
        QCOMPARE(vcAutoKamera(VcMotiv::Kampf, 1, false, true, true), QStringLiteral("onboard"));
        QCOMPARE(vcAutoKamera(VcMotiv::Ueberholen, 3, false, true, true), QStringLiteral("heck"));
        // Kurve ohne Kamera in Reichweite -> wie Gerade
        QCOMPARE(vcAutoKamera(VcMotiv::Kampf, 0, true, false, false), QStringLiteral("heli"));
        QCOMPARE(vcAutoKamera(VcMotiv::Box, 0, true, true, false), QStringLiteral("heli"));
        QCOMPARE(vcAutoKamera(VcMotiv::Box, 1, false, false, false), QStringLiteral("vogel"));
        QCOMPARE(vcAutoKamera(VcMotiv::Hotlap, 0, false, true, false), QStringLiteral("verfolger"));
    }

    void platzZaehltMehrAlsEinPaarZehntel()
    {
        // Kampf um P3 mit 0,6 s schlaegt Kampf um P15 mit 0,4 s.
        VcDirector d;
        const QList<VcCar> autos = {wagen(0, 1, 100, 0),     wagen(3, 3, 1500, 4.0), wagen(4, 4, 1480, 0.6),
                                    wagen(9, 15, 3000, 5.0), wagen(10, 16, 2985, 0.4)};
        const VcMotiv m = d.waehle(autos, 0, false, L, 1000);
        QCOMPARE(m.art, VcMotiv::Kampf);
        QCOMPARE(m.fuerPlatz, 3);
    }

    void abstandDerSchrumpftZaehltMehr()
    {
        // Kampf A (P8, 0,5 s, gleichbleibend) laeuft. B (P10) rueckt in 8 s von 0,9 auf
        // 0,45 s heran - danach ist B spannender und uebernimmt.
        VcDirector d;
        QList<VcCar> autos = {wagen(0, 1, 100, 0),      wagen(7, 8, 1500, 3.0), wagen(8, 9, 1490, 0.5),
                              wagen(11, 10, 3000, 3.0), wagen(12, 11, 2960, 0.9)};
        QCOMPARE(d.waehle(autos, 0, false, L, 0).fuerPlatz, 8);
        for (double t = 500; t <= 9000; t += 500) {
            autos[4].gapAhead = std::max(0.45, 0.9 - 0.45 * t / 8000);
            const VcMotiv m = d.waehle(autos, 0, false, L, t);
            if (t < 8000)
                QCOMPARE(m.fuerPlatz, 8);                         // Haltezeit
        }
        QCOMPARE(d.waehle(autos, 0, false, L, 9500).fuerPlatz, 10);
    }

    void sperrzoneNachSpielkamera()
    {
        // 100 m hinter dem Kamera-Auto: TV-Kameras sehen das, Onboard nicht. 80 m davor
        // sieht auch die Onboard.
        VcDirector d;
        const VcCar fokus = wagen(0, 2, 1000, 1.0);
        const VcCar hinten = wagen(1, 3, 900, 1.0), vorn = wagen(2, 1, 1080, 0);
        QVERIFY(d.sichtbar(hinten, &fokus, L));
        d.setSpielkamera(QStringLiteral("onboard"));
        QVERIFY(!d.sichtbar(hinten, &fokus, L));
        QVERIFY(d.sichtbar(vorn, &fokus, L));                       // nach vorn sieht sie weit
        d.setSpielkamera(QStringLiteral("verfolger"));
        QVERIFY(!d.sichtbar(hinten, &fokus, L));
        d.setSpielkamera(QStringLiteral("tv"));
        QVERIFY(d.sichtbar(hinten, &fokus, L));
    }

    void ignorierenZeigtAlles()
    {
        // Fabian: "die Virtual Cam soll auch alles anzeigen koennen" - auch den Fokus
        // und ohne bekannten Fokus.
        VcDirector d;
        d.setSpielkamera(QStringLiteral("ignorieren"));
        const QList<VcCar> autos = {wagen(1, 1, 130, 0), wagen(0, 2, 100, 0.3)};   // Fokus 0 im Kampf
        const VcMotiv m = d.waehle(autos, 0, false, L, 1000);
        QCOMPARE(m.art, VcMotiv::Kampf);
        QCOMPARE(m.autos, (QList<int>{1, 0}));
        QVERIFY(d.gesperrt().isEmpty());
        VcDirector ohne;
        ohne.setSpielkamera(QStringLiteral("ignorieren"));
        QVERIFY(ohne.waehle(autos, 255, false, L, 1000).art != VcMotiv::Keins);
    }

    void startRundeImFeldAbP10()
    {
        // Fabian 29.11.: in Runde 1 ist der Streamer vorn - die Kamera gehoert ins Feld
        // ab P10. P2/P3 (0,2 s) waeren sonst spannender als P11/P12 (0,4 s).
        QList<VcCar> autos;
        for (int p = 1; p <= 14; ++p)
            autos.append(wagen(p, p, 4700 - (p - 1) * 300.0, 2.0));   // je 300 m auseinander
        autos[2].gapAhead = 0.2;
        autos[11].gapAhead = 0.4;
        VcDirector d;
        d.start = true;
        const VcMotiv m = d.waehle(autos, 1, false, L, 1000);      // Streamer auf P1
        QCOMPARE(m.art, VcMotiv::Kampf);
        QCOMPARE(m.fuerPlatz, 11);
        VcDirector spaeter;                                         // ab Runde 2: das ganze Feld
        QCOMPARE(spaeter.waehle(autos, 1, false, L, 1000).fuerPlatz, 2);
        // Ist ab P10 keiner frei (Streamer im Mittelfeld), doch das ganze Feld.
        VcDirector mitte;
        mitte.start = true;
        const QList<VcCar> b = {wagen(1, 1, 4000, 0), wagen(2, 2, 3990, 0.3), wagen(10, 10, 1000, 9.0),
                                wagen(11, 11, 990, 0.2)};
        const VcMotiv m2 = mitte.waehle(b, 10, false, L, 1000);
        QCOMPARE(m2.art, VcMotiv::Kampf);
        QCOMPARE(m2.fuerPlatz, 1);
    }

    void nachDerZielflaggeKeinKampf()
    {
        // Spa 29.11.: auf der Auslaufrunde stehen Plaetze und Abstaende still - P2/P3
        // (0,02 s) waren noch "FIGHT FOR P2", obwohl beide im Ziel waren.
        VcDirector d;
        d.setSpielkamera(QStringLiteral("ignorieren"));
        QList<VcCar> autos = {wagen(1, 1, 3000, 0), wagen(2, 2, 2000, 1.08), wagen(3, 3, 2010, 0.02)};
        autos[1].imZiel = autos[2].imZiel = true;
        VcMotiv m = d.waehle(autos, 255, false, L, 1000);
        QVERIFY(m.art != VcMotiv::Kampf);
        // Tauschen sie auf der Auslaufrunde die Plaetze, ist das kein Ueberholen.
        std::swap(autos[1].pos, autos[2].pos);
        d.waehle(autos, 255, false, L, 1500);
        QVERIFY(d.frisch().isEmpty());
        // Noch im Rennen: derselbe Abstand ist ein Kampf.
        autos[1].imZiel = autos[2].imZiel = false;
        VcDirector neu;
        neu.setSpielkamera(QStringLiteral("ignorieren"));
        QCOMPARE(neu.waehle(autos, 255, false, L, 1000).art, VcMotiv::Kampf);
    }

    void schilderUeberdeckenSichNicht()
    {
        QList<QRectF> r = {QRectF(0.40, 0.50, 0.20, 0.07), QRectF(0.45, 0.52, 0.20, 0.07),
                           QRectF(0.42, 0.51, 0.20, 0.07), QRectF(0.80, 0.50, 0.10, 0.07)};
        const QRectF erstes = r[0], frei = r[3];
        vcSchilderEntzerren(r);
        QCOMPARE(r[0], erstes);                                     // das wichtigste bleibt
        QCOMPARE(r[3], frei);                                       // was nicht stoert, auch
        for (int i = 0; i < r.size(); ++i)
            for (int j = i + 1; j < r.size(); ++j)
                QVERIFY2(!r[i].intersects(r[j]), qPrintable(QStringLiteral("%1/%2").arg(i).arg(j)));
        QVERIFY(r[1].bottom() < erstes.top() && r[2].bottom() < erstes.top());   // nach oben geschoben
    }

    void keinKampfUnterSafetyCar()
    {
        VcDirector d;
        d.kaempfe = false;
        const QList<VcCar> autos = {wagen(1, 1, 4000, 0), wagen(0, 2, 100, 3.0), wagen(5, 3, 2000, 2.0),
                                    wagen(6, 4, 1990, 0.3)};
        const VcMotiv m = d.waehle(autos, 0, false, L, 1000);
        QCOMPARE(m.art, VcMotiv::Fuehrender);
        QCOMPARE(m.autos, (QList<int>{1}));
    }

    void haltezeitVorBesseremMotiv()
    {
        VcDirector d;
        QList<VcCar> autos = {wagen(1, 1, 4000, 0), wagen(0, 2, 100, 3.0), wagen(5, 3, 2000, 2.0),
                              wagen(6, 4, 1990, 3.0)};
        QCOMPARE(d.waehle(autos, 0, false, L, 1000).art, VcMotiv::Fuehrender);
        autos[3].gapAhead = 0.3;                                    // jetzt ein enger Kampf
        QCOMPARE(d.waehle(autos, 0, false, L, 4000).art, VcMotiv::Fuehrender);   // erst 3 s
        QCOMPARE(d.waehle(autos, 0, false, L, 9100).art, VcMotiv::Kampf);        // nach 8 s
    }

    void sichtbarWirdSofortWeggeschnitten()
    {
        VcDirector d;
        QList<VcCar> autos = {wagen(1, 1, 4000, 0), wagen(0, 2, 100, 3.0), wagen(5, 3, 2000, 2.0),
                              wagen(6, 4, 1990, 0.3)};
        QCOMPARE(d.waehle(autos, 0, false, L, 1000).art, VcMotiv::Kampf);
        autos[1].lapDist = 1900;                                    // Fokus faehrt heran
        autos[1].p.setX(1900);
        const VcMotiv m = d.waehle(autos, 0, false, L, 1500);      // 0,5 s - Haltezeit egal
        QVERIFY(!m.autos.contains(5) && !m.autos.contains(6));
    }

    void sperreMitHysterese()
    {
        VcDirector d;
        // TV-Zone 120 m, einmal gesperrt erst ab 160 m wieder frei.
        QList<VcCar> autos = {wagen(7, 1, 110, 0), wagen(0, 2, 0, 1.0)};
        QCOMPARE(d.waehle(autos, 0, false, L, 1000).art, VcMotiv::Keins);        // 110 m: gesperrt
        autos[0].lapDist = 140;
        autos[0].p.setX(140);
        QCOMPARE(d.waehle(autos, 0, false, L, 11000).art, VcMotiv::Keins);       // 140 m: noch gesperrt
        autos[0].lapDist = 170;
        autos[0].p.setX(170);
        QCOMPARE(d.waehle(autos, 0, false, L, 21000).art, VcMotiv::Fuehrender);  // 170 m: frei
    }

    void streckenabstandUeberDieLinie()
    {
        VcDirector d;
        const VcCar fokus = wagen(0, 1, 20, 0);
        VcCar c = wagen(1, 2, 4920, 1.0);
        c.p = QVector3D(5000, 0, 0);                                // Luftlinie weit, Strecke 100 m
        QVERIFY(d.sichtbar(c, &fokus, L));
    }

    void qualiNimmtDieWeitesteSchnelleRunde()
    {
        VcDirector d;
        const QList<VcCar> autos = {wagen(0, 1, 100, 0), wagen(3, 2, 2000, 0, true), wagen(4, 3, 3000, 0, true),
                                    wagen(8, 4, 2500, 0)};
        const VcMotiv m = d.waehle(autos, 0, true, L, 1000);
        QCOMPARE(m.art, VcMotiv::Hotlap);
        QCOMPARE(m.autos, (QList<int>{4}));
    }

    void ueberholenImKampfWechseltNurDieUnterschrift()
    {
        VcDirector d;
        QList<VcCar> autos = {wagen(1, 1, 4000, 0), wagen(0, 2, 100, 3.0), wagen(5, 3, 2000, 2.0),
                              wagen(6, 4, 1990, 0.3)};
        QCOMPARE(d.waehle(autos, 0, false, L, 1000).art, VcMotiv::Kampf);
        autos[2] = wagen(5, 4, 2005, 0.2);                          // 6 geht an 5 vorbei
        autos[3] = wagen(6, 3, 2010, 2.0);
        const VcMotiv m = d.waehle(autos, 0, false, L, 2000);
        QCOMPARE(m.art, VcMotiv::Ueberholen);
        QCOMPARE(m.autos, (QList<int>{6, 5}));
        QCOMPARE(m.fuerPlatz, 3);
    }

    void platztauschOhneNaeheIstKeinUeberholen()
    {
        VcDirector d;
        QList<VcCar> autos = {wagen(1, 1, 4000, 0), wagen(0, 2, 100, 3.0), wagen(5, 3, 2000, 9.0),
                              wagen(6, 4, 3000, 9.0)};
        d.waehle(autos, 0, false, L, 1000);
        autos[2].pos = 4;                                           // Strafe: 5 faellt hinter 6
        autos[3].pos = 3;
        for (double t = 2000; t < 30000; t += 1000)
            QVERIFY(d.waehle(autos, 0, false, L, t).art != VcMotiv::Ueberholen);
    }

    void tvKamerasAnDenKurven_data()
    {
        QTest::addColumn<bool>("linksherum");
        QTest::newRow("links") << true;
        QTest::newRow("rechts") << false;
    }

    void tvKamerasAnDenKurven()
    {
        // Stadion (siehe stadion()). Erwartet: zwei Kurven, je eine Kamera AUSSEN am
        // Scheitel, und auf jeder Geraden (~1100 m zwischen den Kurvenkameras) eine dazu.
        QFETCH(bool, linksherum);
        const QList<QVector3D> p = stadion(linksherum);
        const QList<VcKurve> kurven = vcKurven(p);
        QCOMPARE(kurven.size(), 2);
        QCOMPARE(kurven[0].links, kurven[1].links);
        const QList<VcTvCam> cams = vcTvKameras(p, gleichmaessig(p.size()), kurven, 600);
        QCOMPARE(cams.size(), 4);
        int anKurve = 0;
        for (const VcTvCam& c : cams) {
            QCOMPARE(c.p.y(), 27.f);                                // 20 m ueber der (flachen) Strecke
            const double mitte = std::hypot(std::abs(c.p.x()) - 500, c.p.z());
            if (std::abs(c.p.x()) > 500) {                          // an einer Kurve: aussen
                ++anKurve;
                QVERIFY2(mitte > 80, qPrintable(QString::number(mitte)));
            } else {                                                // Gerade: 25 m daneben
                QVERIFY(std::abs(std::abs(c.p.z()) - 60) > 20);
            }
        }
        QCOMPARE(anKurve, 2);
        for (int i = 1; i < cams.size(); ++i)
            QVERIFY(cams[i].frac > cams[i - 1].frac);
    }

    void tvKameraUeberDemHuegelDavor()
    {
        // Huegel (30 m) auf der Geraden kurz vor der rechten Kurve: deren Kamera muss
        // darueber stehen, sonst sieht sie das Band von unten. Die an der linken Kurve
        // (weit weg) nicht.
        QList<QVector3D> p = stadion(true);
        for (QVector3D& q : p)
            if (q.z() < -59 && q.x() > 200 && q.x() < 470)   // Rampe hoch, oben, Rampe runter
                q.setY(std::min(30.f, 7.f + 23.f * std::min(q.x() - 200.f, 470.f - q.x()) / 50.f));
        const QList<VcTvCam> cams = vcTvKameras(p, gleichmaessig(p.size()), vcKurven(p), 600);
        auto nachX = [](const VcTvCam& a, const VcTvCam& b) { return a.p.x() < b.p.x(); };
        QCOMPARE(std::max_element(cams.begin(), cams.end(), nachX)->p.y(), 50.f);
        QCOMPARE(std::min_element(cams.begin(), cams.end(), nachX)->p.y(), 27.f);
    }

    void zwischenbildZwischenZweiProben()
    {
        // 5000-m-Runde, Start/Ziel zwischen den Proben, Kurs ueber +-pi.
        const QList<VcProbe> pr = {{1.00, {0, 0, 0}, 3.1, 4990}, {1.05, {4, 0, 0}, -3.1, 10}};
        VcProbe m = vcProbeBei(pr, 1.025, 5000);
        QCOMPARE(m.p.x(), 2.f);
        QVERIFY(std::abs(m.dist) < 1e-9);                            // 4990 -> 10: Mitte = 0
        QVERIFY(std::abs(std::abs(m.kurs) - M_PI) < 0.01);           // ueber pi, nicht durch 0
        QCOMPARE(vcProbeBei(pr, 0.5, 5000).p.x(), 0.f);              // davor: erste Probe
        QCOMPARE(vcProbeBei(pr, 1.10, 5000).p.x(), 8.f);             // dahinter: weiter ...
        QCOMPARE(vcProbeBei(pr, 3.00, 5000).p.x(), 12.f);            // ... aber hoechstens 0,1 s
        // Sprung (Rueckblende): kein Gleiten durch die Landschaft
        const QList<VcProbe> sprung = {{1.0, {0, 0, 0}, 0, 100}, {1.1, {500, 0, 0}, 0, 600}};
        QCOMPARE(vcProbeBei(sprung, 1.03, 5000).p.x(), 0.f);
        QCOMPARE(vcProbeBei(sprung, 1.07, 5000).p.x(), 500.f);
    }

    void kameraAufDemAngreifer()
    {
        // Fabian 29.11.: Kampf P1-P3 -> Kamera auf P2 (nicht auf P1), P2 gegen P3 -> auf P3.
        QCOMPARE(vcFokus(VcMotiv::Kampf, 3), 1);
        QCOMPARE(vcFokus(VcMotiv::Kampf, 2), 1);
        QCOMPARE(vcFokus(VcMotiv::Ueberholen, 2), 0);   // der Ueberholende (vorn)
        QCOMPARE(vcFokus(VcMotiv::Fuehrender, 1), 0);
        // Onboard sieht den Gegner vor sich, Heck den dahinter.
        QCOMPARE(vcKameraTraeger(false, 1, 2), 1);       // P2 gg. P3: Onboard P3 (sieht P2)
        QCOMPARE(vcKameraTraeger(true, 1, 2), 0);        //            Heck an P2 (sieht P3)
        QCOMPARE(vcKameraTraeger(false, 1, 3), 1);       // P1-P3: Onboard P2 (sieht P1)
        QCOMPARE(vcKameraTraeger(true, 1, 3), 1);        //        Heck an P2 (sieht P3)
        QCOMPARE(vcKameraTraeger(false, 0, 2), 1);       // Ueberholen: Onboard am Ueberholten
        QCOMPARE(vcKameraTraeger(true, 0, 2), 0);        //             Heck am Ueberholenden
        QCOMPARE(vcKameraTraeger(false, 0, 1), 0);       // ein Auto
        QCOMPARE(vcKameraTraeger(true, 0, 1), 0);
    }

    void rundenMeterAusDerLageWennGeklemmt()
    {
        // Spa, Runde 1 (Mitschnitt 29.11.): ab der Ziellinie meldet das Spiel 7007,5 m
        // (= Laenge), bis an der Startlinie ~400 m spaeter Runde 2 beginnt. Stadion mit
        // Start/Ziel bei Punkt 0 (x = -500, z = -60), Runde 2340 m.
        const QList<QVector3D> p = stadion(true);
        const QList<double> f = gleichmaessig(p.size());
        const double L = 2340;
        QCOMPARE(vcRundenMeter(1234.5, p[0], L, p, f), 1234.5);              // normal: unveraendert
        // 300 m hinter der Linie, aber "festgeklemmt": Lage zaehlt (Punkt 60)
        QVERIFY(std::abs(vcRundenMeter(L + 0.5, QVector3D(-200, 7, -61), L, p, f) - f[60] * L) < 1e-6);
        QVERIFY(std::abs(vcRundenMeter(-25, QVector3D(-480, 7, -60), L, p, f) - f[4] * L) < 1e-6);   // negativ
        // Weit neben der Strecke (Boxengasse) oder ohne Kontur: nur begrenzt
        QCOMPARE(vcRundenMeter(L + 0.5, QVector3D(-200, 7, 200), L, p, f), L);
        QCOMPARE(vcRundenMeter(-25, QVector3D(-200, 7, -60), L, {}, {}), 0.0);
    }

    // Strecke einmessen (ab 0.3.6): Abstand der gemessenen Raender je Konturpunkt.
    void randAbstaendeAusDerMessung()
    {
        // Kreis gegen den Uhrzeigersinn: links() zeigt dort nach aussen.
        constexpr int n = 400;
        constexpr float r = 100.f;
        QList<QVector3D> kontur;
        QList<double> frac;
        QList<VcRandPt> innen, aussen;
        for (int i = 0; i < n; ++i) {
            const double a = 2 * M_PI * i / n;
            kontur.append(QVector3D(float(r * std::cos(a)), 0, float(r * std::sin(a))));
            frac.append(double(i) / n);
            const double b = 2 * M_PI * (i + 0.5) / n;   // andere Stuetzstellen als die Kontur
            innen.append(VcRandPt{float((r - 6) * std::cos(b)), float((r - 6) * std::sin(b)), (i + 0.5) / n});
            aussen.append(VcRandPt{float((r + 7) * std::cos(b)), float((r + 7) * std::sin(b)), (i + 0.5) / n});
        }
        // Welcher Rand "links" heisst, ist egal - die Seite ergibt sich aus der Lage.
        for (const auto& [a, b] : {std::pair{innen, aussen}, std::pair{aussen, innen}}) {
            const QList<QVector2D> d = vcRandAbstaende(kontur, frac, a, b);
            QCOMPARE(d.size(), n);
            for (const QVector2D& v : d) {
                QVERIFY2(std::abs(v.x() - 7.f) < 0.2f && std::abs(v.y() - 6.f) < 0.2f,
                         qPrintable(QStringLiteral("%1 / %2").arg(v.x()).arg(v.y())));
            }
        }
        // Ohne Messung: halbe Standardbreite.
        for (const QVector2D& v : vcRandAbstaende(kontur, frac, {}, {}))
            QCOMPARE(v, QVector2D(6.f, 6.f));
        // Rundenanteil passt nicht (Rand um eine Viertelrunde versetzt): lieber Standard.
        QList<VcRandPt> versetzt = aussen;
        for (VcRandPt& q : versetzt)
            q.frac = std::fmod(q.frac + 0.25, 1.0);
        for (const QVector2D& v : vcRandAbstaende(kontur, frac, innen, versetzt))
            QCOMPARE(v, QVector2D(6.f, 6.f));
        // Mit Raendern baut das Netz.
        QVERIFY(vcStreckenNetz(kontur, 0, {}, {}, 12.f, vcRandAbstaende(kontur, frac, innen, aussen)) != nullptr);
    }
};

QTEST_GUILESS_MAIN(TestVcam)
#include "tst_vcam.moc"
