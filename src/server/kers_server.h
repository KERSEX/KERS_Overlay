// Der Server als Ganzes - Ersatz fuer main.py.
//
//   UDP (QUdpSocket) -> Recorder -> RaceState          (Pakete, Zustand)
//                    -> Weiterleitung an andere Programme (data\udp.json, ab 0.3.5)
//   HttpServer -> Routen (routes.cpp)                    (Seiten, API)
//   SseHub                                               (/api/stream)
//
// Laeuft im Prozess des HUD (ab M3) oder allein mit --server. Alles im Haupt-
// Thread; nach aussen nur Signale und Direktzugriffe, damit das HUD den Zustand
// ohne Umweg ueber HTTP bekommt.
#pragma once

#include "access_guard.h"
#include "cam_keys.h"
#include "constants.h"
#include "discord.h"
#include "ergebnisse.h"
#include "highlights.h"
#include "http_server.h"
#include "obs_link.h"
#include "race_state.h"
#include "recorder.h"
#include "settings_store.h"
#include "sse_hub.h"
#include "tracks.h"
#include "twitch_chat.h"

#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUdpSocket>

#include <functional>
#include <memory>
#include <optional>

class QNetworkDatagram;

namespace kers::server {

/// Eine Weiterleitung der Spieldaten (ab 0.3.5): an 127.0.0.1 oder ins ganze Netz (Broadcast).
struct UdpZiel {
    bool netz = false;
    quint16 port = 0;
};

class KersServer : public QObject {
    Q_OBJECT
public:
    /// dataDir: data\ neben der EXE (Settings, Presets, Layouts, tracks.json, WM, recordings\)
    /// builtinTracks: eingebaute Konturen (":/static/tracks.json")
    explicit KersServer(const QString& dataDir, const QString& builtinTracks = QStringLiteral(":/static/tracks.json"),
                        QObject* parent = nullptr);
    ~KersServer() override;

    /// HTTP und UDP oeffnen. false = ein Port ist belegt (errorString sagt welcher).
    bool start(quint16 httpPort, quint16 udpPort, const QHostAddress& bind = QHostAddress::AnyIPv4);
    void stop();
    bool isRunning() const { return m_running; }
    QString errorString() const { return m_error; }
    quint16 httpPort() const { return m_httpPort; }
    quint16 udpPort() const { return m_udpPort; }

    // ── UDP-Empfang und Weiterleitung (ab 0.3.5, data\udp.json, /api/udp) ──
    /// Der gespeicherte Empfangs-Port - gilt beim Start, solange --udp-port nichts anderes sagt.
    quint16 udpPortGespeichert() const { return m_udpWunsch; }
    /// {port, laeuft, pro_sek, weiter: [{netz, port}], max}
    QJsonObject udpZustand() const;
    /// {port?, weiter?} pruefen, Port im Betrieb umziehen, speichern. Leer = in Ordnung;
    /// `belegt` = der neue Port war besetzt (der alte gilt weiter).
    QString udpSetzen(const QJsonObject& patch, bool* belegt = nullptr);

    /// Wanduhr (Sekunden) - fuer Tests austauschbar.
    void setClock(std::function<double()> clock);
    double now() const { return m_clock(); }

    // ── Direktzugriffe (In-Process-HUD, Tests) ───────────────────────────────
    QJsonObject livePayload();
    QJsonObject trackJson();
    QJsonObject lapPositions() const;
    QJsonObject championship() const;
    QJsonObject status() const;
    QJsonObject settings() const { return m_settings.settings(); }
    /// Wie POST /api/settings: pruefen, uebernehmen, Streckenausrichtung merken.
    QJsonObject applySettings(const QJsonObject& patch);
    /// Schalter der Regie - samt dem, was ein Zuschauer gerade per Chat eingeblendet hat.
    QJsonObject regie() const;

    /// Ein Datagramm einarbeiten - genau der Weg der UDP-Pakete (inkl. Recorder).
    void feedPacket(const QByteArray& data);
    /// Eine HTTP-Anfrage beantworten (routes.cpp).
    HttpResponse handle(const HttpRequest& req);

    RaceState& state() { return *m_state; }
    SettingsStore& settingsStore() { return m_settings; }
    TrackStore& trackStore() { return m_tracks; }
    CamKeys& camKeys() { return m_cam; }
    /// Im Spiel auf diesen Platz schalten - dieselben Regeln fuer den Tipp in der Regie und
    /// die Automatik. Leer = gedrueckt; `folge` = welche Tasten, `status` = passender HTTP-Code.
    QString kameraAuf(int pos, QStringList* folge = nullptr, int* halten = nullptr, int* status = nullptr);
    /// Was die automatische Kamera gerade tut (app/auto_kamera.h) - steht in der Regie.
    void setAutokamText(const QString& text) { m_autokamText = text; }
    /// Zugriffsschutz fuer fremde Geraete (Code, Geraeteliste, Sperren).
    AccessGuard& access() { return m_access; }
    /// OBS-Steuerung (obs-websocket), ab 0.3.1.
    ObsLink& obs() { return m_obs; }
    /// Befehle aus dem Twitch-Chat, ab 0.3.6.
    TwitchChat& twitch() { return m_twitch; }
    const Ergebnisse& ergebnisse() const { return m_ergebnisse; }
    Discord& discord() { return m_discord; }
    static constexpr double CHAT_ANZEIGE_SEK = 15.0;
    int streamClients() const { return m_sse.clientCount(); }

signals:
    void runningChanged(bool running);
    /// Ein Rennen ist zu Ende und liegt in data\ergebnisse (das Bild dazu: app/ergebnis_karte.h).
    void ergebnisDa(const QString& id);
    /// Nach jedem eingearbeiteten UDP-Paket (fuer den Takt des HUD).
    void packetReceived();
    /// Settings oder Regie wurden geaendert (HTTP oder direkt).
    void settingsChanged();

private:
    void onUdp();
    void neuerZustand();
    /// UDP-Socket auf `port` (neu) binden; false + `fehler`, wenn er belegt ist.
    bool udpBinden(quint16 port, QString* fehler);
    void weiterleiten(const QNetworkDatagram& dg);
    /// Broadcast-Adressen aller Netzwerke dieses PCs (alle 30 s neu gelesen).
    const QList<QHostAddress>& broadcasts();
    void udpSpeichern() const;

    // Routen-Helfer (routes.cpp)
    /// Vor allen Routen: gesperrt? fremd ohne Code? fremde Webseite (CSRF)?
    std::optional<HttpResponse> wache(const HttpRequest& req, const AccessGuard::Result& zugang) const;
    HttpResponse route(const HttpRequest& req, const AccessGuard::Result& zugang);
    HttpResponse apiLogin(const HttpRequest& req);
    HttpResponse loginPage() const;
    HttpResponse page(const QString& templateName) const;
    HttpResponse partsIndex() const;
    HttpResponse staticFile(const HttpRequest& req, const QString& rel) const;
    HttpResponse apiCam(const HttpRequest& req);
    HttpResponse apiTracks(const HttpRequest& req);
    HttpResponse apiPresets(const HttpRequest& req);
    HttpResponse apiLayouts(const HttpRequest& req);
    HttpResponse apiChampPoints(const HttpRequest& req);
    HttpResponse apiErgebnis(const HttpRequest& req);
    HttpResponse apiDiscord(const HttpRequest& req, const AccessGuard::Result& zugang);
    HttpResponse apiObs(const HttpRequest& req, const AccessGuard::Result& zugang);
    HttpResponse apiDesigns(const HttpRequest& req, const AccessGuard::Result& zugang);
    /// Farben des aktiven Designs als CSS-Variablen (haengt an /static/css/core.css).
    QByteArray designCss() const;
    QJsonObject apiVersion() const;
    void relearn();
    /// !wm / !reifen: 15 s einblenden. Was die Regie selbst zeigt, hat Vorrang.
    void chatBefehl(const QString& name);
    // ── Highlights (ab 0.3.6) ──
    void highlightRegeln();
    void clipSichern(const QList<Highlights::Ereignis>& clip);
    /// Eine Zeile in data\highlights.txt: was, wo im Video, welche Datei (oder warum keine).
    void clipNotieren(const QString& text, const QString& datei, const QString& fehler);
    /// ObsLink::state() plus {highlights: {an, clips}} fuer Regie und Einstellungen.
    QJsonObject obsZustand() const;

    QString m_dataDir;
    std::function<double()> m_clock;
    SettingsStore m_settings;
    AccessGuard m_access;
    TrackStore m_tracks;
    std::unique_ptr<RaceState> m_state;
    QJsonObject m_regie;
    Recorder m_recorder;
    CamKeys m_cam;
    HttpServer m_http;
    SseHub m_sse;
    ObsLink m_obs;
    EventChannel m_obsChannel;
    TwitchChat m_twitch;
    Ergebnisse m_ergebnisse;
    Discord m_discord;
    QString m_autokamText;
    QString m_chatWas;                       // "wm" | "reifen"
    double m_chatBis = 0.0;
    QHash<QString, double> m_chatZuletzt;    // Befehl -> zuletzt angenommen
    Highlights m_highlights;
    QString m_clipOffen;                     // Text zum Clip, dessen Pfad OBS noch meldet
    QTimer m_clipFrist;
    QJsonArray m_clips;                      // die letzten fuer die Regie
    QString m_clipKopf;
    QUdpSocket m_udp;
    bool m_running = false;
    QString m_error;
    quint16 m_httpPort = 0;
    quint16 m_udpPort = 0;
    QHostAddress m_bind;
    quint16 m_udpWunsch = UDP_PORT_DEFAULT; // gespeichert in data\udp.json
    QList<UdpZiel> m_weiter;
    QList<QHostAddress> m_bcast;
    double m_bcastStand = -1.0;
    quint64 m_pakete = 0;                    // empfangene Datagramme
    quint64 m_paketeVorher = 0;
    int m_proSek = 0;
    QTimer m_sekunde;
};

}  // namespace kers::server
