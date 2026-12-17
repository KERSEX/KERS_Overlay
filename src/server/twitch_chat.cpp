#include "twitch_chat.h"

#include "jsonfile.h"

#include <QDebug>
#include <QHash>
#include <QRandomGenerator>
#include <QRegularExpression>

#include <algorithm>

namespace kers::server {

namespace {

constexpr int WARTE_MAX_MS = 60000;
constexpr int JOIN_MS = 15000;            // so lange darf das Betreten des Kanals dauern
constexpr int STILLE_MS = 6 * 60000;      // Twitch schickt rund alle 5 min ein PING - danach ist die Leitung tot
constexpr int PAUSE_MAX = 600;

}  // namespace

TwitchChat::TwitchChat(const QString& datei, QObject* parent)
    : QObject(parent)
    , m_datei(datei)
{
    const QJsonObject o = json::readObject(m_datei);
    m_an = o.value(QLatin1String("an")).toBool();
    m_kanal = kanalAus(o.value(QLatin1String("kanal")).toString());
    m_pause = std::clamp(o.value(QLatin1String("pause")).toInt(m_pause), 0, PAUSE_MAX);

    m_ws.setMaxAllowedIncomingMessageSize(1 << 18);
    m_neu.setSingleShot(true);
    connect(&m_neu, &QTimer::timeout, this, &TwitchChat::verbinden);
    m_wache.setSingleShot(true);
    connect(&m_wache, &QTimer::timeout, this, [this] {
        m_grund = m_drin ? QStringLiteral("Twitch antwortet nicht mehr")
                         : QStringLiteral("Kanal #%1 antwortet nicht – stimmt der Name?").arg(m_kanal);
        m_ws.abort();                              // weiter in getrennt()
    });
    connect(&m_ws, &QWebSocket::connected, this, [this] {
        m_ws.sendTextMessage(QStringLiteral("CAP REQ :twitch.tv/commands"));     // ROOMSTATE, RECONNECT
        m_ws.sendTextMessage(QStringLiteral("NICK justinfan%1").arg(10000 + QRandomGenerator::global()->bounded(80000)));
        m_ws.sendTextMessage(QStringLiteral("JOIN #") + m_kanal);
        m_wache.start(JOIN_MS);
    });
    // Auch "gar nicht erst verbunden" endet hier - disconnected kaeme dann nicht (wie in ObsLink).
    connect(&m_ws, &QWebSocket::stateChanged, this, [this](QAbstractSocket::SocketState st) {
        if (st == QAbstractSocket::UnconnectedState)
            getrennt();
    });
    connect(&m_ws, &QWebSocket::textMessageReceived, this, [this](const QString& text) {
        for (const QString& z : text.split(QLatin1String("\r\n"), Qt::SkipEmptyParts))
            zeile(z);
    });
}

TwitchChat::~TwitchChat()
{
    m_laeuft = false;
    m_ws.disconnect(this);
    m_ws.abort();
}

void TwitchChat::setServer(const QUrl& url, int warteMs)
{
    m_url = url;
    m_warteMin = m_warteMs = warteMs;
}

void TwitchChat::start()
{
    m_laeuft = true;
    m_warteMs = m_warteMin;
    m_neu.start(0);
}

void TwitchChat::stop()
{
    m_laeuft = false;
    m_neu.stop();
    m_wache.stop();
    m_ws.abort();
    m_drin = false;
}

void TwitchChat::verbinden()
{
    if (!m_laeuft || !m_an || m_kanal.isEmpty() || m_ws.state() != QAbstractSocket::UnconnectedState)
        return;
    m_ws.open(m_url);
}

void TwitchChat::getrennt()
{
    m_wache.stop();
    if (m_drin) {
        qInfo().noquote() << "[TWITCH] getrennt";
        m_warteMs = m_warteMin;
    }
    m_drin = false;
    if (!m_laeuft || !m_an || m_kanal.isEmpty())
        return;
    m_meldung = m_grund.isEmpty() ? QStringLiteral("Twitch nicht erreichbar") : m_grund;
    m_grund.clear();
    if (!m_neu.isActive())
        m_neu.start(m_warteMs);
    m_warteMs = std::min(m_warteMs * 2, WARTE_MAX_MS);
}

void TwitchChat::zeile(const QString& z)
{
    if (z.startsWith(QLatin1String("PING"))) {
        m_ws.sendTextMessage(QStringLiteral("PONG") + z.mid(4));
    } else if (const QString b = befehlAus(z); !b.isEmpty()) {
        emit befehl(b);
    } else if (z.section(QLatin1Char(' '), 1, 1) == QLatin1String("ROOMSTATE") && !m_drin) {
        m_drin = true;
        m_meldung.clear();
        qInfo().noquote() << "[TWITCH] liest" << (QLatin1Char('#') + m_kanal) << "mit";
    } else if (z.section(QLatin1Char(' '), 1, 1) == QLatin1String("RECONNECT")) {
        m_neu.start(0);                            // Twitch wartet den Server: sofort neu statt nach der Pause
        m_ws.abort();
        return;
    }
    m_wache.start(m_drin ? STILLE_MS : JOIN_MS);
}

QString TwitchChat::befehlAus(const QString& zeile)
{
    static const QRegularExpression re(QStringLiteral("^(?:@\\S+ )?:\\S+ PRIVMSG #\\w+ :(.*)$"));
    static const QHash<QString, QString> befehle{{QStringLiteral("!wm"), QStringLiteral("wm")},
                                                 {QStringLiteral("!reifen"), QStringLiteral("reifen")}};
    QString t = re.match(zeile).captured(1);
    // Chat-Programme haengen unsichtbare Zeichen an, damit Twitch eine Wiederholung annimmt.
    while (!t.isEmpty() && (t.back().unicode() <= 0x20 || t.back().unicode() > 0x7E))
        t.chop(1);
    return befehle.value(t.toLower());
}

QString TwitchChat::kanalAus(const QString& eingabe)
{
    static const QRegularExpression re(
        QStringLiteral("^(?:(?:https?://)?(?:www\\.|m\\.)?twitch\\.tv/|[#@])?([a-z0-9_]{3,25})(?:[/?].*)?$"),
        QRegularExpression::CaseInsensitiveOption);
    return re.match(eingabe.trimmed()).captured(1).toLower();
}

QJsonObject TwitchChat::zustand() const
{
    QString m = m_meldung;
    if (!m_an)
        m = QStringLiteral("aus");
    else if (m_kanal.isEmpty())
        m = QStringLiteral("Kanal fehlt");
    else if (m_drin)
        m = QStringLiteral("liest #%1 mit").arg(m_kanal);
    else if (m.isEmpty())
        m = QStringLiteral("verbinde mit #%1 …").arg(m_kanal);
    return {{"an", m_an}, {"kanal", m_kanal}, {"pause", m_pause}, {"verbunden", m_drin}, {"meldung", m}};
}

QString TwitchChat::setzen(const QJsonObject& patch)
{
    QString kanal = m_kanal;
    if (patch.contains(QLatin1String("kanal"))) {
        const QString roh = patch.value(QLatin1String("kanal")).toString().trimmed();
        kanal = kanalAus(roh);
        if (kanal.isEmpty() && !roh.isEmpty())
            return QStringLiteral("Kein Twitch-Kanal: Name oder Adresse wie twitch.tv/name eintragen");
    }
    const bool an = patch.value(QLatin1String("an")).toBool(m_an);
    const bool neu = kanal != m_kanal || an != m_an;
    m_kanal = kanal;
    m_an = an;
    m_pause = std::clamp(patch.value(QLatin1String("pause")).toInt(m_pause), 0, PAUSE_MAX);
    if (!json::writeObject(m_datei, QJsonObject{{"an", m_an}, {"kanal", m_kanal}, {"pause", m_pause}}))
        qWarning() << "[TWITCH] twitch.json nicht schreibbar";
    if (neu && m_laeuft) {
        stop();
        m_meldung.clear();
        start();
    }
    return QString();
}

}  // namespace kers::server
