// Stresstest fuer den Paket-Parser (ab 0.3.6): UDP-Bytes kommen aus dem Netz und landen
// direkt in RaceState::feed. Gueltige Pakete eines Rennens, zufaellig verfaelscht,
// abgeschnitten, verlaengert, mit NaN/unendlich und in wilder Reihenfolge - danach werden
// alle Payloads gebaut. Feste Startwerte: ein Absturz laesst sich nachstellen.
// Laenger laufen lassen: set KERS_FUZZ_RUNDEN=200000
#include "packet_builder.h"

#include "constants.h"
#include "ergebnisse.h"
#include "highlights.h"
#include "jsonfile.h"
#include "payload.h"
#include "race_state.h"
#include "settings_store.h"
#include "tracks.h"
#include "twitch_chat.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QTest>

using namespace kers::server;
using kers::test::HDR;
using kers::test::Pkt;
namespace T = kers::test;

namespace {

/// Einmal alles, was ein Rennen schickt - Werte plausibel, damit die Verfaelschung tief kommt.
QList<QByteArray> rennen(uint64_t uid)
{
    QList<QByteArray> l;
    const int b = HDR;
    Pkt s(1, HDR + 897, uid);
    s.u8(b, 1).u8(b + 1, 30).u8(b + 2, 22).u8(b + 3, 44).u16(b + 4, 7004).u8(b + 6, 15).i8(b + 7, 10);
    s.u8(b + 8, 13).u16(b + 9, 1800).u8(b + 18, 4);
    for (int i = 0; i < 4; ++i)
        s.f32(b + 19 + i * 5, i * 0.25f);
    s.u8(b + 126, 3).u8(b + 703, 4).u8(b + 704, 13).u8(b + 705, 15).u8(b + 706, 8).u8(b + 707, 16);
    l << s;
    Pkt t(4, T::SIZE_PARTICIPANTS, uid);
    t.u8(HDR, 22);
    for (int i = 0; i < 24; ++i) {
        const int o = HDR + 1 + i * 60;
        if (i < 22)
            t.u16(o + 5, i / 2 == 10 ? 486 : i / 2).u8(o + 8, i + 1).str(o + 10, "Fahrer " + QByteArray::number(i));
        else
            t.u16(o + 5, 65535);
    }
    l << t;
    Pkt p(2, T::SIZE_LAPDATA, uid);
    for (int i = 0; i < 22; ++i) {
        const int o = HDR + i * 57;
        p.u32(o, 90000 + i * 100).u32(o + 4, 30000).f32(o + 20, 1000.f + i * 20).u8(o + 32, i + 1).u8(o + 33, 3);
        p.u8(o + 34, i == 5 ? 1 : 0).u8(o + 36, i % 3).u8(o + 43, i + 1).u8(o + 44, 4).u8(o + 45, 2);
    }
    l << p;
    Pkt m(0, T::SIZE_MOTION, uid);
    for (int i = 0; i < 22; ++i)
        m.f32(HDR + i * 54, i * 20.f).f32(HDR + i * 54 + 8, i * 5.f);
    l << m;
    for (const auto& [id, gr] : {std::pair{6, T::SIZE_TELEMETRY}, std::pair{7, T::SIZE_STATUS}, std::pair{8, T::SIZE_FINAL},
                                 std::pair{10, T::SIZE_DAMAGE}, std::pair{11, T::SIZE_HISTORY},
                                 std::pair{15, T::SIZE_LAPPOS}, std::pair{16, T::SIZE_TELEM2}})
        l << QByteArray(Pkt(id, gr, uid));
    for (const char* e : {"SSTA", "SEND", "FTLP", "RTMT", "CHQF", "RCWN", "PENA", "STLG", "LGOT", "DTSV", "SGSV",
                          "RDFL", "OVTK", "SCAR", "COLL", "XXXX"})
        l << QByteArray(T::event(e, {}, uid));
    return l;
}

/// Rundendaten eines laufenden Rennens: alle fahren 70 m/s, zwei stehen jede Runde 20 s in der
/// Box - sonst kaeme die Messung des Boxenverlusts hier nie dran.
QByteArray unterwegs(uint64_t uid, int schritt)
{
    Pkt p(2, T::SIZE_LAPDATA, uid);
    p.f32(15, schritt * 0.5f);
    for (int i = 0; i < 22; ++i) {
        const bool stopper = i == 5 || i == 9;
        const double weg = stopper ? (schritt / 240) * 7004.0 + std::min((schritt % 240) * 35.0, 7003.0) : 3000 + schritt * 35.0 - i * 60;
        const double d = std::fmod(weg, 7004.0);
        const int o = HDR + i * 57;
        p.f32(o + 20, static_cast<float>(d)).u8(o + 32, i + 1).u8(o + 33, static_cast<int>(weg / 7004) + 1);
        p.u8(o + 34, stopper && (d > 6800 || d < 300) ? 1 : 0).u8(o + 44, 4).u8(o + 45, 2).u16(o + 49, 2500);
    }
    return p;
}

QByteArray zufall(int n, QRandomGenerator& z)
{
    QByteArray r(n, Qt::Uninitialized);
    for (char& c : r)
        c = static_cast<char>(z.bounded(256));
    return r;
}

QByteArray verfaelschen(QByteArray d, QRandomGenerator& z)
{
    switch (z.bounded(6)) {
    case 0: return d.left(z.bounded(int(d.size()) + 1));                    // abgeschnitten
    case 1: return zufall(z.bounded(2001), z);                              // reiner Muell
    case 2:                                                                  // ein paar Bytes
        for (int k = z.bounded(64); k >= 0; --k)
            d[z.bounded(int(d.size()))] = static_cast<char>(z.bounded(256));
        break;
    case 3: {                                                                // Grenzwerte als float/int
        static constexpr quint32 w[] = {0x7FC00000, 0x7F800000, 0xFF800000, 0x7F7FFFFF, 0xFFFFFFFF, 0x80000000, 0};
        for (int k = 0; k < 20 && d.size() > 4; ++k)
            std::memcpy(d.data() + z.bounded(int(d.size()) - 3), &w[z.bounded(7)], 4);
        break;
    }
    case 4: d = d.left(HDR) + zufall(int(d.size()) - HDR, z); break;         // Kopf echt, Rumpf nicht
    default: d.append(zufall(z.bounded(500), z)); break;                     // verlaengert
    }
    if (z.bounded(20) == 0 && d.size() > 27)
        d[27] = static_cast<char>(z.bounded(256));                           // eigenes Auto: irgendeins
    return d;
}

}  // namespace

class TstFuzz : public QObject {
    Q_OBJECT
private:
    static void allePayloads(RaceState& st, const QString& champ)
    {
        for (const QJsonObject& o : {buildLivePayload(st, {}, {}), trackJson(st), tracksJson(st), lapPositionsJson(st),
                                     calculateChampionship(st, champ), st.einmessenStatus()}) {
            const QByteArray j = QJsonDocument(o).toJson(QJsonDocument::Compact);
            QVERIFY2(!QJsonDocument::fromJson(j).isNull(), "Payload ist kein gueltiges JSON");
        }
    }

private slots:
    void verfaelschtePakete()
    {
        const int runden = std::max(3000, qEnvironmentVariableIntValue("KERS_FUZZ_RUNDEN"));
        int stopps = 0;
        for (const quint32 saat : {1u, 2u, 3u, 4u}) {
            QTemporaryDir dir;
            QFile champ(dir.filePath("championship.json"));
            QVERIFY(champ.open(QIODevice::WriteOnly));
            champ.write(R"({"title": "T", "drivers": [{"name": "A", "in_game_name": "Fahrer 1", "base_points": 10},
                            {"name": "B", "in_game_name": "Fahrer 2", "base_points": 5}]})");
            champ.close();
            SettingsStore settings(dir.path());
            TrackStore tracks(dir.filePath("keins.json"), dir.filePath("tracks.json"));
            RaceState st(settings, tracks);
            double uhr = 1000.0;
            st.setClock([&uhr] { return uhr; });
            Highlights hl;
            Ergebnisse erg(dir.path());

            QRandomGenerator z(saat);
            uint64_t uid = 42;
            QList<QByteArray> echt = rennen(uid);
            for (const QByteArray& p : std::as_const(echt))
                st.feed(p);                                    // erst ein normales Rennen
            for (int i = 0; i < runden; ++i) {
                uhr += 0.02;
                // Dazwischen ein ruhiges Stueck (gut drei Runden): nach dem Muell muss alles wieder laufen
                const bool ruhe = i % 1500 >= 800;
                if (!ruhe && z.bounded(500) == 0)
                    echt = rennen(++uid);                      // neue Session
                if (i % 1500 == 800)
                    for (const QByteArray& g : {echt.at(0), echt.at(1)})   // Session und Teilnehmer wieder gueltig
                        st.feed(g);
                const QByteArray p = ruhe || z.bounded(3) ? unterwegs(uid, i) : echt.at(z.bounded(int(echt.size())));
                const QByteArray d = ruhe || z.bounded(3) == 0 ? p : verfaelschen(p, z);
                const int art = st.feed(d);
                hl.feed(art, d, st, uhr);
                hl.faellig(uhr);
                if (art == 8)
                    erg.aufnehmen(st, champ.fileName());
                if (z.bounded(300) == 0)
                    st.einmessen(QStringList{"links", "rechts", "box", "abbrechen"}.at(z.bounded(4)));
                if (i % 50 == 0)
                    allePayloads(st, champ.fileName());
            }
            allePayloads(st, champ.fileName());
            stopps += st.boxenverlust().stopps();
            // Was in den Dateien landete, muss sich auch weiterverarbeiten lassen
            for (const QString& id : erg.liste()) {
                QJsonObject wm = kers::json::readObject(champ.fileName());
                const QJsonObject e = erg.lesen(id), v = wmVorschau(e, wm);
                QVERIFY(!e.isEmpty() && v.value("fahrer").toArray().size() == 2);
                wmEintragen(wm, e.value("uid").toString(), {{"A", 3}});
                QVERIFY(discordEmbed(id, e, wm).value("description").toString().size() <= 4096);
            }
        }
        QVERIFY2(stopps >= 16, qPrintable(QString::number(stopps)));   // 4 Laeufe x 2 ruhige Stuecke x 2 Autos
    }

    // Chat-Zeilen schreiben fremde Leute: nur die beiden Befehle duerfen herauskommen.
    void verfaelschteChatzeilen()
    {
        QRandomGenerator z(7);
        const QByteArray echt = "@badges=;color= :anna!anna@anna.tmi.twitch.tv PRIVMSG #kers :!reifen";
        for (int i = 0; i < 20000; ++i) {
            const QString s = QString::fromUtf8(z.bounded(4) == 0 ? zufall(z.bounded(600), z) : verfaelschen(echt, z));
            const QString b = TwitchChat::befehlAus(s);
            QVERIFY(b.isEmpty() || b == QLatin1String("wm") || b == QLatin1String("reifen"));
            const QString k = TwitchChat::kanalAus(s);
            QVERIFY(k.isEmpty() || (k.size() >= 3 && k.size() <= 25));
        }
    }
};

QTEST_GUILESS_MAIN(TstFuzz)
#include "tst_fuzz.moc"
