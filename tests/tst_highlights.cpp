// Highlights (ab 0.3.6): welche Szene einen Clip wert ist und wann er gesichert wird.
// Gebaute Szenen; gegen echte Rennen prueft man mit kers_replay --highlights.
#include "packet_builder.h"

#include "highlights.h"
#include "race_state.h"
#include "settings_store.h"
#include "tracks.h"

#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace kers::server;
using kers::test::HDR;
using kers::test::Pkt;
namespace T = kers::test;

namespace {

struct Auto {
    int platz = 0;
    int runde = 5;
    int tempo = 250;
    bool box = false;
    int status = 2;                                   // 2 = aktiv, 3 = im Ziel, 7 = ausgeschieden
};

/// Ein Rennen mit sechs Autos, das in 0,1-s-Schritten weiterlaeuft.
struct Rennen {
    QTemporaryDir dir;
    SettingsStore settings{dir.path()};
    TrackStore tracks{dir.filePath("keins.json"), dir.filePath("tracks.json")};
    RaceState st{settings, tracks};
    Highlights hl;
    double uhr = 1000.0;
    int sc = 0;
    QList<Auto> autos{{1}, {2}, {3}, {4}, {5}, {6}};
    QList<QPair<double, QStringList>> clips;

    explicit Rennen(int typ = 15)
    {
        st.setClock([this] { return uhr; });
        session(typ);
        Pkt p(4, T::SIZE_PARTICIPANTS);
        p.u8(HDR, 6);
        for (int i = 0; i < 24; ++i) {
            const int o = HDR + 1 + i * 60;
            p.u16(o + 5, i < 6 ? i : 65535);
            if (i < 6)
                p.u8(o + 8, i + 1).str(o + 10, "F" + QByteArray::number(i));
        }
        schicken(p);
        laeuft(5);
    }
    int typ = 15;
    void session(int t)
    {
        typ = t;
        Pkt s(1, T::SIZE_SESSION_MIN);
        s.u8(HDR + 3, 20).u16(HDR + 4, 5000).u8(HDR + 6, t).i8(HDR + 7, 10).u8(HDR + 8, 13).u8(HDR + 124, sc);
        schicken(s);
    }
    void schicken(const QByteArray& p)
    {
        st.feed(p);
        hl.feed(static_cast<uint8_t>(p.at(6)), p, st, uhr);
        const QList<Highlights::Ereignis> c = hl.faellig(uhr);
        if (c.isEmpty())
            return;
        QStringList t;
        for (const auto& e : c)
            t << e.text;
        clips.append({uhr, t});
    }
    void laeuft(double sek)
    {
        for (int n = static_cast<int>(sek * 10 + 0.5); n > 0; --n) {
            uhr += 0.1;
            Pkt tel(6, T::SIZE_TELEMETRY), lap(2, T::SIZE_LAPDATA);
            for (int i = 0; i < autos.size(); ++i) {
                const Auto& a = autos.at(i);
                tel.u16(HDR + i * 59, a.tempo);
                const int o = HDR + i * 57;
                lap.f32(o + 20, 1000).u8(o + 32, a.platz).u8(o + 33, a.runde).u8(o + 34, a.box ? 1 : 0);
                lap.u8(o + 44, 4).u8(o + 45, a.status);
            }
            schicken(tel);
            schicken(lap);
        }
    }
    void ereignis(const char* code, int a, int b)
    {
        QByteArray d;
        d.append(static_cast<char>(a)).append(static_cast<char>(b));
        schicken(T::event(code, d));
    }
    void tausch(int a, int b) { std::swap(autos[a].platz, autos[b].platz); }
    QStringList alles() const
    {
        QStringList l;
        for (const auto& c : clips)
            l += c.second;
        return l;
    }
};

}  // namespace

class TstHighlights : public QObject {
    Q_OBJECT
private slots:
    void ueberholung()
    {
        Rennen r;
        const double t = r.uhr;
        r.ereignis("OVTK", 2, 1);
        r.tausch(2, 1);
        r.laeuft(7.5);
        QVERIFY(r.clips.isEmpty());                              // erst nach dem Nachlauf
        r.laeuft(1);
        QCOMPARE(r.clips.size(), 1);
        QVERIFY(qAbs(r.clips.first().first - t - 8.0) < 0.2);
        QCOMPARE(r.alles(), QStringList{QStringLiteral(u"F2 überholt F1 um P2")});
    }

    void keineUeberholung_data()
    {
        QTest::addColumn<QString>("grund");
        for (const char* g : {"gekontert", "box", "runde1", "safetycar", "sprung", "dreher", "hinten", "quali", "ziel", "aus"})
            QTest::newRow(g) << g;
    }
    void keineUeberholung()
    {
        QFETCH(QString, grund);
        Rennen r(grund == "quali" ? 5 : 15);
        int a = 2, b = 1;
        if (grund == "hinten")
            r.hl.setRegeln({true, true, true, 1, 8.0}), a = 3, b = 2;
        if (grund == "aus")
            r.hl.setRegeln({false, true, true, 5, 8.0});
        if (grund == "runde1")
            for (Auto& x : r.autos)
                x.runde = 1;
        if (grund == "safetycar")
            r.sc = 1, r.session(15);
        if (grund == "box")
            r.autos[b].box = true;
        if (grund == "dreher")
            r.autos[b].tempo = 60;
        if (grund == "ziel")
            r.autos[a].status = r.autos[b].status = 3;
        r.laeuft(1);
        r.clips.clear();
        if (grund == "sprung")
            a = 4;                                                // P5 gegen P2
        r.ereignis("OVTK", a, b);
        r.tausch(a, b);
        r.laeuft(2);
        if (grund == "gekontert")
            r.tausch(a, b);
        r.laeuft(30);
        QVERIFY2(r.alles().filter(QStringLiteral(u"überholt")).isEmpty(), qPrintable(r.alles().join(", ")));
    }

    void hinUndHerNurEinmal()
    {
        Rennen r;
        for (int i = 0; i < 3; ++i) {
            r.ereignis("OVTK", i % 2 ? 1 : 2, i % 2 ? 2 : 1);
            r.tausch(1, 2);
            r.laeuft(1);
        }
        r.laeuft(20);
        QCOMPARE(r.alles(), QStringList{QStringLiteral(u"F2 überholt F1 um P2")});
    }

    void unfall()
    {
        Rennen r;
        r.ereignis("COLL", 3, 4);                                 // nur eine Beruehrung
        r.laeuft(30);
        QVERIFY(r.clips.isEmpty());
        r.ereignis("COLL", 3, 4);
        r.laeuft(1);
        r.autos[4].tempo = 10;                                    // steht
        r.laeuft(1);
        r.ereignis("COLL", 4, 3);                                 // derselbe Unfall
        r.ereignis("RTMT", 4, 0);                                 // ... und der Ausfall dazu
        r.autos[4].status = 7;
        r.laeuft(30);
        QCOMPARE(r.alles(), QStringList{QStringLiteral("Unfall: F3 und F4")});
    }

    void ausfallUndBox()
    {
        Rennen r;
        r.autos[5].box = true;
        r.laeuft(1);
        r.ereignis("RTMT", 5, 0);                                 // in der Box aufgegeben: kein Clip
        r.laeuft(30);
        QVERIFY(r.clips.isEmpty());
        r.ereignis("RTMT", 2, 0);
        r.laeuft(10);
        QCOMPARE(r.alles(), QStringList{QStringLiteral("Ausfall: F2")});
    }

    void safetyCarUndAbstand()
    {
        Rennen r;
        const double t = r.uhr;
        r.sc = 1;
        r.session(15);
        r.laeuft(9);
        QCOMPARE(r.alles(), QStringList{"Safety Car"});
        r.ereignis("RDFL", 0, 0);                                 // 9 s spaeter: wartet, bis 20 s um sind
        r.laeuft(15);
        QCOMPARE(r.clips.size(), 1);
        r.laeuft(5);
        QCOMPARE(r.clips.size(), 2);
        QVERIFY(r.clips.last().first - r.clips.first().first >= Highlights::ABSTAND_SEK - 0.01);
        QCOMPARE(r.clips.last().second, QStringList{"Rote Flagge"});
        QVERIFY(r.clips.first().first - t >= 8.0);
        // Neue Session: nichts Altes mehr
        r.ereignis("RDFL", 0, 0);
        r.schicken(T::event("SSTA"));
        r.laeuft(40);
        QCOMPARE(r.clips.size(), 2);
    }
};

QTEST_GUILESS_MAIN(TstHighlights)
#include "tst_highlights.moc"
