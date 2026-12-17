// Automatische Kamera (ab 0.3.6): wann sie schaltet - und vor allem, wann nicht.
// Tasten landen in einer Liste statt im Spiel, das "Fenster vorne" ist ein Schalter.
#include "packet_builder.h"

#include "auto_kamera.h"
#include "kers_server.h"

#include <QTemporaryDir>
#include <QTest>

using namespace kers::server;
using kers::app::AutoKamera;
using kers::test::HDR;
using kers::test::Pkt;
namespace T = kers::test;

namespace {

/// Zuschauer in einem Rennen mit acht Autos; gaps[i] = Abstand von Platz i+1 zum Vordermann.
struct Zuschauer {
    QTemporaryDir dir;
    KersServer srv{dir.path(), dir.filePath("keins.json")};
    AutoKamera kam{srv};
    double uhr = 1000.0;
    bool vorn = true;                                  // das Spiel liegt im Vordergrund
    bool zuschauen = true;
    int fokus = 0;                                     // Auto-Index im Spielbild
    bool greift = true;                                // das Spiel schaltet auf Tastendruck um
    QList<double> gaps{0, 3, 3, 3, 3, 3, 3, 3};
    QStringList tasten;

    Zuschauer()
    {
        srv.setClock([this] { return uhr; });
        kam.setSpielVorn([this] { return vorn; });
        srv.camKeys().setSender([this](quint16 scan, bool, bool up) {
            if (up || scan < 0x02 || scan > 0x0B)       // Ziffern 1-9, 0
                return true;
            const int platz = scan - 0x01;
            tasten << QString::number(platz);
            if (greift)
                fokus = platz - 1;                      // Platz n = Index n-1
            return true;
        });
        Pkt p(4, T::SIZE_PARTICIPANTS);
        p.u8(HDR, 8);
        for (int i = 0; i < 24; ++i) {
            const int o = HDR + 1 + i * 60;
            p.u16(o + 5, i < 8 ? i : 65535);
            if (i < 8)
                p.u8(o + 8, i + 1).str(o + 10, "F" + QByteArray::number(i + 1));
        }
        session();
        srv.feedPacket(p);
        schalter(true);
    }
    void schalter(bool an)
    {
        HttpRequest r;
        r.method = "POST";
        r.path = QStringLiteral("/api/regie");
        r.peer = QHostAddress(QHostAddress::LocalHost);
        r.headers.insert("host", "127.0.0.1:5100");
        r.headers.insert("content-type", "application/json");
        r.body = an ? R"({"autocam":true})" : R"({"autocam":false})";
        QCOMPARE(srv.handle(r).status, 200);
    }
    void session()
    {
        Pkt s(1, T::SIZE_SESSION_MIN);
        s.u8(HDR + 3, 20).u16(HDR + 4, 5000).u8(HDR + 6, 15).i8(HDR + 7, 10).u8(HDR + 8, 13);
        s.u8(HDR + 15, zuschauen).u8(HDR + 16, zuschauen ? fokus : 255);
        srv.feedPacket(s);
    }
    void laeuft(double sek)
    {
        for (int n = static_cast<int>(sek * 2 + 0.5); n > 0; --n) {
            uhr += 0.5;
            session();
            Pkt lap(2, T::SIZE_LAPDATA);
            for (int i = 0; i < 8; ++i) {
                const int o = HDR + i * 57;
                lap.u16(o + 14, static_cast<int>(gaps.at(i) * 1000)).f32(o + 20, 3000 - i * 100);
                lap.u8(o + 32, i + 1).u8(o + 33, 5).u8(o + 44, 4).u8(o + 45, 2);
            }
            srv.feedPacket(lap);
            kam.pruefen();
            QTRY_VERIFY(!srv.camKeys().busy());          // Tastenfolge laeuft ueber einen Timer
        }
    }
    QString text() const { return srv.regie().value("autocam_text").toString(); }
};

}  // namespace

class TstAutoKamera : public QObject {
    Q_OBJECT
private slots:
    void gehtAufDenAngreifer()
    {
        Zuschauer z;
        z.gaps[3] = 0.3;                                  // P4 klebt an P3
        z.laeuft(2);
        QCOMPARE(z.tasten, QStringList{"4"});
        QCOMPARE(z.text(), QStringLiteral("P4 F4"));
        z.laeuft(20);
        QCOMPARE(z.tasten, QStringList{"4"});             // schon da: nichts mehr druecken
    }

    void mindestensZwoelfSekunden()
    {
        Zuschauer z;
        z.gaps[3] = 0.6;
        z.laeuft(1);
        QCOMPARE(z.tasten, QStringList{"4"});
        z.gaps[1] = 0.1;                                  // viel spannender: Kampf um P1
        z.laeuft(10);
        QCOMPARE(z.tasten, QStringList{"4"});
        z.laeuft(3);
        QCOMPARE(z.tasten, (QStringList{"4", "2"}));
    }

    void gesperrt_data()
    {
        QTest::addColumn<QString>("fall");
        QTest::addColumn<QString>("grund");
        QTest::newRow("aus") << "aus" << "";
        QTest::newRow("eigenes Auto") << "fahrer" << "nur als Zuschauer";
        QTest::newRow("anderes Fenster") << "fenster" << "nicht im Vordergrund";
        QTest::newRow("Tasten aus") << "tasten" << "Einstellungen aus";
    }
    void gesperrt()
    {
        QFETCH(QString, fall);
        QFETCH(QString, grund);
        Zuschauer z;
        z.gaps[3] = 0.3;
        if (fall == "aus")
            z.schalter(false);
        if (fall == "fahrer")
            z.zuschauen = false;
        if (fall == "fenster")
            z.vorn = false;
        if (fall == "tasten")
            z.srv.applySettings({{"camkeys", false}});
        z.laeuft(40);
        QVERIFY2(z.tasten.isEmpty(), qPrintable(z.tasten.join(",")));
        QVERIFY2(z.text().contains(grund), qPrintable(z.text()));
        // Hindernis weg: dann schaltet sie
        z.vorn = z.zuschauen = true;
        z.srv.applySettings({{"camkeys", true}});
        z.schalter(true);
        z.laeuft(2);
        QCOMPARE(z.tasten, QStringList{"4"});
    }

    void wahlVonHandHatPause()
    {
        Zuschauer z;
        z.gaps[3] = 0.3;
        z.laeuft(5);
        QCOMPARE(z.tasten, QStringList{"4"});
        z.fokus = 6;                                       // jemand schaltet selbst auf P7
        z.laeuft(25);
        QCOMPARE(z.tasten, QStringList{"4"});
        QVERIFY2(z.text().contains("Wahl von Hand"), qPrintable(z.text()));
        z.laeuft(7);
        QCOMPARE(z.tasten, (QStringList{"4", "4"}));       // danach wieder von selbst
    }

    void spielSchaltetNichtUm()
    {
        Zuschauer z;
        z.greift = false;                                  // Taste verpufft
        z.gaps[3] = 0.3;
        z.laeuft(11);
        QCOMPARE(z.tasten.size(), 3);                      // dreimal versuchen, dann Ruhe
    }
};

QTEST_GUILESS_MAIN(TstAutoKamera)
#include "tst_autokamera.moc"
