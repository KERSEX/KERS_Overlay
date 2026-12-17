// Twitch-Chat mitlesen (ab 0.3.6): Zuschauer blenden mit !wm und !reifen etwas ein.
//
// Anonym per IRC ueber WebSocket (justinfan...), wie der Direkt-Chat der Regie: kein
// Konto, kein Token. Gesendet werden nur Anmeldung und PONG. Chat-Text verlaesst diese
// Klasse nicht - nach aussen geht nur der Name eines bekannten Befehls.
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QWebSocket>

namespace kers::server {

class TwitchChat : public QObject {
    Q_OBJECT
public:
    /// datei: data\twitch.json {an, kanal, pause}
    explicit TwitchChat(const QString& datei, QObject* parent = nullptr);
    ~TwitchChat() override;

    void start();                                  // mit dem KERS-Server
    void stop();

    /// {an, kanal, pause, verbunden, meldung}
    QJsonObject zustand() const;
    /// {an?, kanal?, pause?} pruefen, speichern, neu verbinden. Leer = in Ordnung.
    QString setzen(const QJsonObject& patch);
    /// So viele Sekunden reagiert derselbe Befehl nicht noch einmal.
    int pause() const { return m_pause; }

    /// Bekannter Befehl in einer IRC-Zeile ("wm", "reifen"), sonst leer.
    static QString befehlAus(const QString& zeile);
    /// "https://www.twitch.tv/Name", "#name" oder "Name" -> "name"; leer = ungueltig.
    static QString kanalAus(const QString& eingabe);
    /// Nur fuer Tests: anderer Server und kuerzere Pause vor dem Neuverbinden.
    void setServer(const QUrl& url, int warteMs);

signals:
    void befehl(const QString& name);

private:
    void verbinden();
    void getrennt();
    void zeile(const QString& z);

    QString m_datei;
    QString m_kanal;
    bool m_an = false;
    int m_pause = 10;
    bool m_laeuft = false;
    bool m_drin = false;                           // Kanal betreten
    QString m_meldung;                             // woran es zuletzt lag
    QString m_grund;                               // ... von der Wache, fuer getrennt()
    QUrl m_url{QStringLiteral("wss://irc-ws.chat.twitch.tv:443")};
    QWebSocket m_ws;
    QTimer m_neu;                                  // Neuverbinden
    QTimer m_wache;                                // Kanal antwortet nicht / Leitung tot
    int m_warteMin = 2000;
    int m_warteMs = 2000;
};

}  // namespace kers::server
