// Twitch-Befehle (ab 0.3.6): IRC-Zeilen lesen, Verbindung halten, 15 s einblenden.
// Twitch spielt ein kleiner WebSocket-Server - kein Netz noetig.
#include "http_server.h"
#include "kers_server.h"
#include "twitch_chat.h"

#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QWebSocket>
#include <QWebSocketServer>

using namespace kers::server;

namespace {

class FakeTwitch : public QObject {
public:
    QWebSocketServer srv{QStringLiteral("fake-twitch"), QWebSocketServer::NonSecureMode};
    QWebSocket* client = nullptr;
    QStringList empfangen;
    int verbindungen = 0;
    bool antworten = true;                              // Kanal gibt es

    QUrl start()
    {
        srv.listen(QHostAddress::LocalHost, 0);
        connect(&srv, &QWebSocketServer::newConnection, this, [this] {
            client = srv.nextPendingConnection();
            ++verbindungen;
            connect(client, &QWebSocket::textMessageReceived, this, [this](const QString& t) {
                empfangen << t;
                if (antworten && t.startsWith(QLatin1String("JOIN ")))
                    senden(QStringLiteral(":justinfan1!justinfan1@justinfan1.tmi.twitch.tv %1\r\n"
                                          ":tmi.twitch.tv ROOMSTATE %2").arg(t, t.mid(5)));
            });
        });
        return QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(srv.serverPort()));
    }
    void senden(const QString& zeilen) { client->sendTextMessage(zeilen + QStringLiteral("\r\n")); }
    void chat(const QString& text) { senden(QStringLiteral(":anna!anna@anna.tmi.twitch.tv PRIVMSG #kers :") + text); }
};

HttpRequest anfrage(const QByteArray& methode, const QString& pfad, const QJsonObject& body = {})
{
    HttpRequest r;
    r.method = methode;
    r.path = pfad;
    r.peer = QHostAddress(QHostAddress::LocalHost);
    r.headers.insert("host", "127.0.0.1:5100");
    if (methode == "POST") {
        r.headers.insert("content-type", "application/json");
        r.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    }
    return r;
}

QJsonObject jsonAus(const HttpResponse& r) { return QJsonDocument::fromJson(r.body).object(); }

}  // namespace

class TstTwitch : public QObject {
    Q_OBJECT
private slots:
    void befehle_data()
    {
        QTest::addColumn<QString>("zeile");
        QTest::addColumn<QString>("soll");
        const QString v = QStringLiteral(":anna!anna@anna.tmi.twitch.tv PRIVMSG #kers :");
        QTest::newRow("wm") << v + "!wm" << "wm";
        QTest::newRow("reifen") << v + "!reifen" << "reifen";
        QTest::newRow("gross") << v + "!WM" << "wm";
        QTest::newRow("unsichtbares Ende") << v + QString::fromUtf8("!wm \xF3\xA0\x80\x80") << "wm";
        QTest::newRow("mit Tags") << "@badges=;color=#FF0000;mod=0 " + v + "!wm" << "wm";
        QTest::newRow("laenger") << v + "!wmx" << "";
        QTest::newRow("im Satz") << v + "wer hat !wm gesagt" << "";
        QTest::newRow("mit Zusatz") << v + "!wm bitte" << "";
        QTest::newRow("unbekannt") << v + "!box" << "";
        QTest::newRow("me") << v + QString::fromUtf8("\x01" "ACTION !wm\x01") << "";
        QTest::newRow("kein Chat") << ":tmi.twitch.tv NOTICE #kers :!wm" << "";
        QTest::newRow("leer") << "" << "";
    }
    void befehle()
    {
        QFETCH(QString, zeile);
        QFETCH(QString, soll);
        QCOMPARE(TwitchChat::befehlAus(zeile), soll);
    }

    void kanal()
    {
        QCOMPARE(TwitchChat::kanalAus("https://www.twitch.tv/WTVF1League"), QStringLiteral("wtvf1league"));
        QCOMPARE(TwitchChat::kanalAus("twitch.tv/kers_f1/videos"), QStringLiteral("kers_f1"));
        QCOMPARE(TwitchChat::kanalAus("m.twitch.tv/kers?x=1"), QStringLiteral("kers"));
        QCOMPARE(TwitchChat::kanalAus(" #Kers "), QStringLiteral("kers"));
        QCOMPARE(TwitchChat::kanalAus("kers"), QStringLiteral("kers"));
        QVERIFY(TwitchChat::kanalAus("").isEmpty());
        QVERIFY(TwitchChat::kanalAus("zwei worte").isEmpty());
        QVERIFY(TwitchChat::kanalAus("kers\r\nJOIN #andere").isEmpty());      // nichts einschleusen
        QVERIFY(TwitchChat::kanalAus("https://example.com/kers").isEmpty());
    }

    void verbindung()
    {
        QTemporaryDir dir;
        FakeTwitch tw;
        TwitchChat c(dir.filePath("twitch.json"));
        c.setServer(tw.start(), 20);
        QSignalSpy spy(&c, &TwitchChat::befehl);
        c.start();
        QTest::qWait(50);
        QCOMPARE(tw.verbindungen, 0);                                        // ab Werk aus
        QVERIFY(c.setzen({{"an", true}, {"kanal", "twitch.tv/KERS"}}).isEmpty());
        QTRY_VERIFY(c.zustand().value("verbunden").toBool());
        QVERIFY(tw.empfangen.contains("JOIN #kers"));
        QVERIFY(tw.empfangen.filter("NICK justinfan").size() == 1);          // anonym
        QVERIFY(tw.empfangen.filter("PASS").isEmpty());                      // ohne Schluessel

        tw.senden("PING :tmi.twitch.tv");
        QTRY_VERIFY(tw.empfangen.contains("PONG :tmi.twitch.tv"));
        tw.chat("hallo");
        tw.chat("!wm");
        tw.chat("!reifen");
        QTRY_COMPARE(spy.size(), 2);
        QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("wm"));
        QCOMPARE(spy.at(1).at(0).toString(), QStringLiteral("reifen"));

        // Verbindung weg: von selbst wieder da
        tw.client->abort();
        QTRY_VERIFY(!c.zustand().value("verbunden").toBool());
        QTRY_COMPARE(tw.verbindungen, 2);
        QTRY_VERIFY(c.zustand().value("verbunden").toBool());
        // Twitch bittet um Neuverbinden (Wartung)
        tw.senden(":tmi.twitch.tv RECONNECT");
        QTRY_COMPARE(tw.verbindungen, 3);
        QTRY_VERIFY(c.zustand().value("verbunden").toBool());

        // Ausschalten trennt, Falsches wird nicht uebernommen
        QVERIFY(!c.setzen({{"kanal", "zwei worte"}}).isEmpty());
        QCOMPARE(c.zustand().value("kanal").toString(), QStringLiteral("kers"));
        QVERIFY(c.setzen({{"an", false}}).isEmpty());
        QTest::qWait(80);
        QCOMPARE(tw.verbindungen, 3);
        QCOMPARE(c.zustand().value("meldung").toString(), QStringLiteral("aus"));
        // Ausser Anmeldung und PONG ging nie etwas hinaus
        for (const QString& t : std::as_const(tw.empfangen))
            QVERIFY2(t.startsWith("CAP ") || t.startsWith("NICK ") || t.startsWith("JOIN ") || t.startsWith("PONG"), qPrintable(t));

        // Neustart: gespeichert
        TwitchChat d(dir.filePath("twitch.json"));
        QCOMPARE(d.zustand().value("kanal").toString(), QStringLiteral("kers"));
        QVERIFY(!d.zustand().value("an").toBool());
    }

    void einblendung()
    {
        QTemporaryDir dir;
        KersServer srv(dir.path(), dir.filePath("x.json"));
        double uhr = 1000.0;
        srv.setClock([&uhr] { return uhr; });
        auto regie = [&] { return srv.livePayload().value("regie").toObject(); };
        auto chat = [&](const char* b) { emit srv.twitch().befehl(QLatin1String(b)); };

        chat("wm");
        QVERIFY(regie().value("champ").toBool());
        uhr += 14.9;
        QVERIFY(regie().value("champ").toBool());
        uhr += 0.2;
        QVERIFY(!regie().value("champ").toBool());                           // nach 15 s weg

        // Derselbe Befehl nach der Pause (10 s) startet die 15 s neu, davor passiert nichts
        chat("reifen");
        QCOMPARE(regie().value("chart").toString(), QStringLiteral("reifen"));
        uhr += 5;
        chat("reifen");
        uhr += 5.1;
        chat("reifen");
        uhr += 14;
        QCOMPARE(regie().value("chart").toString(), QStringLiteral("reifen"));
        // Ein anderer Befehl ersetzt die Anzeige
        chat("wm");
        QVERIFY(regie().value("champ").toBool());
        QCOMPARE(regie().value("chart").toString(), QStringLiteral("none"));

        // Die Regie greift ein: sofort weg
        QCOMPARE(jsonAus(srv.handle(anfrage("POST", "/api/regie", {{"champ", false}}))).value("champ").toBool(), false);
        QVERIFY(!regie().value("champ").toBool());
        // ... und was sie selbst zeigt, ueberschreibt kein Zuschauer
        srv.handle(anfrage("POST", "/api/regie", {{"chart", "gap"}}));
        uhr += 60;
        chat("reifen");
        QCOMPARE(regie().value("chart").toString(), QStringLiteral("gap"));
        // Reifen gibt es auch von Hand
        QCOMPARE(jsonAus(srv.handle(anfrage("POST", "/api/regie", {{"chart", "reifen"}}))).value("chart").toString(),
                 QStringLiteral("reifen"));
    }

    void api()
    {
        QTemporaryDir dir;
        KersServer srv(dir.path(), dir.filePath("x.json"));
        QJsonObject z = jsonAus(srv.handle(anfrage("GET", "/api/twitch")));
        QCOMPARE(z.value("an").toBool(), false);
        QCOMPARE(z.value("pause").toInt(), 10);
        QCOMPARE(srv.handle(anfrage("POST", "/api/twitch", {{"kanal", "http://boese.example"}})).status, 400);
        z = jsonAus(srv.handle(anfrage("POST", "/api/twitch", {{"kanal", "twitch.tv/Kers"}, {"pause", 99999}})));
        QCOMPARE(z.value("kanal").toString(), QStringLiteral("kers"));
        QCOMPARE(z.value("pause").toInt(), 600);
        QVERIFY(QFile::exists(dir.filePath("twitch.json")));
    }
};

QTEST_GUILESS_MAIN(TstTwitch)
#include "tst_twitch.moc"
