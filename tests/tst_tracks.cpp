// Streckenkonturen: Pruefung, Ablage (eigen schlaegt mitgeliefert), Lernen.
#include "tracks.h"

#include "constants.h"

#include "jsonfile.h"
#include "payload.h"
#include "pit_loss.h"
#include "race_state.h"

#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>
#include <numbers>

using namespace kers::server;

namespace {

constexpr double R = 500.0;
const double UMFANG = 2 * std::numbers::pi * R;             // ~3141,6 m

/// n Punkte auf einem Kreis, `runden` Umlaeufe.
QList<TrackPt> kreis(int nProRunde, double runden = 1.0)
{
    QList<TrackPt> out;
    const int n = static_cast<int>(std::lround(nProRunde * runden));
    for (int i = 0; i <= n; ++i) {
        const double a = 2 * std::numbers::pi * i / nProRunde;
        out.append(TrackPt{R * std::cos(a), R * std::sin(a), std::fmod(double(i) / nProRunde, 1.0), 0});
    }
    return out;
}

QJsonArray alsJson(const QList<TrackPt>& pts)
{
    QJsonArray a;
    for (const TrackPt& p : pts)
        a.append(QJsonArray{p.x, p.z, p.frac, p.sector});
    return a;
}

}  // namespace

class TstTracks : public QObject {
    Q_OBJECT
private slots:
    void rundeTaugtPrueft()
    {
        const int L = static_cast<int>(UMFANG);
        QVERIFY(!rundeTaugt(kreis(50), L, false));                // < 60 Punkte
        QVERIFY(rundeTaugt(kreis(200), L, false));
        QVERIFY(!rundeTaugt(kreis(200), L, true));                // Track Limits
        QVERIFY(rundeTaugt(kreis(200), 0, false));                // ohne Laenge nicht pruefbar
        QVERIFY(!rundeTaugt(kreis(200), L * 2, false));           // halbe Runde
        QVERIFY(!rundeTaugt(kreis(200, 1.5), L, false));          // anderthalb Runden
        QVERIFY(rundeTaugt(kreis(200), static_cast<int>(L / 1.19), false));
    }

    void jedeStreckeDesSpielsIstDabei()
    {
        const QString ab_werk = QFINDTESTDATA("../static/tracks.json");
        QTemporaryDir dir;
        const TrackStore store(ab_werk, dir.filePath("keine.json"));
        int mitRand = 0, mitBau = 0, mitBox = 0;
        for (int id : STRECKEN_IM_SPIEL) {
            QVERIFY2(!trackInfo(id).land.isEmpty() && !trackInfo(id).colors.isEmpty(), qPrintable(trackInfo(id).name));
            QVERIFY2(store.eintrag(id), qPrintable(trackInfo(id).name));
            mitRand += !store.eintrag(id)->randL.isEmpty() && !store.eintrag(id)->randR.isEmpty();
            mitBau += !store.bau(id, store.eintrag(id)->len).isEmpty();
            mitBox += boxBekannt(*store.eintrag(id));
        }
        QCOMPARE(mitRand, 20);                                     // von Fabian eingemessen (19.12.)
        const bool vermessen = QFileInfo::exists(QFileInfo(ab_werk).dir().filePath("tracks_bau.json"));
        QCOMPARE(mitBau, vermessen ? 21 : 0);                      // liegt nicht im Repo, nur in der EXE
        QCOMPARE(mitBox, 16);
        QCOMPARE(STRECKEN_IM_SPIEL.size(), 28);               // 25 Strecken, drei davon auch rueckwaerts
        QVERIFY(trackInfo(99).land.isEmpty());                // unbekannt faellt hier auf
    }

    void vermesseneRaenderLiegenDaneben()
    {
        QTemporaryDir dir;
        const QString ab_werk = dir.filePath("tracks.json"), eigene = dir.filePath("keine.json");
        kers::json::writeObject(ab_werk, QJsonObject{{"fmt", 1}, {"10", QJsonObject{{"len", 7007}, {"pts", alsJson(kreis(100))}}}});
        const TrackStore ohne(ab_werk, eigene);
        QVERIFY(ohne.eintrag(10) && ohne.bau(10, 7007).isEmpty());
        kers::json::writeObject(dir.filePath("tracks_bau.json"), QJsonObject{{"10", QJsonObject{{"l", QJsonArray{1, 2}}}}});
        const TrackStore mit(ab_werk, eigene);
        QVERIFY(mit.bau(10, 7007).contains("l"));
        QVERIFY(mit.bau(10, 5000).isEmpty());                 // andere Laenge = andere Strecke
        QVERIFY(mit.bau(11, 7007).isEmpty());
    }

    void konturWirdAufEineRundeGekuerzt()
    {
        const int L = static_cast<int>(UMFANG);
        const QList<TrackPt> eine = kreis(200);
        QCOMPARE(konturAufEineRunde(eine, L).size(), eine.size());        // unveraendert
        const QList<TrackPt> zwei = kreis(200, 2.0);
        const QList<TrackPt> gekuerzt = konturAufEineRunde(zwei, L);
        // Bester Punkt ist Index 200 - exakt wieder am Start, kein Spalt
        QCOMPARE(gekuerzt.size(), 201);
        QVERIFY(std::hypot(gekuerzt.last().x - gekuerzt.first().x, gekuerzt.last().z - gekuerzt.first().z) < 0.01);
        QCOMPARE(konturAufEineRunde(zwei, 0).size(), zwei.size());         // ohne Laenge: nichts
    }

    void tracksPruefenIstStreng()
    {
        QJsonObject roh;
        roh["fmt"] = 1;
        roh["11"] = QJsonObject{{"len", 5793}, {"pts", alsJson(kreis(100))}, {"rot", 400}, {"flip", true}};
        roh["12"] = QJsonObject{{"len", 5000}, {"pts", alsJson(kreis(10))}};                 // < 20 Punkte
        QJsonArray kaputt = alsJson(kreis(100));
        kaputt[5] = QJsonArray{1, 2, 3};
        roh["13"] = QJsonObject{{"len", 5000}, {"pts", kaputt}};                               // Punkt mit 3 Werten
        roh["14"] = QJsonObject{{"len", 0}, {"pts", alsJson(kreis(100))}};                   // keine Laenge
        roh["abc"] = QJsonObject{{"len", 5000}, {"pts", alsJson(kreis(100))}};               // keine Zahl
        const auto t = tracksPruefen(roh);
        QCOMPARE(t.size(), 1);
        QVERIFY(t.contains(11));
        QCOMPARE(*t[11].rot, 359);
        QCOMPARE(*t[11].flip, true);
        QCOMPARE(t[11].pts.size(), 101);

        roh["fmt"] = 2;                                                                        // spaeteres Format
        QVERIFY(tracksPruefen(roh).isEmpty());
        roh.remove("fmt");
        QVERIFY(tracksPruefen(roh).isEmpty());
    }

    void eigenSchlaegtMitgeliefert()
    {
        QTemporaryDir dir;
        const QString builtin = dir.filePath("builtin.json");
        const QString user = dir.filePath("tracks.json");
        kers::json::writeObject(builtin, QJsonObject{{"fmt", 1},
            {"11", QJsonObject{{"len", 5793}, {"pts", alsJson(kreis(100))}, {"rot", 45}, {"flip", false}}},
            {"12", QJsonObject{{"len", 4000}, {"pts", alsJson(kreis(100))}}}});
        kers::json::writeObject(user, QJsonObject{{"fmt", 1},
            {"11", QJsonObject{{"len", 5793}, {"pts", alsJson(kreis(150))}}}});

        TrackStore store(builtin, user);
        QVERIFY(store.istEigen(11));
        QCOMPARE(store.eintrag(11)->pts.size(), 151);
        QCOMPARE(store.eintrag(12)->pts.size(), 101);
        QVERIFY(store.eintrag(13) == nullptr);

        int angewandt = 0;
        store.setAusrichtungAnwenden([&](const TrackEntry&) { ++angewandt; });
        TrackOutline o;
        QVERIFY(!store.laden(12, 4031, o));                         // 31 m daneben -> andere Fuehrung
        QVERIFY(o.pts.isEmpty());
        QVERIFY(store.laden(12, 4030, o));
        QVERIFY(o.done && o.fest);
        QCOMPARE(o.ver, 1);
        QCOMPARE(angewandt, 1);
        QVERIFY(store.laden(12, 0, o));                             // ohne Laenge: nicht pruefbar, nehmen

        // Eigene loeschen -> mitgelieferte gilt wieder
        QVERIFY(store.loeschen(11));
        QVERIFY(!store.loeschen(11));
        QCOMPARE(store.eintrag(11)->pts.size(), 101);

        // Ausrichtung bei nur-mitgelieferter Strecke legt eine eigene Kopie an
        store.ausrichtungMerken(12, 90, true);
        QVERIFY(store.istEigen(12));
        store.ausrichtungMerken(99, 10, false);                      // unbekannt -> nichts
        QVERIFY(!store.istEigen(99));
        TrackStore neu(builtin, user);
        QCOMPARE(*neu.eintrag(12)->rot, 90);
        QCOMPARE(*neu.eintrag(12)->flip, true);
        QVERIFY(!neu.istEigen(11));
        const QJsonObject datei = kers::json::readObject(user);
        QCOMPARE(datei.value("12").toObject().value("name").toString(), QStringLiteral("Singapur"));
    }

    // 22.12.: ein Testsender fuhr einen erfundenen Kurs unter der Nummer von Miami. Danach fehlte dort
    // die Karte, obwohl die mitgelieferte passte.
    void falscheEigeneVerdecktDieMitgelieferteNicht()
    {
        QTemporaryDir dir;
        const QString builtin = dir.filePath("builtin.json"), user = dir.filePath("tracks.json");
        kers::json::writeObject(builtin, QJsonObject{{"fmt", 1}, {"30", QJsonObject{{"len", 5410}, {"pts", alsJson(kreis(100))}}}});
        kers::json::writeObject(user, QJsonObject{{"fmt", 1}, {"30", QJsonObject{{"len", 3547}, {"pts", alsJson(kreis(150))}}}});
        TrackStore store(builtin, user);
        TrackOutline o;
        QVERIFY(store.laden(30, 3547, o) && store.istEigen(30));      // Strecke umgebaut: die eigene passt, sie bleibt
        QVERIFY(!store.laden(30, 4800, o) && store.istEigen(30));     // keine passt: neu lernen, nichts loeschen
        QVERIFY(store.laden(30, 5410, o) && o.fest);
        QCOMPARE(o.pts.size(), 101);
        QVERIFY(!TrackStore(builtin, user).istEigen(30));             // auch in der Datei weg
    }

    void lernenAusEinerRunde()
    {
        QTemporaryDir dir;
        TrackStore store(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        TrackOutline outline;
        TrackLearner learner(store, outline);
        const int tl = static_cast<int>(std::lround(UMFANG));
        learner.streckeGewechselt(7, tl);
        QVERIFY(!outline.fest);

        // Auto 0 faehrt im Kreis, 2 m je Takt, anderthalb Runden
        LearnerCar car{0, 1, false, false, false, false, 1, 0.0, 0};
        double weg = 0.0;
        int abgeschlossen = -1;
        for (int takt = 0; takt < 2400 && abgeschlossen < 0; ++takt) {
            const double a = weg / R;
            QHash<int, QPointF> pos{{0, QPointF(R * std::cos(a), R * std::sin(a))}};
            car.lapNum = 1 + static_cast<int>(weg / tl);
            car.lapDistance = std::fmod(weg, tl);
            learner.learn(pos, {car}, tl, 7);
            if (outline.done)
                abgeschlossen = takt;
            weg += 2.0;
        }
        QVERIFY2(abgeschlossen > 0, "Runde wurde nicht geschlossen");
        QVERIFY(outline.pts.size() > 500);             // alle ~6 m ein Punkt
        QVERIFY(store.istEigen(7));                                  // gespeichert
        QCOMPARE(outline.ver, 2);                                    // Wechsel + fertig
        QVERIFY(learner.refIdx().has_value());

        // Neue Session (Training -> Quali) auf derselben Strecke: die Karte bleibt stehen
        learner.sessionNeu();
        QVERIFY(outline.done);
        QVERIFY(outline.pts.size() > 500);

        // Bekannte Strecke: bleibt beim Session-Wechsel stehen (bewusste Abweichung von 0.2.6)
        QVERIFY(learner.streckeGewechselt(7, tl));
        QVERIFY(outline.fest);
        const int n = outline.pts.size();
        learner.sessionNeu();
        QCOMPARE(outline.pts.size(), n);
        // und wird nicht mehr angefasst
        learner.learn({{0, QPointF(0, 0)}}, {car}, tl, 7);
        QCOMPARE(outline.pts.size(), n);

        // Neu lernen hebt "fest" auf
        learner.neuLernen();
        QVERIFY(!outline.fest);
        QVERIFY(outline.pts.isEmpty());
    }

    // Aus der Box heraus meldet das Spiel Runde 1 mit negativen Metern bis zur Linie (Imola
    // 3.12.: -4462 -> 0, weiter Runde 1). Hungaroring 18.12.: 5476 m statt 4378, verworfen.
    void rundeAusDerBoxZaehlt()
    {
        QTemporaryDir dir;
        TrackStore store(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        TrackOutline outline;
        TrackLearner learner(store, outline);
        const int tl = static_cast<int>(std::lround(UMFANG));
        learner.streckeGewechselt(9, tl);
        LearnerCar car{0, 1, false, false, false, false, 1, 0.0, 0};
        double gefahren = 0.0;
        auto takt = [&] {
            const double m = gefahren - 0.9 * tl, a = m / R, r = gefahren < 200 ? R + 15 : R;   // Ausfahrt 15 m daneben
            car.lapNum = m < tl ? 1 : 2;
            car.lapDistance = m < tl ? m : m - tl;
            learner.learn({{0, QPointF(r * std::cos(a), r * std::sin(a))}}, {car}, tl, 9);
            gefahren += 2.0;
        };
        while (gefahren < tl * 2.2 && !outline.done)
            takt();
        QVERIFY(outline.done);
        QVERIFY(store.eintrag(9)->vorlaeufig);                       // Knick an der Ausfahrt
        QVERIFY2(gefahren < tl * 1.05, qPrintable(QString::number(gefahren / tl)));   // genau eine Runde
        for (const TrackPt& p : std::as_const(outline.pts)) {                         // Rundenanteil = Ort
            const double soll = std::fmod(std::atan2(p.z, p.x) / (2 * M_PI) + 1.0, 1.0);
            QVERIFY2(std::abs(std::remainder(p.frac - soll, 1.0)) < 0.005, qPrintable(QStringLiteral("%1 %2").arg(p.frac).arg(soll)));
        }
        while (gefahren < tl * 2.1)
            takt();
        QVERIFY(!store.eintrag(9)->vorlaeufig);                      // die naechste Runde ersetzt sie
        for (const TrackPt& p : std::as_const(outline.pts))
            QVERIFY(std::abs(std::hypot(p.x, p.z) - R) < 1.0);
    }

    // Server neu gestartet, andere Strecke: gleiche Nummer hiesse fuers HUD "nichts Neues".
    void kontrollnummerNachNeustartAnders()
    {
        QTemporaryDir dir;
        SettingsStore settings(dir.path());
        TrackStore store(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        RaceState a(settings, store), b(settings, store);
        QVERIFY(trackJson(a).value("ver").toInt() != trackJson(b).value("ver").toInt());
        QVERIFY(trackJson(a).value("pit_ver").toInt() != trackJson(b).value("pit_ver").toInt());
        QCOMPARE(trackJson(a).value("ver").toInt(), trackJson(a).value("ver").toInt());
    }

    // Zeitfahren (Fabian 19.12., Madrid und Zandvoort rueckwaerts): das Spiel stellt das Auto
    // erst an die Box und versetzt es dann auf die Strecke, "Runde neu starten" genauso.
    void spruengeSindKeineFahrt()
    {
        QTemporaryDir dir;
        const int tl = static_cast<int>(std::lround(UMFANG));
        for (const double box : {38.0, 38.0 - tl}) {                 // beides kam vor
            TrackStore store(dir.filePath("keins.json"), dir.filePath(QStringLiteral("t%1.json").arg(box)));
            TrackOutline outline;
            TrackLearner learner(store, outline);
            learner.streckeGewechselt(42, tl);
            LearnerCar car{0, 1, false, false, false, false, 1, 0.0, 0};
            double gefahren = 0.0;
            auto fahren = [&](double von, double bis) {              // Meter ab der Linie, immer Runde 1
                for (double m = von; m < bis && !outline.done; m += 2.0, gefahren += 2.0) {
                    car.lapDistance = m;
                    learner.learn({{0, QPointF(R * std::cos(m / R), R * std::sin(m / R))}}, {car}, tl, 42);
                }
            };
            car.lapDistance = box;
            learner.learn({{0, QPointF(R + 20, 30)}}, {car}, tl, 42);
            fahren(-400, tl * 0.6);                                  // ... dann "Runde neu starten"
            QVERIFY(!outline.done);
            gefahren = 0.0;
            fahren(-400, tl * 2.0);
            QVERIFY(outline.done);
            QVERIFY2(gefahren < tl * 1.05, qPrintable(QString::number(gefahren / tl)));
            QVERIFY(store.istEigen(42) && !store.eintrag(42)->vorlaeufig);
        }
    }

    // Track Limits: als Karte gut genug, bis eine saubere Runde kommt. Vorlaeufig gespeichert,
    // denn wer nach einer Runde aufhoert, will sie morgen nicht noch einmal fahren.
    void ungueltigeRundeNurVorlaeufig()
    {
        QTemporaryDir dir;
        TrackStore store(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        TrackOutline outline;
        TrackLearner learner(store, outline);
        const int tl = static_cast<int>(std::lround(UMFANG));
        learner.streckeGewechselt(7, tl);
        LearnerCar car{0, 1, false, false, false, false, 1, 0.0, 0};
        auto fahren = [&](double von, double bis) {
            for (double weg = von; weg < bis; weg += 2.0) {
                const double a = weg / R;
                car.lapNum = 1 + static_cast<int>(weg / tl);
                car.lapDistance = std::fmod(weg, tl);
                car.lapInvalid = weg > 500 && weg < tl;
                learner.learn({{0, QPointF(R * std::cos(a), R * std::sin(a))}}, {car}, tl, 7);
            }
        };
        fahren(0, tl * 1.1);
        QVERIFY(outline.done && !outline.fest);
        QVERIFY(store.istEigen(7) && store.eintrag(7)->vorlaeufig);
        store.ausrichtungMerken(7, 90, true);
        TrackStore morgen(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        TrackOutline karte;
        QVERIFY(morgen.laden(7, tl, karte) && karte.done && !karte.fest);   // da, aber lernt weiter
        const int ver = outline.ver;
        fahren(tl * 1.1, tl * 2.1);                                  // die naechste ist sauber
        QCOMPARE(outline.ver, ver + 1);
        QVERIFY(!store.eintrag(7)->vorlaeufig);
        QCOMPARE(store.eintrag(7)->rot.value_or(-1), 90);            // Drehung ueberlebt
    }

    void boxengasseWechseltReferenz()
    {
        QTemporaryDir dir;
        TrackStore store(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        TrackOutline outline;
        TrackLearner learner(store, outline);
        learner.streckeGewechselt(7, 3000);
        const LearnerCar a{0, 1, true, false, false, false, 1, 10.0, 0};     // P1, aber in der Box
        const LearnerCar b{1, 2, false, false, false, false, 1, 10.0, 0};
        learner.learn({{0, QPointF(1, 1)}, {1, QPointF(2, 2)}}, {a, b}, 3000, 7);
        QCOMPARE(*learner.refIdx(), 1);
    }

    void boxengasseAusEinerDurchfahrt()
    {
        // Auto 0 faehrt auf der Strecke, ~400 m durch die Box (in_pit) und wieder hinaus:
        // sein Weg ist die Boxengasse, wird mit der Strecke gespeichert und wieder geladen.
        // Auto 1 steht von Anfang an in der Box (Garage) - dem fehlt die Einfahrt.
        QTemporaryDir dir;
        const QString user = dir.filePath("tracks.json");
        auto fahren = [](PitLaneLearner& pit, int strecke) {
            LearnerCar car{0, 1, false, false, false, false, 1, 0.0, 0};
            const LearnerCar garage{1, 2, true, false, false, false, 1, 0.0, 0};
            for (double x = 0; x <= 600; x += 2) {
                car.inPit = x > 100 && x < 500;
                pit.learn({{0, QPointF(x, car.inPit ? 20 : 0)}, {1, QPointF(x, 40)}}, {car, garage}, strecke);
            }
        };
        int punkte = 0;
        {
            TrackStore store(dir.filePath("keins.json"), user);
            TrackOutline o;
            for (int i = 0; i < 100; ++i)
                o.pts.append(TrackPt{i * 30.0, 0, i / 100.0, 0});
            store.sichern(7, 3000, o);
            PitLaneLearner pit(store);
            pit.streckeGewechselt(7, 3000);
            QVERIFY(pit.punkte().isEmpty());
            const int ver = pit.ver();
            fahren(pit, 7);
            punkte = int(pit.punkte().size());
            QVERIFY2(punkte >= 90 && punkte <= 110, qPrintable(QString::number(punkte)));   // ~400 m / 4 m
            QCOMPARE(pit.punkte().first(), QPointF(100, 0));         // ab der Strecke ...
            QCOMPARE(pit.punkte().last(), QPointF(500, 0));          // ... bis zur Strecke
            QCOMPARE(pit.ver(), ver + 1);
            QCOMPARE(store.eintrag(7)->pit.size(), punkte);
            TrackEntry e = *store.eintrag(7);
            QVERIFY(boxBekannt(e));
            e.pitLerner = PIT_LERNER - 1;                            // aelterer Stand zaehlt nicht
            QVERIFY(!boxBekannt(e));
            QVERIFY(!boxBekannt(TrackEntry{}));
        }
        TrackStore neu(dir.filePath("keins.json"), user);
        PitLaneLearner geladen(neu);
        geladen.streckeGewechselt(7, 3000);
        QCOMPARE(int(geladen.punkte().size()), punkte);
        geladen.streckeGewechselt(7, 4200);                          // andere Laenge = andere Strecke
        QVERIFY(geladen.punkte().isEmpty());

        // Noch keine Kontur: die Boxengasse wartet und kommt mit der ersten Runde in die Datei.
        PitLaneLearner frueh(neu);
        frueh.streckeGewechselt(9, 3000);
        fahren(frueh, 9);
        QVERIFY(!frueh.punkte().isEmpty());
        QVERIFY(!neu.istEigen(9));
        TrackOutline o9;
        for (int i = 0; i < 100; ++i)
            o9.pts.append(TrackPt{i * 30.0, 5, i / 100.0, 0});
        neu.sichern(9, 3000, o9);
        QCOMPARE(neu.eintrag(9)->pit.size(), frueh.punkte().size());
    }

    void boxengasseMitStrassenOhneBoxenstopp()
    {
        // Einfahrtsstrasse (x 100-160 schraeg weg von der Strecke), in_pit 160-460 auf
        // z = 20 mit Boxenstopp bei x = 300 (Schlenker auf z = 28, steht dort), dann
        // Ausfahrtsstrasse zurueck (460-540). Gelernt wird von der Strecke bis zur Strecke,
        // ohne Schlenker. Eine alte Boxengasse (Enden 20 m neben der Strecke) faellt weg.
        QTemporaryDir dir;
        TrackStore store(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        TrackOutline o;
        for (int i = 0; i < 100; ++i)
            o.pts.append(TrackPt{i * 30.0, 0, i / 100.0, 0});
        store.sichern(7, 3000, o);
        store.boxengasseMerken(7, {QPointF(160, 20), QPointF(460, 20)});   // wie vom alten Lerner
        PitLaneLearner pit(store);
        pit.streckeGewechselt(7, 3000);
        QVERIFY(pit.punkte().isEmpty());

        auto z = [](double x) {
            if (x < 100 || x > 540)
                return 0.0;
            if (x < 160)
                return 20.0 * (x - 100) / 60;
            if (x > 460)
                return 20.0 * (540 - x) / 80;
            return 20.0 + std::max(0.0, 8.0 - std::abs(x - 300) / 2.5);   // Schlenker in die Box
        };
        LearnerCar car{0, 1, false, false, false, false, 1, 0.0, 0};
        for (double x = 0; x <= 700; x += 2) {
            car.inPit = x >= 160 && x <= 460;
            for (int k = 0; k < (x == 300 ? 40 : 1); ++k)             // Boxenstopp: 40 Pakete Stillstand
                pit.learn({{0, QPointF(x, z(x))}}, {car}, 7);
        }
        const QList<QPointF> gasse = pit.punkte();
        QVERIFY(gasse.size() >= 20);
        auto text = [](QPointF q) { return QStringLiteral("%1/%2").arg(q.x()).arg(q.y()).toUtf8(); };
        QVERIFY2(gasse.first().x() < 125 && gasse.first().y() <= 7, text(gasse.first()).constData());
        QVERIFY2(gasse.last().x() > 505 && gasse.last().y() <= 7, text(gasse.last()).constData());
        for (const QPointF& q : gasse)
            QVERIFY2(q.y() <= 20.5, text(q).constData());            // kein Schlenker
        QCOMPARE(store.eintrag(7)->pit, gasse);
    }

    void boxengasseNichtVonAusgeschiedenen()
    {
        // Spa 29.11.: Auto 0 faehrt in die Box, scheidet 0,1 s spaeter aus (DNF) und faehrt
        // in seine Garage (Schlenker auf z = 28) und wieder hinaus - daraus keine Gasse.
        // Die naechste saubere Durchfahrt (Auto 1) gilt.
        QTemporaryDir dir;
        TrackStore store(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        TrackOutline o;
        for (int i = 0; i < 100; ++i)
            o.pts.append(TrackPt{i * 30.0, 0, i / 100.0, 0});
        store.sichern(7, 3000, o);
        PitLaneLearner pit(store);
        pit.streckeGewechselt(7, 3000);
        auto z = [](double x, bool garage) {
            if (x < 100 || x > 540)
                return 0.0;
            if (x < 160)
                return 20.0 * (x - 100) / 60;
            if (x > 460)
                return 20.0 * (540 - x) / 80;
            return garage && std::abs(x - 300) < 20 ? 28.0 : 20.0;
        };
        LearnerCar aus{0, 1, false, false, false, false, 1, 0.0, 0};
        for (double x = 0; x <= 700; x += 2) {
            aus.inPit = x >= 160 && x <= 460;
            aus.dnf = x >= 164;
            for (int k = 0; k < (x == 300 ? 300 : 1); ++k)            // steht 5 s in der Garage
                pit.learn({{0, QPointF(x, z(x, true))}}, {aus}, 7);
        }
        QVERIFY(pit.punkte().isEmpty());
        QVERIFY(store.eintrag(7)->pit.isEmpty());

        LearnerCar gut{1, 2, false, false, false, false, 1, 0.0, 0};
        for (double x = 0; x <= 700; x += 2) {
            gut.inPit = x >= 160 && x <= 460;
            pit.learn({{1, QPointF(x, z(x, false))}}, {gut}, 7);
        }
        QVERIFY(pit.punkte().size() >= 20);
        for (const QPointF& q : pit.punkte())
            QVERIFY(q.y() <= 20.5);
    }

    void boxengasseVomAltenLernerWirdNeuGelernt()
    {
        // Ohne Lerner-Stand ("pit_v") stammt sie von einem aelteren Lerner - verwerfen,
        // auch wenn beide Enden auf der Strecke liegen (Fabians Spa-Gasse vom 29.11.).
        QTemporaryDir dir;
        const QString user = dir.filePath("tracks.json");
        {
            TrackStore store(dir.filePath("keins.json"), user);
            TrackOutline o;
            for (int i = 0; i < 100; ++i)
                o.pts.append(TrackPt{i * 30.0, 0, i / 100.0, 0});
            store.sichern(7, 3000, o);
            QList<QPointF> gasse;
            for (int x = 100; x <= 500; x += 4)
                gasse.append(QPointF(x, x == 100 || x == 500 ? 0 : 20));
            store.boxengasseMerken(7, gasse);
        }
        QFile f(user);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QJsonObject roh = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
        QJsonObject e = roh.value(QStringLiteral("7")).toObject();
        QCOMPARE(e.value(QStringLiteral("pit_v")).toInt(), PIT_LERNER);   // neu gelernte tragen ihn
        {
            TrackStore jetzt(dir.filePath("keins.json"), user);
            PitLaneLearner pit(jetzt);
            pit.streckeGewechselt(7, 3000);
            QCOMPARE(pit.punkte().size(), qsizetype(101));
        }
        e.remove(QStringLiteral("pit_v"));
        roh[QStringLiteral("7")] = e;
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(QJsonDocument(roh).toJson());
        f.close();
        TrackStore alt(dir.filePath("keins.json"), user);
        PitLaneLearner pit(alt);
        pit.streckeGewechselt(7, 3000);
        QVERIFY(pit.punkte().isEmpty());
    }

    // Strecke einmessen (ab 0.3.6): eine Runde des EIGENEN Autos ganz links wird der linke Rand.
    void einmessenRandAusEinerRunde()
    {
        QTemporaryDir dir;
        TrackStore store(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        TrackOutline outline;
        const int tl = static_cast<int>(std::lround(UMFANG));
        EdgeLearner rand(store, outline);
        // Ohne eigenes Auto (Zuschauer = 255) und ohne bekannte Strecke geht es nicht.
        QVERIFY(!rand.starten(true, 7, tl, 255).isEmpty());
        QVERIFY(!rand.starten(true, 7, tl, 0).isEmpty());
        TrackOutline o;
        o.pts = kreis(600);
        store.sichern(7, tl, o);
        QVERIFY(rand.starten(true, 7, tl, 0).isEmpty());
        QCOMPARE(rand.schritt(), QStringLiteral("links"));

        // Auto 0 (eigenes) faehrt 6 m weiter aussen, Auto 1 woanders - gemessen wird nur Auto 0.
        // Erst in der Box: zaehlt nicht, die Runde beginnt danach.
        const double r = R + 6.0;
        LearnerCar ich{0, 5, true, false, false, false, 1, 0.0, 0};
        LearnerCar anderer{1, 1, false, false, false, false, 1, 0.0, 0};
        double weg = 0.0;
        const int verVorher = outline.ver;
        bool fertig = false;
        for (int takt = 0; takt < 3000 && !fertig; ++takt) {
            ich.inPit = takt < 20;
            const double a = weg / R;
            QHash<int, QPointF> pos{{0, QPointF(r * std::cos(a), r * std::sin(a))}, {1, QPointF(0, 0)}};
            ich.lapNum = 1 + static_cast<int>(weg / tl);
            ich.lapDistance = std::fmod(weg, tl);
            ich.lapInvalid = takt > 100;                   // Track Limits zaehlen beim Einmessen nicht
            rand.learn(pos, {ich, anderer}, 0, tl, 7);
            fertig = rand.schritt().isEmpty();
            if (takt >= 20)
                weg += 2.0;
        }
        QVERIFY2(fertig, "Rand wurde nicht fertig");
        QCOMPARE(rand.meldung(), QStringLiteral("Linker Rand gespeichert."));
        QCOMPARE(outline.ver, verVorher + 1);              // HUD laedt neu
        const QList<TrackPt> links = store.eintrag(7)->randL;
        QVERIFY(links.size() > 500);
        QVERIFY(store.eintrag(7)->randR.isEmpty());
        for (const TrackPt& p : links)
            QVERIFY(std::abs(std::hypot(p.x, p.z) - r) < 0.5);   // nur das eigene Auto

        // Gespeichert und wieder gelesen; neu gelernte Kontur behaelt den Rand.
        TrackStore neu(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        QCOMPARE(neu.eintrag(7)->randL.size(), links.size());
        neu.sichern(7, tl, o);
        QCOMPARE(neu.eintrag(7)->randL.size(), links.size());

        // Strecke gewechselt -> Messung bricht ab.
        QVERIFY(rand.starten(false, 7, tl, 0).isEmpty());
        rand.learn({{0, QPointF(r, 0)}}, {ich}, 0, tl, 8);
        QVERIFY(rand.schritt().isEmpty());
        QVERIFY(!rand.meldung().isEmpty());
    }

    // Einmessen der Boxengasse: nur die Durchfahrt des eigenen Autos, und sie ersetzt die alte.
    void einmessenBoxengasseNurEigenesAuto()
    {
        QTemporaryDir dir;
        TrackStore store(dir.filePath("keins.json"), dir.filePath("tracks.json"));
        TrackOutline o;
        for (int i = 0; i < 100; ++i)
            o.pts.append(TrackPt{i * 30.0, 0, i / 100.0, 0});
        store.sichern(7, 3000, o);
        PitLaneLearner pit(store);
        pit.streckeGewechselt(7, 3000);
        auto fahren = [&pit](int idx, double gz) {
            // Einfahrt schraeg (100-160), in_pit 160-460 auf z = gz, Ausfahrt zurueck (460-540)
            auto z = [gz](double x) {
                if (x < 100 || x > 540)
                    return 0.0;
                if (x < 160)
                    return gz * (x - 100) / 60;
                if (x > 460)
                    return gz * (540 - x) / 80;
                return gz;
            };
            LearnerCar car{idx, 1, false, false, false, false, 1, 0.0, 0};
            for (double x = 0; x <= 700; x += 2) {
                car.inPit = x >= 160 && x <= 460;
                pit.learn({{idx, QPointF(x, z(x))}}, {car}, 7);
            }
        };
        fahren(0, 20.0);
        QVERIFY(!pit.punkte().isEmpty());
        const QList<QPointF> erste = pit.punkte();

        pit.neuLernen(1);                                  // eigenes Auto = 1
        QVERIFY(pit.lerntNeu());
        fahren(0, 25.0);                                   // ein anderes Auto: zaehlt nicht
        QCOMPARE(pit.punkte(), erste);
        QVERIFY(pit.lerntNeu());
        fahren(1, 25.0);                                   // das eigene: ersetzt die alte
        QVERIFY(!pit.lerntNeu());
        QVERIFY(pit.punkte() != erste);
        QCOMPARE(store.eintrag(7)->pit, pit.punkte());
        bool weiter = false;
        for (const QPointF& q : pit.punkte())
            weiter = weiter || q.y() > 22;
        QVERIFY(weiter);
    }

    // Was ein Stopp kostet (ab 0.3.6). Strecke 5000 m, alle fahren 70 m/s, Boxengasse von
    // 4800 m bis 300 m hinter der Linie mit 20 m/s: 500 m kosten 25 statt 7,14 s, dazu der Stopp.
    void boxenverlust()
    {
        QTemporaryDir dir;
        const QString datei = dir.filePath("boxen.json");
        struct Rennen {
            PitLoss p;
            double t = 0;
            QList<double> weg{1000, 950, 900, 850, 800, 750};
            QList<double> steht{0, 0, 0, 0, 0, 0};          // noch so lange in der Box
            QList<double> stand{0, 0, 0, 0, 0, 0};          // so lange soll gestanden werden
            bool gruen = true;
            explicit Rennen(const QString& f) : p(f) { p.strecke(27, 5000); }
            void bis(double ende, const QList<int>& stopper = {})
            {
                for (; t < ende; t += 0.05) {
                    for (int i = 0; i < weg.size(); ++i) {
                        const double d = std::fmod(weg[i], 5000);
                        const bool box = stopper.contains(i) && (d >= 4800 || d < 300) && weg[i] > 2000;
                        double v = box ? 20 : 70;
                        if (box && d >= 4990 && steht[i] < stand[i]) {
                            v = 0;
                            steht[i] += 0.05;
                        }
                        p.feed(i, int(weg[i] / 5000) + 1, d, box, box ? steht[i] : 0, gruen, t);
                        weg[i] += v * 0.05;
                    }
                }
            }
        };
        const double soll = 25 - 500 / 70.0 + PitLoss::STAND;          // 20,4 s bei einem normalen Stopp
        {
            Rennen r(datei);
            r.bis(45);                                                 // alle noch vor der Einfahrt
            QCOMPARE(r.p.sek(), PitLoss::VORGABE);
            QCOMPARE(r.p.stopps(), 0);
            // Kaputte Werte aus dem Netz duerfen die Messung nicht dauerhaft lahmlegen
            r.p.feed(2, 1, std::nan(""), false, 0, true, r.t);
            r.p.feed(3, 1, 4000, false, 0, false, 1e30);
            r.p.feed(4, 1, 4000, false, 0, false, std::nan(""));
            r.stand[2] = 2.5;
            r.bis(100, {2});
            QCOMPARE(r.p.stopps(), 1);
            QVERIFY2(qAbs(r.p.sek() - soll) < 0.2, qPrintable(QString::number(r.p.sek())));
        }
        {                                                              // steht in der Datei, gilt sofort wieder
            Rennen r(datei);
            QCOMPARE(r.p.stopps(), 1);
            r.stand = {0, 8.0, 0, 2.5, 2.5, 0};                        // Fluegelwechsel zaehlt wie ein normaler Stopp
            r.bis(110, {1, 3, 4});                                     // drei zugleich: die anderen drei sind der Massstab
            QCOMPARE(r.p.stopps(), 4);
            QVERIFY2(qAbs(r.p.sek() - soll) < 0.2, qPrintable(QString::number(r.p.sek())));
            r.p.strecke(11, 5800);                                     // andere Strecke: wieder geschaetzt
            QCOMPARE(r.p.sek(), PitLoss::VORGABE);
        }
        {                                                              // unter Safety Car lernt es nichts
            Rennen r(datei);
            r.bis(50);
            r.gruen = false;
            r.stand[2] = 2.5;
            r.bis(70, {2});
            r.gruen = true;
            r.bis(140, {2});
            QCOMPARE(r.p.stopps(), 4);
        }
        {                                                              // zu wenige Autos zum Vergleichen
            Rennen r(datei);
            r.stand = {0, 0, 2.5, 2.5, 2.5, 2.5};
            r.bis(110, {2, 3, 4, 5});
            QCOMPARE(r.p.stopps(), 4);
        }
    }
};

QTEST_GUILESS_MAIN(TstTracks)
#include "tst_tracks.moc"
