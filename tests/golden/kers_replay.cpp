// kers_replay - eine .f1rec-Aufnahme durch den C++-Server schicken und den
// Zustand in festen Abstaenden als JSON-Zeilen ausgeben.
//
//   kers_replay <aufnahme.f1rec> <ausgabe.jsonl> [--every 5] [--builtin static/tracks.json]
//   kers_replay <aufnahme.f1rec> --highlights [--bis-platz 10]   listet, was als Clip gesichert wuerde
//   kers_replay <aufnahme.f1rec> --kamera                        listet, was die automatische Kamera zeigte
//
// Die Uhr laeuft mit der Aufnahme (Startzeit + Zeitstempel des Pakets), damit
// connected / start_lights.age / race_control.t bei jedem Lauf gleich sind.
#include "auto_kamera.h"
#include "highlights.h"
#include "kers_server.h"
#include "payload.h"
#include "race_state.h"
#include "settings_store.h"
#include "tracks.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTextStream>

#include <QtZlib/zlib.h>

#include <cstring>
#include <functional>

using namespace kers::server;

namespace {

QByteArray gunzip(const QByteArray& in, bool* ok)
{
    *ok = false;
    z_stream z{};
    if (inflateInit2(&z, 15 + 32) != Z_OK)          // gzip oder zlib, automatisch erkannt
        return {};
    QByteArray out;
    char buf[1 << 16];
    z.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(in.constData()));
    z.avail_in = static_cast<uInt>(in.size());
    int rc = Z_OK;
    while (rc == Z_OK) {
        z.next_out = reinterpret_cast<Bytef*>(buf);
        z.avail_out = sizeof(buf);
        rc = inflate(&z, Z_NO_FLUSH);
        out.append(buf, static_cast<int>(sizeof(buf) - z.avail_out));
        if (rc == Z_BUF_ERROR && z.avail_in == 0)
            break;                                    // Datei endet ohne Abschluss (Absturz beim Aufnehmen)
    }
    inflateEnd(&z);
    *ok = rc == Z_STREAM_END || rc == Z_BUF_ERROR;
    return out;
}

/// Alle Pakete der Aufnahme der Reihe nach.
void pakete(const QByteArray& raw, const std::function<void(double ts, const QByteArray& pkt)>& fn)
{
    int pos = raw.indexOf('\n') + 1;
    while (pos + 12 <= raw.size()) {
        double ts;
        quint32 len;
        std::memcpy(&ts, raw.constData() + pos, 8);
        std::memcpy(&len, raw.constData() + pos + 8, 4);
        pos += 12;
        if (pos + static_cast<int>(len) > raw.size())
            break;
        fn(ts, raw.mid(pos, static_cast<int>(len)));
        pos += static_cast<int>(len);
    }
}

/// --kamera: als saesse ein Zuschauer vor dem Rennen. Die Tasten gehen nicht ins Spiel,
/// sondern stellen hier das Auto im Spielbild um (es wird in die Session-Pakete geschrieben).
int kamera(const QByteArray& raw)
{
    QTemporaryDir dir;
    KersServer srv(dir.path(), dir.filePath(QStringLiteral("keine.json")));
    kers::app::AutoKamera kam(srv);
    const double t0 = 1.8e9;
    double uhr = t0, geprueft = 0, seit = 0;
    int fokus = 0, wechsel = 0;
    bool shift = false;
    QTextStream aus(stdout);
    srv.setClock([&uhr] { return uhr; });
    srv.applySettings({{"camholdms", 10}});
    kam.setSpielVorn([] { return true; });
    srv.camKeys().setSender([&](quint16 scan, bool, bool hoch) {
        if (scan >= 0x02 && scan <= 0x0B && !hoch) {
            const int platz = scan - 0x01 + (shift ? 10 : 0);
            for (const Driver& d : srv.state().drivers())
                if (d.position == platz) {
                    aus << QStringLiteral("t %1  Runde %2  nach %3 s  -> P%4 %5\n").arg(uhr - t0, 7, 'f', 1)
                               .arg(srv.state().session().current_lap, 2).arg(uhr - seit, 5, 'f', 1).arg(platz).arg(d.name);
                    fokus = d.index;
                    seit = uhr;
                    ++wechsel;
                }
        } else if (scan < 0x02 || scan > 0x0B) {
            shift = !hoch;
        }
        return true;
    });
    HttpRequest an;
    an.method = "POST";
    an.path = QStringLiteral("/api/regie");
    an.peer = QHostAddress(QHostAddress::LocalHost);
    an.headers.insert("host", "127.0.0.1:5100");
    an.headers.insert("content-type", "application/json");
    an.body = R"({"autocam":true})";
    srv.handle(an);
    pakete(raw, [&](double ts, const QByteArray& roh) {
        QByteArray p = roh;
        uhr = t0 + ts;
        if (p.size() > 46 && p.at(6) == 1) {
            p[29 + 15] = 1;                                  // Zuschauer
            p[29 + 16] = static_cast<char>(fokus);
        }
        srv.feedPacket(p);
        if (uhr - geprueft < 0.5)
            return;
        geprueft = uhr;
        kam.pruefen();
        while (srv.camKeys().busy())
            QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
    });
    aus << wechsel << " Wechsel\n";
    return 0;
}

}  // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    const QStringList a = app.arguments();
    if (a.size() < 3) {
        QTextStream(stderr) << "kers_replay <aufnahme.f1rec> <ausgabe.jsonl> [--every 5] [--builtin tracks.json]\n";
        return 2;
    }
    double every = 5.0;
    QString builtin = QStringLiteral("static/tracks.json");
    for (int i = 3; i + 1 < a.size(); ++i) {
        if (a.at(i) == QLatin1String("--every"))
            every = a.at(++i).toDouble();
        else if (a.at(i) == QLatin1String("--builtin"))
            builtin = a.at(++i);
    }

    QFile f(a.at(1));
    if (!f.open(QIODevice::ReadOnly)) {
        QTextStream(stderr) << "nicht lesbar: " << a.at(1) << "\n";
        return 1;
    }
    bool ok = false;
    const QByteArray raw = gunzip(f.readAll(), &ok);
    if (!ok) {
        QTextStream(stderr) << "kein gzip: " << a.at(1) << "\n";
        return 1;
    }
    if (a.at(2) == QLatin1String("--kamera"))
        return kamera(raw);
    const int nl = raw.indexOf('\n');
    const QJsonObject meta = QJsonDocument::fromJson(raw.left(nl)).object();

    QTemporaryDir dir;
    SettingsStore settings(dir.path());
    TrackStore tracks(builtin, dir.filePath(QStringLiteral("tracks.json")));
    RaceState st(settings, tracks);
    const double t0 = 1.8e9;                         // feste Startzeit
    double clock = t0;
    st.setClock([&clock] { return clock; });
    const QJsonObject regie{{"chart", "none"}, {"strat", false}, {"champ", false}, {"battles", true}, {"hotlap", true}};

    const bool nurHighlights = a.at(2) == QLatin1String("--highlights");
    Highlights highlights;
    if (const int i = a.indexOf(QStringLiteral("--bis-platz")); i > 0)
        highlights.setRegeln({true, true, true, a.value(i + 1).toInt(), 8.0});
    int clips = 0;
    QFile out(a.at(2));
    if (!nurHighlights && !out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QTextStream(stderr) << "nicht schreibbar: " << a.at(2) << "\n";
        return 1;
    }
    int n = 0;
    double next = every;
    pakete(raw, [&](double ts, const QByteArray& pkt) {
        clock = t0 + ts;
        st.feed(pkt);
        ++n;
        if (nurHighlights) {
            highlights.feed(pkt.size() > 6 ? static_cast<uint8_t>(pkt.at(6)) : -1, pkt, st, clock);
            const QList<Highlights::Ereignis> clip = highlights.faellig(clock);
            clips += clip.isEmpty() ? 0 : 1;
            for (const Highlights::Ereignis& e : clip)
                QTextStream(stdout) << QStringLiteral("Clip %1  t %2  Runde %3  %4\n")
                                           .arg(clips, 3).arg(e.t - t0, 7, 'f', 1).arg(e.runde, 2).arg(e.text);
            return;
        }
        if (ts >= next) {
            QJsonObject zeile{{"t", std::round(ts * 1000.0) / 1000.0},
                              {"live", buildLivePayload(st, settings.settings(), regie)},
                              {"track", trackJson(st)},
                              {"lap_positions", lapPositionsJson(st)}};
            out.write(QJsonDocument(zeile).toJson(QJsonDocument::Compact) + '\n');
            while (next <= ts)
                next += every;
        }
    });
    QTextStream(stdout) << n << " Pakete aus " << a.at(1) << " (" << meta.value("created").toString() << ")\n";
    return 0;
}
