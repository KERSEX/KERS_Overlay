#include "kers_server.h"

#include "constants.h"
#include "jsonfile.h"
#include "packets.h"
#include "payload.h"
#include "pyconv.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QDir>
#include <QFile>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QDebug>

#include <algorithm>
#include <cmath>
#include <utility>

namespace kers::server {

namespace {

double wallSec()
{
    return QDateTime::currentMSecsSinceEpoch() / 1000.0;
}

/// Ganze Zahl 1..65535, sonst 0.
int portAus(const QJsonValue& v)
{
    const double d = v.toDouble(-1);
    return (v.isDouble() && d == std::floor(d) && d >= 1 && d <= 65535) ? static_cast<int>(d) : 0;
}

/// Weiterleitungen aus JSON lesen: Doppelte fallen weg. Leer = in Ordnung.
QString weiterAus(const QJsonValue& v, QList<UdpZiel>& aus)
{
    if (!v.isArray())
        return QStringLiteral("weiter muss eine Liste sein");
    aus.clear();
    for (const QJsonValue& e : v.toArray()) {
        const QJsonObject z = e.toObject();
        const int port = portAus(z.value(QLatin1String("port")));
        if (!port)
            return QStringLiteral("Weiterleitung: Port von 1 bis 65535");
        const UdpZiel ziel{z.value(QLatin1String("netz")).toBool(), static_cast<quint16>(port)};
        if (std::none_of(aus.cbegin(), aus.cend(), [&](const UdpZiel& x) { return x.netz == ziel.netz && x.port == ziel.port; }))
            aus.append(ziel);
    }
    if (aus.size() > UDP_WEITER_MAX)
        return QStringLiteral("Höchstens %1 Weiterleitungen").arg(UDP_WEITER_MAX);
    return QString();
}

QString udpDatei(const QString& dataDir)
{
    return QDir(dataDir).filePath(QStringLiteral("udp.json"));
}

QJsonObject regieStart()
{
    return {{"chart", "none"}, {"strat", false}, {"champ", false}, {"battles", true}, {"hotlap", true},
            // VirtualCam (ab 0.3.3): Bild-im-Bild aus, Kamera Auto, Ziel Auto-Regie
            {"vcam", false}, {"vcam_kamera", "auto"}, {"vcam_ziel", -1},
            // Automatische Kamera (ab 0.3.6): nach jedem Start aus - sie drueckt Tasten im Spiel
            {"autocam", false},
            // Nameplate: ab dem Start an wie Battles und Hotlap - "dauerhaft" galt bis 0.3.4 nur bis zum
            // naechsten Neustart (Fabian 04.12.). Zu sehen erst mit Zeilen; die Regie blendet sie aus.
            {"nameplate", true}};
}

}  // namespace

KersServer::KersServer(const QString& dataDir, const QString& builtinTracks, QObject* parent)
    : QObject(parent)
    , m_dataDir(dataDir)
    , m_clock(&wallSec)
    , m_settings(dataDir)
    , m_access(QDir(dataDir).filePath(QStringLiteral("access.json")))
    , m_tracks(builtinTracks, QDir(dataDir).filePath(QStringLiteral("tracks.json")))
    , m_regie(regieStart())
    , m_recorder(QDir(dataDir).filePath(QStringLiteral("recordings")))
    , m_http([this](const HttpRequest& r) { return handle(r); })
    , m_sse([this] { return livePayload(); }, [this] { return m_state->lastPacketTime(); }, [this] { return now(); })
    , m_obs(QDir(dataDir).filePath(QStringLiteral("obs.json")))
    , m_twitch(QDir(dataDir).filePath(QStringLiteral("twitch.json")))
    , m_ergebnisse(dataDir)
    , m_discord(QDir(dataDir).filePath(QStringLiteral("discord.json")))
{
    m_state = std::make_unique<RaceState>(m_settings, m_tracks);
    m_state->setClock(m_clock);
    connect(&m_udp, &QUdpSocket::readyRead, this, &KersServer::onUdp);
    // Empfangs-Port und Weiterleitungen; eine kaputte Datei faellt auf die Vorgabe zurueck
    const QJsonObject udp = json::readObject(udpDatei(m_dataDir));
    if (const int p = portAus(udp.value(QLatin1String("port"))))
        m_udpWunsch = static_cast<quint16>(p);
    QList<UdpZiel> weiter;
    if (udp.contains(QLatin1String("weiter")) && weiterAus(udp.value(QLatin1String("weiter")), weiter).isEmpty())
        m_weiter = weiter;
    m_sekunde.setInterval(1000);
    connect(&m_sekunde, &QTimer::timeout, this, [this] {
        m_proSek = static_cast<int>(m_pakete - m_paketeVorher);
        m_paketeVorher = m_pakete;
    });
    // Gesperrt oder entfernt: offene Live-Stroeme sofort kappen, nicht erst beim
    // naechsten Neuverbinden.
    connect(&m_access, &AccessGuard::accessRevoked, this,
            [this](const QString& ip, const QString& id) {
                m_sse.closeMatching(ip, id);
                m_obsChannel.closeMatching(ip, id);
            });
    // OBS-Zustand an alle offenen Regie-Seiten
    connect(&m_obs, &ObsLink::stateChanged, this,
            [this] { m_obsChannel.send(QJsonDocument(obsZustand()).toJson(QJsonDocument::Compact)); });
    connect(&m_obs, &ObsLink::ausgabeLaeuftAn, this, [this] {
        if (m_settings.settings().value("hl").toBool() && m_settings.settings().value("hl_puffer").toBool())
            m_obs.pufferStarten();
    });
    // Auch von Hand oder per OBS-Tastenkuerzel gesicherte Clips landen in der Liste.
    connect(&m_obs, &ObsLink::clipGespeichert, this, [this](const QString& pfad) {
        m_clipFrist.stop();
        clipNotieren(m_clipOffen.isEmpty() ? QStringLiteral("Runde %1  von Hand gesichert").arg(m_state->session().current_lap)
                                           : std::exchange(m_clipOffen, QString()),
                     pfad, QString());
    });
    m_clipFrist.setSingleShot(true);
    m_clipFrist.setInterval(10000);
    connect(&m_clipFrist, &QTimer::timeout, this,
            [this] { clipNotieren(std::exchange(m_clipOffen, QString()), QString(), QStringLiteral("OBS hat nichts gespeichert")); });
    connect(this, &KersServer::settingsChanged, this, &KersServer::highlightRegeln);
    highlightRegeln();
    connect(&m_twitch, &TwitchChat::befehl, this, &KersServer::chatBefehl);
}

KersServer::~KersServer()
{
    stop();
}

void KersServer::setClock(std::function<double()> clock)
{
    m_clock = std::move(clock);
    m_state->setClock(m_clock);
}

void KersServer::neuerZustand()
{
    // Wie ein Neustart von main.py: frischer Rennzustand, Settings und Strecken bleiben.
    m_state = std::make_unique<RaceState>(m_settings, m_tracks);
    m_state->setClock(m_clock);
    m_regie = regieStart();
    m_chatBis = 0.0;
    m_highlights.leeren();
}

bool KersServer::start(quint16 httpPort, quint16 udpPort, const QHostAddress& bind)
{
    if (m_running)
        return true;
    m_error.clear();
    neuerZustand();
    if (!m_http.listen(bind, httpPort)) {
        m_error = QStringLiteral("HTTP-Port %1 belegt oder gesperrt: %2").arg(httpPort).arg(m_http.errorString());
        qWarning().noquote() << "[HTTP]" << m_error;
        return false;
    }
    m_bind = bind;
    if (!udpBinden(udpPort, &m_error)) {
        qWarning().noquote() << "[UDP]" << m_error;
        m_http.close();
        return false;
    }
    m_httpPort = m_http.port();
    m_running = true;
    m_sekunde.start();
    m_obs.start();
    m_twitch.start();
    qInfo().noquote() << QStringLiteral("[HTTP] Server laeuft auf Port %1").arg(m_httpPort);
    qInfo().noquote() << QStringLiteral("[UDP] Listening on :%1 (F1 26 / Format 2026)").arg(m_udpPort);
    emit runningChanged(true);
    return true;
}

void KersServer::stop()
{
    if (!m_running)
        return;
    m_sse.closeAll();
    m_obsChannel.closeAll();
    m_obs.stop();
    m_twitch.stop();
    m_http.close();
    m_udp.close();
    m_sekunde.stop();
    m_proSek = 0;
    if (m_recorder.active())
        m_recorder.stop();
    m_running = false;
    qInfo() << "[HTTP] Server gestoppt";
    emit runningChanged(false);
}

bool KersServer::udpBinden(quint16 port, QString* fehler)
{
    m_udp.close();
    // ⚠ DontShareAddress (= SO_EXCLUSIVEADDRUSE): nur EINE Quelle auf dem UDP-Port.
    // Mit SO_REUSEADDR (wie main.py) koennten sich zwei Server denselben Port teilen,
    // und Windows verteilt die Pakete dann unberechenbar auf beide. Wer die Daten
    // ausserdem braucht, bekommt sie per Weiterleitung (weiterleiten()).
    if (!m_udp.bind(m_bind, port, QAbstractSocket::DontShareAddress)) {
        if (fehler)
            *fehler = QStringLiteral("UDP-Port %1 belegt: %2").arg(port).arg(m_udp.errorString());
        return false;
    }
    // Grosser Empfangspuffer: haengt die Oberflaeche kurz, gehen keine Pakete verloren
    m_udp.setSocketOption(QAbstractSocket::ReceiveBufferSizeSocketOption, 1 << 20);
    m_udpPort = m_udp.localPort();
    return true;
}

void KersServer::onUdp()
{
    while (m_udp.hasPendingDatagrams()) {
        const QNetworkDatagram dg = m_udp.receiveDatagram(8192);
        if (!dg.isValid())
            continue;
        ++m_pakete;
        if (!m_weiter.isEmpty())
            weiterleiten(dg);
        feedPacket(dg.data());
    }
}

void KersServer::weiterleiten(const QNetworkDatagram& dg)
{
    // Kommt es von einem Port, an den wir selbst weiterleiten (ein zweites KERS, das
    // zurueckschickt), nicht noch einmal raus - sonst kreisen die Pakete. Das Spiel
    // sendet von einem zufaelligen hohen Port und ist davon nicht betroffen.
    for (const UdpZiel& z : std::as_const(m_weiter))
        if (dg.senderPort() == z.port)
            return;
    // Roh und vor dem Auswerten: die anderen Programme bekommen genau, was das Spiel schickte.
    const QByteArray roh = dg.data();
    for (const UdpZiel& z : std::as_const(m_weiter)) {
        if (!z.netz) {
            m_udp.writeDatagram(roh, QHostAddress::LocalHost, z.port);
            continue;
        }
        for (const QHostAddress& b : broadcasts())
            m_udp.writeDatagram(roh, b, z.port);
    }
}

const QList<QHostAddress>& KersServer::broadcasts()
{
    // NUR das Heimnetz: das Netz, ueber das dieser PC ins Internet geht. Nicht jedes Netz mit
    // Broadcast - bei Fabian haengt Radmin VPN daneben, und dort gingen die ~3 MBit/s
    // Telemetrie an alle Teilnehmer (und auf diesem PC kam jedes Paket je Netz einmal an).
    const double jetzt = wallSec();
    if (m_bcastStand >= 0 && jetzt - m_bcastStand < 30)
        return m_bcast;
    m_bcastStand = jetzt;
    const QList<QHostAddress> vorher = m_bcast;
    m_bcast.clear();
    // UDP-"Verbinden" schickt nichts, Windows waehlt nur die Route und damit die eigene Adresse.
    QUdpSocket weg;
    weg.connectToHost(QHostAddress(QStringLiteral("1.1.1.1")), 53);
    const QHostAddress eigene = weg.localAddress();
    for (const QNetworkInterface& n : QNetworkInterface::allInterfaces())
        for (const QNetworkAddressEntry& e : n.addressEntries())
            if (!eigene.isNull() && e.ip() == eigene && !e.broadcast().isNull())
                m_bcast.append(e.broadcast());
    // Kein Weg ins Internet (Netz nur mit Switch): dann der allgemeine Broadcast
    if (m_bcast.isEmpty())
        m_bcast.append(QHostAddress(QHostAddress::Broadcast));
    if (m_bcast != vorher)
        qInfo().noquote() << "[UDP] Netzwerk = " + m_bcast.first().toString();
    return m_bcast;
}

QJsonObject KersServer::udpZustand() const
{
    QJsonArray weiter;
    for (const UdpZiel& z : m_weiter)
        weiter.append(QJsonObject{{"netz", z.netz}, {"port", z.port}});
    return {{"port", m_running ? m_udpPort : m_udpWunsch}, {"laeuft", m_running}, {"pro_sek", m_proSek},
            {"weiter", weiter}, {"max", UDP_WEITER_MAX}};
}

QString KersServer::udpSetzen(const QJsonObject& patch, bool* belegt)
{
    const quint16 jetzt = m_running ? m_udpPort : m_udpWunsch;
    quint16 port = jetzt;
    if (patch.contains(QLatin1String("port"))) {
        const int p = portAus(patch.value(QLatin1String("port")));
        if (!p)
            return QStringLiteral("Port muss eine ganze Zahl von 1 bis 65535 sein");
        port = static_cast<quint16>(p);
    }
    QList<UdpZiel> weiter = m_weiter;
    if (patch.contains(QLatin1String("weiter"))) {
        const QString fehler = weiterAus(patch.value(QLatin1String("weiter")), weiter);
        if (!fehler.isEmpty())
            return fehler;
    }
    for (const UdpZiel& z : std::as_const(weiter))
        if (z.port == port)
            return QStringLiteral("Port %1 ist der Empfang von KERS - dorthin kann nichts weitergeleitet werden").arg(port);
    if (m_running && port != jetzt) {
        QString fehler;
        if (!udpBinden(port, &fehler)) {
            udpBinden(jetzt, nullptr);       // zurueck auf den alten
            if (belegt)
                *belegt = true;
            return fehler;
        }
        qInfo().noquote() << QStringLiteral("[UDP] Empfang jetzt auf Port %1").arg(m_udpPort);
    }
    // Ein Port von --udp-port bleibt fuer diesen Lauf; gespeichert wird nur, was jemand einstellt.
    if (patch.contains(QLatin1String("port")))
        m_udpWunsch = port;
    if (patch.contains(QLatin1String("weiter")))
        m_weiter = weiter;
    udpSpeichern();
    QStringList ziele;
    for (const UdpZiel& z : std::as_const(m_weiter))
        ziele.append(QStringLiteral("%1:%2").arg(z.netz ? QStringLiteral("Netzwerk") : QStringLiteral("PC")).arg(z.port));
    qInfo().noquote() << "[UDP] Weiterleitung:" << (ziele.isEmpty() ? QStringLiteral("aus") : ziele.join(QStringLiteral(", ")));
    return QString();
}

void KersServer::udpSpeichern() const
{
    QJsonArray weiter;
    for (const UdpZiel& z : m_weiter)
        weiter.append(QJsonObject{{"netz", z.netz}, {"port", z.port}});
    if (!json::writeObject(udpDatei(m_dataDir), QJsonObject{{"port", m_udpWunsch}, {"weiter", weiter}}))
        qWarning() << "[UDP] udp.json nicht schreibbar";
}

void KersServer::feedPacket(const QByteArray& data)
{
    const PacketHeader h = parseHeader(data);
    if (!h.ok)
        return;
    m_recorder.record(h.packetId, data, now());
    m_state->feed(data);
    if (m_settings.settings().value("hl").toBool()) {
        m_highlights.feed(h.packetId, data, *m_state, now());
        if (const QList<Highlights::Ereignis> clip = m_highlights.faellig(now()); !clip.isEmpty())
            clipSichern(clip);
    }
    if (h.packetId == 8)
        if (const QString id = m_ergebnisse.aufnehmen(*m_state, m_settings.champPath()); !id.isEmpty())
            emit ergebnisDa(id);
    emit packetReceived();
}

QJsonObject KersServer::livePayload()
{
    QJsonObject p = buildLivePayload(*m_state, m_settings.settings(), regie());
    p["udp_port"] = m_udpPort;   // fuer "Warte auf Telemetrie ... Port N" in HUD und Browser
    return p;
}

void KersServer::highlightRegeln()
{
    const QJsonObject& s = m_settings.settings();
    m_highlights.setRegeln({s.value("hl_ueberholen").toBool(), s.value("hl_unfall").toBool(), s.value("hl_sc").toBool(),
                            s.value("hl_bis").toInt(), s.value("hl_nachlauf").toDouble()});
}

void KersServer::clipSichern(const QList<Highlights::Ereignis>& clip)
{
    QStringList texte;
    for (const Highlights::Ereignis& e : clip)
        if (!texte.contains(e.text))
            texte << e.text;
    if (texte.size() > 4)
        texte = texte.mid(0, 3) << QStringLiteral("und %1 weitere").arg(texte.size() - 3);
    const QString text = QStringLiteral("Runde %1  %2").arg(clip.first().runde).arg(texte.join(QStringLiteral(" · ")));
    const QString fehler = m_obs.clipSichern();
    if (!fehler.isEmpty())
        return clipNotieren(text, QString(), fehler);
    m_clipOffen = text;
    m_clipFrist.start();
}

void KersServer::clipNotieren(const QString& text, const QString& datei, const QString& fehler)
{
    const QDateTime jetzt = QDateTime::currentDateTime();
    const SessionInfo& s = m_state->session();
    const QString kopf = QStringLiteral("== %1 · %2 · %3 ==").arg(s.track_name, s.type_name, jetzt.toString(QStringLiteral("dd.MM.yyyy")));
    const QString marke = m_obs.zeitmarke(m_settings.settings().value("hl_nachlauf").toInt());
    const QString ende = datei.isEmpty() ? QStringLiteral("(kein Clip: %1)").arg(fehler) : datei;
    QFile f(QDir(m_dataDir).filePath(QStringLiteral("highlights.txt")));
    if (f.open(QIODevice::WriteOnly | QIODevice::Append)) {
        QString zeilen;
        if (kopf != m_clipKopf)
            zeilen += (f.size() ? QStringLiteral("\r\n") : QString()) + kopf + QStringLiteral("\r\n");
        m_clipKopf = kopf;
        zeilen += QStringList{jetzt.toString(QStringLiteral("HH:mm:ss")), text, marke, ende}.join(QStringLiteral("  ")) + QStringLiteral("\r\n");
        f.write(zeilen.toUtf8());
    } else {
        qWarning().noquote() << "[HIGHLIGHT] highlights.txt nicht schreibbar";
    }
    qInfo().noquote() << "[HIGHLIGHT]" << text << "-" << ende;
    m_clips.prepend(QJsonObject{{"zeit", jetzt.toString(QStringLiteral("HH:mm"))}, {"text", text}, {"datei", datei}, {"fehler", fehler}});
    while (m_clips.size() > 8)
        m_clips.removeLast();
    m_obsChannel.send(QJsonDocument(obsZustand()).toJson(QJsonDocument::Compact));
}

QJsonObject KersServer::obsZustand() const
{
    QJsonObject o = m_obs.state();
    o["highlights"] = QJsonObject{{"an", m_settings.settings().value("hl").toBool()}, {"clips", m_clips}};
    return o;
}

QJsonObject KersServer::regie() const
{
    QJsonObject r = m_regie;
    if (r.value(QLatin1String("autocam")).toBool())
        r["autocam_text"] = m_autokamText;
    if (now() < m_chatBis) {
        if (m_chatWas == QLatin1String("wm"))
            r["champ"] = true;
        else
            r["chart"] = QStringLiteral("reifen");
    }
    return r;
}

void KersServer::chatBefehl(const QString& name)
{
    const bool wm = name == QLatin1String("wm");
    if (wm ? m_regie.value(QLatin1String("champ")).toBool()
           : m_regie.value(QLatin1String("chart")).toString() != QLatin1String("none"))
        return;
    const double t = now();
    if (m_chatZuletzt.contains(name) && t - m_chatZuletzt.value(name) < m_twitch.pause())
        return;
    m_chatZuletzt[name] = t;
    m_chatWas = name;
    m_chatBis = t + CHAT_ANZEIGE_SEK;
    emit settingsChanged();
}

QJsonObject KersServer::trackJson()
{
    return server::trackJson(*m_state);
}

QJsonObject KersServer::lapPositions() const
{
    return lapPositionsJson(*m_state);
}

QJsonObject KersServer::championship() const
{
    return calculateChampionship(*m_state, m_settings.champPath());
}

QJsonObject KersServer::status() const
{
    return {{"connected", m_state->connected()}, {"driver_count", m_state->drivers().size()}};
}

QJsonObject KersServer::applySettings(const QJsonObject& patch)
{
    const bool ausrichtung = m_settings.apply(patch);
    // Drehung oder Spiegelung verstellt? Dann gehoert das zur LAUFENDEN Strecke.
    const SessionInfo& s = m_state->session();
    if (ausrichtung && s.has_track_id) {
        const QJsonObject& st = m_settings.settings();
        const int rot = static_cast<int>(py::toInt(st.value("maprot")).value_or(0));
        m_tracks.ausrichtungMerken(s.track_id, rot, py::truthy(st.value("mapflip")));
    }
    emit settingsChanged();
    return m_settings.settings();
}

void KersServer::relearn()
{
    // ⚠ Die GESPEICHERTE muss mit weg, sonst laedt sie sich beim naechsten
    // Streckenwechsel sofort wieder und der Knopf tut scheinbar nichts.
    const SessionInfo& s = m_state->session();
    if (s.has_track_id)
        m_tracks.loeschen(s.track_id);
    m_state->learner().neuLernen();
}

}  // namespace kers::server
