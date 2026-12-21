// derive: Sektorfarben und das Stehenlassen des Quali-Ergebnisses.
#include "demo_feed.h"
#include "bild_takt.h"
#include "derive.h"
#include "extras.h"
#include "models.h"
#include "parts.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>

#include <cmath>

using namespace kers::hud;

namespace {

QJsonObject driver(int idx, int pos, double s1, double s2, double last, double best = 0.0)
{
    return QJsonObject{
        {"index", idx}, {"position", pos}, {"driver_status", 4}, {"in_pit", false},
        {"sector1", s1}, {"sector2", s2}, {"last_lap", last}, {"best_lap", best},
        {"current_lap_time", 0.0}, {"sector", 2}, {"ers_mode", 2}, {"ers_pct", 80.0},
    };
}

QJsonObject payload(bool quali, const QJsonArray& drivers, bool connected = true, int lap = 1)
{
    QJsonObject session{{"type", quali ? 5 : 10}, {"is_quali", quali}, {"current_lap", lap}};
    return QJsonObject{{"connected", connected}, {"drivers", drivers}, {"session", session},
                       {"start_lights", QJsonObject{{"num", 0}, {"out", false}, {"age", 9999}}}};
}

}  // namespace

class TstDerive : public QObject {
    Q_OBJECT
private slots:
    // Das Ruckel-Protokoll nennt den Richtigen.
    void ruckelnZuordnen()
    {
        // 10 s lang alle 6 ms ein Bild, jedes 100. kommt 50 ms spaeter: wer war's?
        enum Wer { Karte, Anzeige, Zeichnen, Blockiert, Spiel, NichtsNeues };
        auto lauf = [](Wer wer) {
            BildTakt b;
            double t = 0;
            for (int i = 1; t < 10100; ++i) {
                const bool haengt = i % 100 == 0;
                const double ende = t + (haengt ? 50 : 6);
                for (double p = t + 2; p < ende; p += 4) {
                    if (!(haengt && wer == Blockiert))
                        b.puls(p);
                    if (!(haengt && (wer == Blockiert || wer == Spiel)))
                        b.daten(p);
                }
                b.puls(ende - 1);
                b.daten(ende - 1);
                b.beginn(haengt && (wer == Karte || wer == Anzeige || wer == Zeichnen) ? t + 1 : ende - 1);
                b.darf(haengt && wer == Zeichnen ? t + 1 : haengt && wer == Anzeige ? t + 2 : ende - 1);
                b.gezeichnet(haengt && wer == Anzeige ? t + 3 : ende - 0.5);
                if (const QString z = b.gezeigt(t = ende); !z.isEmpty())
                    return z;
            }
            return QString();
        };
        QVERIFY2(lauf(Karte).contains("laengste 50 ms - Windows/Grafikkarte 15x, KERS 0x, keine Daten vom Spiel 0x"), qPrintable(lauf(Karte)));
        QVERIFY2(lauf(Anzeige).contains("Windows/Grafikkarte 15x"), qPrintable(lauf(Anzeige)));
        QVERIFY2(lauf(Zeichnen).contains("Windows/Grafikkarte 0x, KERS 15x"), qPrintable(lauf(Zeichnen)));
        QVERIFY2(lauf(Blockiert).contains("KERS 15x, keine Daten vom Spiel 0x"), qPrintable(lauf(Blockiert)));
        QVERIFY2(lauf(Spiel).contains("KERS 0x, keine Daten vom Spiel 15x"), qPrintable(lauf(Spiel)));
        QCOMPARE(lauf(NichtsNeues), QString());
    }

    void sektorfarben_sessionBestLila_persoenlichGruen_langsamerGelb()
    {
        Config cfg;
        SharedState sh(cfg);
        // Zwei Fahrer in der Quali: Fahrer 1 setzt S1 30.0, Fahrer 2 S1 30.5.
        QJsonArray drivers{driver(1, 1, 30.0, 40.0, 0.0), driver(2, 2, 30.5, 40.5, 0.0)};
        const DeriveResult r = sh.derive(payload(true, drivers));
        QCOMPARE(r.drivers.size(), 2);
        // Fahrer 1: beide Sektoren Session-Best -> "sp"
        SectorView v1 = sh.sectorView(r.drivers.at(0), true, QStringLiteral("track"));
        QCOMPARE(v1.classes[0], QStringLiteral("sp"));
        QCOMPARE(v1.classes[1], QStringLiteral("sp"));
        QCOMPARE(v1.classes[2], QString());          // S3 noch nicht gefahren
        // Fahrer 2: persoenliche Bestzeit, aber nicht Session-Best -> "sg"
        SectorView v2 = sh.sectorView(r.drivers.at(1), true, QStringLiteral("track"));
        QCOMPARE(v2.classes[0], QStringLiteral("sg"));
        // Naechste Runde: Fahrer 2 faehrt S1 langsamer als seine Bestzeit -> "sy"
        QJsonArray drivers2{driver(1, 1, 30.0, 40.0, 0.0), driver(2, 2, 31.0, 40.5, 0.0)};
        const DeriveResult r2 = sh.derive(payload(true, drivers2));
        SectorView v3 = sh.sectorView(r2.drivers.at(1), true, QStringLiteral("track"));
        QCOMPARE(v3.classes[0], QStringLiteral("sy"));
    }

    void ungueltigeRunde_S3WirdKeinBestsektor()
    {
        Config cfg;
        SharedState sh(cfg);
        // Track Limits in S3: 30 + 40 + 25 = 95, Runde ungueltig.
        QJsonObject d = driver(1, 1, 30.0, 40.0, 0.0);
        d["lap_invalid"] = true;
        sh.derive(payload(true, QJsonArray{d}));
        // Linie: neue Runde (wieder gueltig), S1/S2 auf 0, letzte Runde 95.
        sh.derive(payload(true, QJsonArray{driver(1, 1, 0.0, 0.0, 95.0)}));
        QVERIFY(std::isinf(sh.secBest()[2]));
        // Gegenprobe: gueltige Runde 96 -> S3 26 zaehlt.
        sh.derive(payload(true, QJsonArray{driver(1, 1, 30.0, 40.0, 95.0)}));
        sh.derive(payload(true, QJsonArray{driver(1, 1, 0.0, 0.0, 96.0)}));
        QCOMPARE(sh.secBest()[2], 26.0);
    }

    void imRennenKeineEinfaerbung()
    {
        Config cfg;
        SharedState sh(cfg);
        QJsonArray drivers{driver(1, 1, 30.0, 40.0, 0.0)};
        const DeriveResult r = sh.derive(payload(false, drivers));
        SectorView v = sh.sectorView(r.drivers.at(0), false, QString());
        QCOMPARE(v.classes[0], QString());
        QCOMPARE(v.times[0], 30.0);
    }

    void qualiErgebnisBleibtStehen_bisAmpelOderRennen()
    {
        Config cfg;
        SharedState sh(cfg);
        double now = 0.0;
        sh.setClock([&now]() { return now; });
        QJsonArray q{driver(1, 1, 30.0, 40.0, 90.0, 90.0)};
        sh.maybeHoldQuali(payload(true, q));
        // Das Spiel schaltet um: Rennen, aber noch keine Runde und keine Fahrer.
        QJsonObject rennen = payload(false, QJsonArray(), true, 0);
        QJsonObject held = sh.maybeHoldQuali(rennen);
        QVERIFY(held.value("session").toObject().value("_quali_result").toBool());
        QCOMPARE(held.value("drivers").toArray().size(), 1);
        QCOMPARE(held.value("focus_index").toInt(), -1);
        // Startampel -> Ergebnis faellt.
        QJsonObject ampel = rennen;
        ampel["start_lights"] = QJsonObject{{"num", 3}, {"out", false}, {"age", 1.0}};
        QVERIFY(!sh.maybeHoldQuali(ampel).value("session").toObject().value("_quali_result").toBool());
    }

    void qualiErgebnisLaeuftNachHoldsAb()
    {
        Config cfg;
        SharedState sh(cfg);
        double now = 0.0;
        sh.setClock([&now]() { return now; });
        QJsonArray q{driver(1, 1, 30.0, 40.0, 90.0, 90.0)};
        sh.maybeHoldQuali(payload(true, q));
        QJsonObject rennen = payload(false, QJsonArray(), true, 0);
        QVERIFY(sh.maybeHoldQuali(rennen).value("session").toObject().value("_quali_result").toBool());
        now = 301 * 1000.0;                              // holds = 300 s
        QVERIFY(!sh.maybeHoldQuali(rennen).value("session").toObject().value("_quali_result").toBool());
    }

    void gapVerlaufProRunde()
    {
        Config cfg;
        SharedState sh(cfg);
        QJsonArray d1{driver(1, 1, 30.0, 40.0, 90.0), driver(2, 2, 30.0, 40.0, 91.0)};
        QJsonObject p = payload(false, d1, true, 3);
        QJsonArray drv = p.value("drivers").toArray();
        QJsonObject second = drv.at(1).toObject();
        second["gap_to_leader"] = 2.345;
        drv[1] = second;
        p["drivers"] = drv;
        sh.derive(p);
        QVERIFY(sh.gapHist().contains(3));
        QCOMPARE(sh.gapHist().value(3).value(2), 2.35);   // auf 1/100 gerundet
        QCOMPARE(sh.lapHist().value(3).value(1), 90.0);
    }

    void nameplateEinstellungen()
    {
        // Stil, Titel, Banner, Dauer (3-60), Wiederholung (0-60) und Einblenden kommen im HUD an
        Config cfg;
        cfg.apply(QJsonObject{{"nameplate_stil", "karte"}, {"nameplate_titel", "LIVE"}, {"nameplate_modus", "banner"},
                              {"nameplate_dauer", 99}, {"nameplate_alle", 0}, {"nameplate_anim", "ploppen"}});
        SettingsState s;
        s.apply(cfg);
        QCOMPARE(s.nameplateStil(), QStringLiteral("karte"));
        QCOMPARE(s.nameplateTitel(), QStringLiteral("LIVE"));
        QVERIFY(s.nameplateBanner());
        QCOMPARE(s.nameplateDauer(), 60);
        QCOMPARE(s.nameplateAlle(), 0);
        QVERIFY(s.nameplatePloppen());
        // Vorgaben ohne Server
        SettingsState leer;
        leer.apply(Config());
        QCOMPARE(leer.nameplateStil(), QStringLiteral("balken"));
        QCOMPARE(leer.nameplateTitel(), QStringLiteral("LIVE COMMENTARY"));
        QVERIFY(!leer.nameplateBanner());
        QCOMPARE(leer.nameplateDauer(), 10);
        QCOMPARE(leer.nameplateAlle(), 10);
        QVERIFY(!leer.nameplatePloppen());
    }

    // Layout bearbeiten: die Vorschau ist ein Standbild - im Rennen ab Runde 3 mit vier
    // festen Zweikaempfen (volle Battle-Boxen), in der Quali 2:50 vor Schluss. Die normale
    // Demo (--demo) laeuft dagegen weiter.
    void vorschauStehtStill()
    {
        auto zweiStaende = [](bool quali, bool vorschau) {
            DemoFeed f(60, quali, vorschau);
            QSignalSpy spy(&f, &Feed::payload);
            f.start();
            while (spy.count() < 3 && spy.wait(2000)) {
            }
            f.stop();
            if (spy.count() < 3)
                return std::make_pair(QJsonObject(), QJsonObject());
            return std::make_pair(spy.first().at(0).toJsonObject(), spy.last().at(0).toJsonObject());
        };

        const auto [rennen, rennenSpaeter] = zweiStaende(false, true);
        QVERIFY(!rennen.isEmpty());
        QCOMPARE(rennen.value("drivers"), rennenSpaeter.value("drivers"));
        QVERIFY(rennen.value("session").toObject().value("current_lap").toInt() >= 3);
        QMap<int, double> vorn;
        for (const QJsonValue& v : rennen.value("drivers").toArray())
            vorn[v.toObject().value("position").toInt()] = v.toObject().value("gap_to_ahead").toDouble();
        for (int p : {2, 4, 6, 8})
            QVERIFY2(vorn.value(p) > 0.0 && vorn.value(p) < 0.5, qPrintable(QStringLiteral("P%1").arg(p)));
        for (int p : {3, 5, 7, 9})
            QVERIFY2(vorn.value(p) >= 4.0, qPrintable(QStringLiteral("P%1").arg(p)));

        const auto [quali, qualiSpaeter] = zweiStaende(true, true);
        QVERIFY(!quali.isEmpty());
        QCOMPARE(quali.value("drivers"), qualiSpaeter.value("drivers"));
        QCOMPARE(quali.value("session").toObject().value("time_left").toInt(), 170);

        const auto [demo, demoSpaeter] = zweiStaende(false, false);
        QVERIFY(!demo.isEmpty());
        QVERIFY(demo.value("drivers") != demoSpaeter.value("drivers"));
    }

    // Layout bearbeiten: was sonst nur bei einem Ereignis kurz kommt, steht fest im Bild
    // (OverlayBridge::updateParts reicht `vorschau` durch).
    void vorschauHaeltEreignisseFest()
    {
        Config cfg;
        SharedState sh(cfg);
        DemoFeed f(60, false, true);
        QSignalSpy spy(&f, &Feed::payload);
        f.start();
        QVERIFY(spy.wait(2000));
        f.stop();
        const QJsonObject data = spy.first().at(0).toJsonObject();
        QCOMPARE(data.value("start_lights").toObject().value("num").toInt(), 5);
        const DeriveResult res = sh.derive(data);
        const QJsonObject session = data.value("session").toObject();
        const int focus = data.value("focus_index").toInt();

        Onboard onboard(sh, cfg);
        onboard.update(res.drivers, focus, true, session, true);
        QVERIFY(!onboard.isVisible());                   // im Rennen sonst nur hinter dem Safety Car
        onboard.update(res.drivers, focus, true, session, true, true);
        QVERIFY(onboard.isVisible());

        PitProjection proj;
        proj.update(res.drivers, focus, session, true, true, true);
        QVERIFY(proj.isVisible());                       // auch ohne Schaden

        FastestLap fl(cfg);
        fl.update(session, true, true, true);
        QVERIFY(fl.isVisible());

        LowerThird lt(sh, cfg);
        lt.update(res.drivers, focus, session, true, true, true);
        lt.update(res.drivers, focus, session, true, true, true);
        QVERIFY(lt.isVisible());

        PitCards pit;
        pit.vorschau(res.drivers);
        pit.vorschau(res.drivers);                       // jeder Takt dieselbe Karte
        QCOMPARE(static_cast<SlotModel*>(pit.cards())->count(), 1);
        pit.leeren();
        QCOMPARE(static_cast<SlotModel*>(pit.cards())->count(), 0);

        MessageBanner banner;
        banner.festhalten(QStringLiteral("!"), QStringLiteral("TRACK LIMITS"), QStringLiteral("#ffcc00"));
        banner.push(QStringLiteral("?"), QStringLiteral("andere"), QStringLiteral("#ffffff"));
        QCOMPARE(banner.text(), QStringLiteral("TRACK LIMITS"));   // nichts draengt sich vor
        QVERIFY(banner.isVisible());
        banner.leeren();
        QVERIFY(!banner.isVisible());
    }

    // B steht hinter A. Wer zuerst stoppt, entscheidet: Undercut (B) oder Overcut (A, B bleibt draussen).
    void underUndOvercut_data()
    {
        QTest::addColumn<int>("zuerst");                 // 0 = A, 1 = B
        QTest::addColumn<bool>("bVorn");                 // am Ende
        QTest::addColumn<QStringList>("meldungen");
        QTest::newRow("Undercut klappt") << 1 << true << QStringList{"UNDERCUT-VERSUCH: B auf A", "UNDERCUT FUNKTIONIERT: B vor A"};
        QTest::newRow("Undercut scheitert") << 1 << false << QStringList{"UNDERCUT-VERSUCH: B auf A", "UNDERCUT GESCHEITERT: A bleibt vor B"};
        QTest::newRow("Overcut klappt") << 0 << true << QStringList{"OVERCUT FUNKTIONIERT: B vor A"};
        QTest::newRow("Overcut misslingt: still") << 0 << false << QStringList{};
    }
    void underUndOvercut()
    {
        QFETCH(int, zuerst);
        QFETCH(bool, bVorn);
        QFETCH(QStringList, meldungen);
        MessageBanner banner;
        Undercut u(&banner);
        QStringList gesehen;
        auto stand = [&](int posA, bool boxA, int posB, bool boxB, double abstand) {
            QJsonObject a = driver(0, posA, 0, 0, 0), b = driver(1, posB, 0, 0, 0);
            a["name"] = "A", a["in_pit"] = boxA, a["gap_to_ahead"] = 5.0;
            b["name"] = "B", b["in_pit"] = boxB, b["gap_to_ahead"] = abstand;
            u.update({a, b}, QJsonObject{{"current_lap", 10}}, true, true);
            if (banner.isVisible())
                gesehen << banner.text();
            banner.leeren();
        };
        stand(3, false, 4, false, 1.2);
        stand(3, zuerst == 0, 4, zuerst == 1, 1.2);      // der Erste faehrt rein
        stand(zuerst ? 3 : 8, false, zuerst ? 8 : 3, false, 25.0);
        stand(zuerst ? 3 : 8, zuerst == 1, zuerst ? 8 : 3, zuerst == 0, 25.0);   // dann der andere
        stand(bVorn ? 6 : 5, false, bVorn ? 5 : 6, false, 25.0);
        stand(bVorn ? 6 : 5, false, bVorn ? 5 : 6, false, 25.0);
        QCOMPARE(gesehen, meldungen);
    }

    // Platz nach dem Stopp mit dem gemessenen Boxenverlust der Strecke (ab 0.3.6)
    void projektionMitBoxenverlust()
    {
        QList<QJsonObject> feld;
        for (int i = 0; i < 4; ++i) {
            QJsonObject d = driver(i, i + 1, 0, 0, 0);
            d["gap_to_leader"] = i * 9.0;                 // 0, 9, 18, 27 s
            d["dmg_fl"] = i == 0 ? 60 : 0;
            feld << d;
        }
        PitProjection p;
        p.update(feld, 0, {{"current_lap", 10}}, true, true);
        QCOMPARE(p.projected(), 3);                       // aelterer Server: 22 s
        QCOMPARE(p.verlust(), 0.0);
        p.update(feld, 0, {{"current_lap", 10}, {"pit_loss", 22.0}, {"pit_loss_n", 0}}, true, true);
        QCOMPARE(p.verlust(), 0.0);                       // nur geschaetzt: nicht anzeigen
        p.update(feld, 0, {{"current_lap", 10}, {"pit_loss", 27.8}, {"pit_loss_n", 5}}, true, true);
        QCOMPARE(p.projected(), 4);
        QCOMPARE(p.verlust(), 27.8);
    }

    // Reifen-Anzeige (ab 0.3.6): Balken in gefahrenen Runden. Werte aus dem Rennen Imola 3.12.
    void reifenZeilen()
    {
        auto fahrer = [](int pos, int runde, bool ziel, bool raus, const QJsonArray& reifen) {
            return QJsonObject{{"position", pos}, {"name", QStringLiteral("F%1").arg(pos)}, {"team", "Ferrari"},
                               {"lap_num", runde}, {"finished", ziel}, {"dnf", raus}, {"reifen", reifen}};
        };
        const QJsonArray mhh{QJsonArray{"M", 13}, QJsonArray{"H", 20}, QJsonArray{"H", 0}};
        int max = 0;
        // Runde 24 laeuft: gefahren sind 23, der letzte Satz also 3 Runden
        QVariantList z = Charts::reifenZeilen({fahrer(1, 24, false, false, mhh), fahrer(2, 24, false, false, {})},
                                              {{"total_laps", 32}}, &max);
        QCOMPARE(max, 32);
        QCOMPARE(z.size(), 1);                                   // ohne Reifendaten keine Zeile
        QVariantList t = z.at(0).toMap().value("teile").toList();
        QCOMPARE(t.size(), 3);
        QCOMPARE(t.at(1).toMap().value("von").toInt(), 13);
        QCOMPARE(t.at(1).toMap().value("bis").toInt(), 20);
        QCOMPARE(t.at(2).toMap().value("bis").toInt(), 23);
        QVERIFY(t.at(0).toMap().value("hell").toBool());
        // Im Ziel zaehlt die letzte Runde mit; Ausfall gedimmt; Wechsel in der laufenden Runde: kein Minus
        z = Charts::reifenZeilen({fahrer(1, 32, true, false, mhh),
                                  fahrer(2, 13, false, true, {QJsonArray{"M", 13}, QJsonArray{"H", 0}})},
                                 {{"total_laps", 32}}, &max);
        QCOMPARE(z.at(0).toMap().value("teile").toList().at(2).toMap().value("bis").toInt(), 32);
        QVERIFY(z.at(1).toMap().value("raus").toBool());
        const QVariantMap letzter = z.at(1).toMap().value("teile").toList().at(1).toMap();
        QCOMPARE(letzter.value("bis").toInt(), letzter.value("von").toInt());
        // Quali: das Spiel meldet total_laps 1, die Achse richtet sich nach den Runden
        Charts::reifenZeilen({fahrer(1, 9, false, false, {QJsonArray{"S", 0}})}, {{"total_laps", 1}, {"is_quali", true}}, &max);
        QCOMPARE(max, 8);
    }
};

QTEST_GUILESS_MAIN(TstDerive)
#include "tst_derive.moc"
