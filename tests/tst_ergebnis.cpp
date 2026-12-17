// Rennergebnis (ab 0.3.6): von der Zielflagge ueber Datei und Bild bis zu den Punkten in
// der WM-Datei - samt Sicherung und dem Schutz, dass kein Rennen doppelt zaehlt.
#include "packet_builder.h"

#include "ergebnis_karte.h"
#include "http_server.h"
#include "kers_server.h"

#include <QDateTime>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace kers::server;
using kers::test::HDR;
using kers::test::Pkt;
namespace T = kers::test;

namespace {

struct Zeile {
    int platz, punkte, status = 3, runden = 32, strafe = 0;
};

/// Vier Autos: Verstappen, Leclerc, Norris, Gast - im Datenordner liegt eine WM-Datei ohne den Gast.
struct Rennen {
    QTemporaryDir dir;
    KersServer srv{dir.path(), dir.filePath("keins.json")};
    QSignalSpy fertig{&srv, &KersServer::ergebnisDa};
    double uhr = 1.8e9;
    uint64_t uid = 42;
    QList<Zeile> zeilen{{2, 18}, {1, 25}, {4, 0, 4, 9}, {3, 15, 3, 31, 5}};
    QList<QByteArray> namen{"Verstappen", "Leclerc", "Norris", "Gast"};

    explicit Rennen(const QJsonObject& wmExtra = {})
    {
        QJsonObject wm{{"_comment", "bleibt erhalten"},
                       {"drivers", QJsonArray{
                                       QJsonObject{{"name", "Max"}, {"team", "Red Bull"}, {"base_points", 100}, {"in_game_name", "Verstappen"}},
                                       QJsonObject{{"name", "Charles"}, {"team", "Ferrari"}, {"base_points", 90}, {"in_game_name", "Leclerc"}},
                                       QJsonObject{{"name", "Lando"}, {"team", "McLaren"}, {"base_points", "50"}, {"in_game_name", "Norris"}},
                                       QJsonObject{{"name", "Reserve"}, {"team", "McLaren"}, {"base_points", 3}},
                                   }},
                       {"teams", QJsonArray{QJsonObject{{"name", "red bull"}, {"base_points", 200}}}}};
        for (auto it = wmExtra.begin(); it != wmExtra.end(); ++it)
            wm[it.key()] = it.value();
        schreiben("championship.json", QJsonDocument(wm).toJson());
        srv.setClock([this] { return uhr; });
    }
    void schreiben(const QString& name, const QByteArray& inhalt)
    {
        QFile f(dir.filePath(name));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(inhalt);
    }
    QByteArray datei(const QString& name) const
    {
        QFile f(dir.filePath(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    void session(int typ, const QList<int>& ablauf = {})
    {
        Pkt s(1, HDR + 897, uid);
        s.u8(HDR + 3, 32).u16(HDR + 4, 4909).u8(HDR + 6, typ).i8(HDR + 7, 27);      // Imola
        for (int i = 0; i < ablauf.size(); ++i)
            s.u8(HDR + 704 + i, ablauf.at(i));
        srv.feedPacket(s);
        Pkt p(4, T::SIZE_PARTICIPANTS, uid), l(2, T::SIZE_LAPDATA, uid);
        p.u8(HDR, 4);
        for (int i = 0; i < 24; ++i) {
            const int o = HDR + 1 + i * 60;
            p.u16(o + 5, i < 4 ? i + 1 : 65535);
            if (i < 4) {
                p.str(o + 10, namen.at(i));
                l.u8(HDR + i * 57 + 32, zeilen.at(i).platz).u8(HDR + i * 57 + 44, 4).u8(HDR + i * 57 + 45, 2);
            }
        }
        srv.feedPacket(p);
        srv.feedPacket(l);
    }
    /// Strafe wie vom Spiel: Art, Grund, Auto, Sekunden, Runde
    void strafe(int art, int grund, int auto_, int sek, int runde)
    {
        QByteArray d;
        for (int x : {art, grund, auto_, 255, sek, runde, 0})
            d.append(static_cast<char>(x));
        srv.feedPacket(T::event("PENA", d, uid));
    }
    void ergebnis()
    {
        Pkt f(8, T::SIZE_FINAL, uid);
        f.u8(HDR, 4);
        for (int i = 0; i < 4; ++i) {
            const Zeile& z = zeilen.at(i);
            const int o = HDR + 1 + i * 46;
            f.u8(o, z.platz).u8(o + 1, z.runden).u8(o + 2, i + 1).u8(o + 3, z.punkte).u8(o + 5, z.status);
            f.u32(o + 7, 77000 + i).f64(o + 11, 2700.0 + z.platz).u8(o + 19, z.strafe);
        }
        srv.feedPacket(f);
    }
    HttpResponse frage(const QByteArray& methode, const QString& pfad, const QJsonObject& body = {}, const QString& id = {})
    {
        HttpRequest r;
        r.method = methode;
        r.path = pfad;
        if (!id.isEmpty())
            r.query.addQueryItem("id", id);
        r.peer = QHostAddress::LocalHost;
        r.headers.insert("host", "127.0.0.1:5100");
        r.headers.insert("content-type", "application/json");
        r.body = QJsonDocument(body).toJson();
        return srv.handle(r);
    }
    QJsonObject api(const QString& id = {}) { return QJsonDocument::fromJson(frage("GET", "/api/ergebnis", {}, id).body).object(); }
    QJsonObject stand(const QString& name) const
    {
        for (const QJsonValue& v : srv.championship().value("standings").toArray())
            if (v.toObject().value("name") == name)
                return v.toObject();
        return {};
    }
};

/// {Name: Punkte} aus der Vorschau
QJsonObject punkteAus(const QJsonObject& api)
{
    QJsonObject p;
    for (const QJsonValue& v : api.value("wm").toObject().value("fahrer").toArray())
        p[v.toObject().value("name").toString()] = v.toObject().value("punkte");
    return p;
}

}  // namespace

class TstErgebnis : public QObject {
    Q_OBJECT
private slots:
    void dateiUndBild()
    {
        Rennen r;
        kers::app::ergebnisKartenAnlegen(r.srv);
        QVERIFY(r.api().value("liste").toArray().isEmpty());           // noch kein Rennen: leer statt Fehler
        r.session(8);
        r.ergebnis();                                                  // Quali zaehlt nicht
        QCOMPARE(r.fertig.count(), 0);
        r.uid = 43;
        r.session(15);
        r.ergebnis();
        r.ergebnis();                                                  // das Spiel schickt es immer wieder
        QCOMPARE(r.fertig.count(), 1);
        const QString id = r.fertig.first().first().toString();
        QVERIFY2(id.endsWith("_Imola_Rennen"), qPrintable(id));
        QCOMPARE(QImage(r.dir.filePath("ergebnisse/" + id + ".png")).size(), QSize(1600, 184 + 40 + 4 * 48 + 24));
        QVERIFY(r.api().value("bild").toBool());
        const HttpResponse bild = r.frage("GET", "/ergebnis/" + id + ".png");
        QCOMPARE(bild.status, 200);
        QCOMPARE(bild.contentType, QByteArray("image/png"));
        QVERIFY(bild.body.startsWith("\x89PNG"));
        QCOMPARE(r.frage("GET", "/ergebnis/../championship.png").status, 404);
        QCOMPARE(r.frage("GET", "/api/ergebnis", {}, "../championship").status, 404);

        // Nachtraeglich geaendert (Strafe): dieselbe Datei, neuer Inhalt
        r.uhr += 60;
        r.zeilen[0].strafe = 5;
        r.ergebnis();
        QCOMPARE(r.fertig.count(), 2);
        QCOMPARE(r.fertig.last().first().toString(), id);
        // Naechstes Rennen: steht vorn
        r.uid = 44;
        r.uhr += 3600;
        r.session(15);
        r.ergebnis();
        QCOMPARE(r.api().value("liste").toArray().size(), 2);
        QCOMPARE(r.api().value("id").toString(), r.fertig.last().first().toString());
        QCOMPARE(r.api(id).value("id").toString(), id);
    }

    void vorschauUndUebernehmen()
    {
        Rennen r;
        r.session(15);
        r.ergebnis();
        QCOMPARE(r.stand("Max").value("total_points").toInt(), 118);   // live: 100 + 18
        QJsonObject a = r.api();
        const QJsonObject wm = a.value("wm").toObject();
        QCOMPARE(wm.value("datei").toString(), QStringLiteral("championship.json"));
        QCOMPARE(punkteAus(a), (QJsonObject{{"Max", 18}, {"Charles", 25}, {"Lando", 0}, {"Reserve", 0}}));
        QCOMPARE(wm.value("fahrer").toArray().first().toObject().value("name").toString(), QStringLiteral("Charles"));   // P1 oben
        QCOMPARE(wm.value("fahrer").toArray().last().toObject().value("name").toString(), QStringLiteral("Reserve"));    // nicht dabei
        QCOMPARE(wm.value("fehlt").toArray().size(), 1);
        QCOMPARE(wm.value("fehlt").toArray().first().toObject().value("name").toString(), QStringLiteral("Gast"));

        const QByteArray vorher = r.datei("championship.json");
        const QString id = a.value("id").toString();
        QJsonObject p = punkteAus(a);
        auto senden = [&](const QJsonObject& punkte, const QString& datei = "championship.json") {
            return r.frage("POST", "/api/ergebnis", {{"id", id}, {"datei", datei}, {"punkte", punkte}});
        };
        // Ungueltiges aendert nichts
        QCOMPARE(senden(p, "andere.json").status, 409);
        for (const QJsonValue& v : {QJsonValue(101), QJsonValue(-101), QJsonValue(2.5), QJsonValue("25"), QJsonValue(QJsonValue::Null)}) {
            p["Max"] = v;
            QCOMPARE(senden(p).status, 400);
        }
        QCOMPARE(senden({}).status, 400);
        QCOMPARE(senden({{"Niemand", 25}}).status, 400);
        QCOMPARE(r.frage("POST", "/api/ergebnis", {{"id", "../championship"}, {"datei", "championship.json"}, {"punkte", p}}).status, 404);
        QCOMPARE(r.datei("championship.json"), vorher);
        QVERIFY(r.datei("championship.json.bak").isEmpty());

        // Max bekommt nach einer Strafe nur 15
        p["Max"] = 15;
        const HttpResponse ok = senden(p);
        QCOMPARE(ok.status, 200);
        a = QJsonDocument::fromJson(ok.body).object();
        QVERIFY(a.value("wm").toObject().value("gewertet").toBool());
        QCOMPARE(r.datei("championship.json.bak"), vorher);
        const QJsonObject neu = QJsonDocument::fromJson(r.datei("championship.json")).object();
        QCOMPARE(neu.value("_comment").toString(), QStringLiteral("bleibt erhalten"));
        const QJsonArray d = neu.value("drivers").toArray();
        QCOMPARE(d.at(0).toObject().value("base_points").toInt(), 115);
        QCOMPARE(d.at(1).toObject().value("base_points").toInt(), 115);
        QCOMPARE(d.at(2).toObject().value("base_points").toInt(), 50);                                    // stand als Text da
        QCOMPARE(neu.value("teams").toArray().first().toObject().value("base_points").toInt(), 215);      // eigener Teamwert

        // Die Live-Wertung zaehlt das Rennen nicht noch einmal, ein zweiter Klick auch nicht
        QCOMPARE(r.stand("Max").value("total_points").toInt(), 115);
        QCOMPARE(r.stand("Max").value("live_points").toInt(), 0);
        QCOMPARE(senden(p).status, 400);
        QCOMPARE(QJsonDocument::fromJson(r.datei("championship.json")).object(), neu);
        // Im naechsten Rennen zaehlt sie wieder
        r.uid = 77;
        r.session(15);
        QCOMPARE(r.stand("Max").value("total_points").toInt(), 133);
    }

    void eigeneListeUndSprint()
    {
        Rennen r({{"points_system", QJsonObject{{"1", 50}, {"2", 40}, {"3", 30}, {"4", 20}}}});
        r.session(15);
        r.ergebnis();
        QCOMPARE(punkteAus(r.api()), (QJsonObject{{"Max", 40}, {"Charles", 50}, {"Lando", 0}, {"Reserve", 0}}));   // Lando fiel aus
        QCOMPARE(r.stand("Charles").value("live_points").toInt(), 50);

        // Sprint-Wochenende: nach diesem Rennen (15) kommt noch das Hauptrennen (16)
        r.uid = 50;
        r.uhr += 3600;
        r.session(15, {13, 15, 8, 16});
        QCOMPARE(r.srv.state().session().type_name, QStringLiteral("Sprint"));
        QCOMPARE(r.stand("Charles").value("live_points").toInt(), 8);
        QCOMPARE(r.stand("Max").value("live_points").toInt(), 7);
        r.zeilen = {{2, 7}, {1, 8}, {4, 5}, {3, 6}};
        r.ergebnis();
        QVERIFY(r.api().value("id").toString().endsWith("_Imola_Sprint"));
        QCOMPARE(punkteAus(r.api()), (QJsonObject{{"Max", 7}, {"Charles", 8}, {"Lando", 5}, {"Reserve", 0}}));
        r.uid = 51;
        r.session(16, {13, 15, 8, 16});
        QCOMPARE(r.srv.state().session().type_name, QStringLiteral("Rennen"));
        QCOMPARE(r.stand("Charles").value("live_points").toInt(), 50);
    }

    // Discord ist hier ein kleiner Server im Test; die Adresse ist erfunden.
    void nachDiscord()
    {
        const QString adresse = QStringLiteral("https://discord.com/api/webhooks/123456789012345678/") + QString(68, QLatin1Char('k'));
        int antwort = 200;
        QList<HttpRequest> da;
        HttpServer fake([&](const HttpRequest& r) {
            da << r;
            return HttpResponse::json({{"message", "x"}}, antwort);
        });
        QVERIFY(fake.listen(QHostAddress::LocalHost, 0));

        Rennen r;
        r.namen = {"Verstappen", "@everyone", "leon_bork*x", "[klick](http://boese.test)"};
        kers::app::ergebnisKartenAnlegen(r.srv);
        r.srv.discord().setServer(QStringLiteral("http://127.0.0.1:%1").arg(fake.port()));
        r.session(15);
        r.strafe(5, 27, 1, 0, 2);                                      // Verwarnung: steht nicht in der Liste
        r.strafe(4, 21, 1, 3, 4);
        r.strafe(4, 21, 1, 3, 9);
        r.strafe(1, 17, 2, 0, 7);
        r.strafe(4, 4, 3, 10, 8);
        r.ergebnis();
        const QString id = r.fertig.first().first().toString();
        auto zustand = [&] { return r.api().value("discord").toObject(); };
        auto senden = [&] { return r.frage("POST", "/api/discord", {{"senden", id}}).status; };

        // Einrichten: nur Discord, nur an diesem PC, und die Adresse taucht nirgends wieder auf
        QCOMPARE(senden(), 400);
        for (const QString& falsch : {QStringLiteral("http://discord.com/api/webhooks/123456789012345678/") + QString(68, QLatin1Char('k')),
                                      QStringLiteral("https://discord.com.boese.test/api/webhooks/123456789012345678/") + QString(68, QLatin1Char('k')),
                                      QStringLiteral("https://boese.test/https://discord.com/api/webhooks/123456789012345678/") + QString(68, QLatin1Char('k')),
                                      adresse + "/../../x", QStringLiteral("quatsch")})
            QCOMPARE(r.frage("POST", "/api/discord", {{"webhook", falsch}}).status, 400);
        HttpRequest handy;
        handy.method = "POST";
        handy.path = "/api/discord";
        handy.peer = QHostAddress(QStringLiteral("198.51.100.7"));
        handy.headers.insert("host", "127.0.0.1:5100");
        handy.headers.insert("content-type", "application/json");
        handy.headers.insert("x-kers-key", r.srv.access().createDevice("Handy"));
        handy.body = QJsonDocument(QJsonObject{{"webhook", adresse}}).toJson();
        QCOMPARE(r.srv.handle(handy).status, 403);
        QVERIFY(!zustand().value("eingerichtet").toBool());
        QCOMPARE(r.frage("POST", "/api/discord", {{"webhook", "  " + adresse + " "}}).status, 200);
        QVERIFY(zustand().value("eingerichtet").toBool());
        QVERIFY(!r.datei("discord.json").contains("kkkk") && !r.datei("discord.json").contains("123456789012345678"));
        QVERIFY(!r.frage("GET", "/api/ergebnis").body.contains("kkkk"));
        Discord neu(r.dir.filePath("discord.json"));                  // nach einem Neustart noch da
        QVERIFY(neu.zustand().value("eingerichtet").toBool());

        // Senden: Strafen gebuendelt, Bild dabei, Namen entschaerft - WM-Stand erst nach dem Uebernehmen
        QCOMPARE(senden(), 200);
        QCOMPARE(senden(), 400);                                       // laeuft noch
        QTRY_VERIFY(!zustand().value("laeuft").toBool());
        QVERIFY2(zustand().value("ok").toBool(), qPrintable(zustand().value("meldung").toString()));
        QCOMPARE(da.size(), 1);
        QCOMPARE(da.first().path, QStringLiteral("/api/webhooks/123456789012345678/") + QString(68, QLatin1Char('k')));
        const QByteArray b = da.first().body;
        QVERIFY(b.contains("\x89PNG") && b.contains("filename=\"ergebnis.png\""));
        const qsizetype a = b.indexOf("{\"");
        const QJsonObject nachricht = QJsonDocument::fromJson(b.mid(a, b.indexOf("\r\n", a) - a)).object();
        QCOMPARE(nachricht.value("allowed_mentions").toObject().value("parse").toArray().size(), 0);
        const QJsonObject embed = nachricht.value("embeds").toArray().first().toObject();
        QCOMPARE(embed.value("title").toString(), QStringLiteral("Imola, Rennen, ") + QDateTime::fromSecsSinceEpoch(1800000000).toString("dd.MM.yyyy"));
        QCOMPARE(embed.value("description").toString(),
                 QStringLiteral("**Strafen**\n\\@everyone: 3 s zu viele Verwarnungen (Rd. 4, 9)\n"
                                "leon\\_bork\\*x: 10 s Stop & Go zu schnell in der Boxengasse (Rd. 7)\n"
                                "\\[klick\\]\\(http\\:\\/\\/boese\\.test\\): 10 s Kollision (Rd. 8)"));

        QCOMPARE(r.frage("POST", "/api/ergebnis", {{"id", id}, {"datei", "championship.json"}, {"punkte", QJsonObject{{"Max", 18}, {"Charles", 0}}}}).status, 200);
        QVERIFY(discordEmbed(id, r.srv.ergebnisse().lesen(id), QJsonDocument::fromJson(r.datei("championship.json")).object())
                    .value("description").toString().startsWith(QStringLiteral("**WM-Stand**\n1. Max: 118\n2. Charles: 90\n3. Lando: 50\n4. Reserve: 3\n\n**Strafen**")));

        // Fehler: verstaendlich und ohne Adresse
        for (const auto& [code, wort] : {std::pair{404, "neu anlegen"}, std::pair{429, "bremst"}, std::pair{500, "Fehler 500"}}) {
            antwort = code;
            QCOMPARE(senden(), 200);
            QTRY_VERIFY(!zustand().value("laeuft").toBool());
            QVERIFY(!zustand().value("ok").toBool());
            QVERIFY2(zustand().value("meldung").toString().contains(wort), qPrintable(zustand().value("meldung").toString()));
            QVERIFY(!zustand().value("meldung").toString().contains("kkkk"));
        }
        fake.close();
        QCOMPARE(senden(), 200);
        QTRY_VERIFY(!zustand().value("laeuft").toBool());
        QVERIFY2(zustand().value("meldung").toString().contains("nicht erreichbar"), qPrintable(zustand().value("meldung").toString()));

        QCOMPARE(r.frage("POST", "/api/discord", {{"webhook", ""}}).status, 200);
        QVERIFY(!zustand().value("eingerichtet").toBool());
        QVERIFY(!QFile::exists(r.dir.filePath("discord.json")));
    }

    void eigeneDateienSindKeineWm()
    {
        Rennen r;
        for (const char* f : {"udp.json", "twitch.json", "boxen.json", "discord.json", "Liga.json"})
            r.schreiben(f, "{}");
        const QJsonArray l = QJsonDocument::fromJson(r.frage("GET", "/api/champfiles").body).object().value("files").toArray();
        QCOMPARE(l, (QJsonArray{"championship.json", "Liga.json"}));
    }
};

QTEST_MAIN(TstErgebnis)
#include "tst_ergebnis.moc"
