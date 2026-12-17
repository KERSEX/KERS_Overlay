#include "discord.h"

#include "jsonfile.h"
#include "obs_link.h"

#include <QDebug>
#include <QFile>
#include <QHttpMultiPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

namespace kers::server {

Discord::Discord(const QString& datei, QObject* parent)
    : QObject(parent)
    , m_datei(datei)
{
    m_pfad = QString::fromUtf8(ObsLink::unprotect(json::readObject(datei).value("webhook").toString().toLatin1()));
}

QString Discord::setzen(const QString& adresse)
{
    const QString a = adresse.trimmed();
    if (a.isEmpty()) {
        m_pfad.clear();
        m_meldung.clear();
        QFile::remove(m_datei);
        return QString();
    }
    // Gemerkt werden nur Kennung und Schluessel; der Rechnername steht fest im Programm.
    static const QRegularExpression re(QStringLiteral("^https://(?:ptb\\.|canary\\.)?discord(?:app)?\\.com/api/(?:v\\d+/)?webhooks/(\\d{15,25}/[A-Za-z0-9_-]{40,120})/?$"));
    const auto m = re.match(a);
    if (!m.hasMatch())
        return QStringLiteral("Das ist keine Webhook-Adresse von Discord (https://discord.com/api/webhooks/…)");
    const QByteArray geheim = ObsLink::protect(m.captured(1).toUtf8());
    if (geheim.isEmpty() || !json::writeObject(m_datei, {{"webhook", QString::fromLatin1(geheim)}}))
        return QStringLiteral("Adresse nicht speicherbar");
    m_pfad = m.captured(1);
    m_meldung.clear();
    qInfo().noquote() << "[DISCORD] Webhook eingerichtet";
    return QString();
}

QString Discord::senden(const QString& id, const QJsonObject& embed, const QByteArray& png)
{
    if (m_pfad.isEmpty())
        return QStringLiteral("Kein Discord-Webhook eingerichtet");
    if (m_laeuft)
        return QStringLiteral("Sendet noch");
    auto* teile = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart text;
    text.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    text.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral("form-data; name=\"payload_json\""));
    // allowed_mentions leer: ein Fahrer namens "@everyone" ruft niemanden
    text.setBody(QJsonDocument(QJsonObject{{"embeds", QJsonArray{embed}}, {"allowed_mentions", QJsonObject{{"parse", QJsonArray()}}}})
                     .toJson(QJsonDocument::Compact));
    teile->append(text);
    if (!png.isEmpty()) {
        QHttpPart bild;
        bild.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("image/png"));
        bild.setHeader(QNetworkRequest::ContentDispositionHeader, QStringLiteral("form-data; name=\"files[0]\"; filename=\"ergebnis.png\""));
        bild.setBody(png);
        teile->append(bild);
    }
    QNetworkRequest req(QUrl(m_server + QStringLiteral("/api/webhooks/") + m_pfad + QStringLiteral("?wait=true")));
    req.setTransferTimeout(20000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    QNetworkReply* r = m_nam.post(req, teile);
    teile->setParent(r);
    m_laeuft = true;
    m_ok = false;
    m_id = id;
    m_meldung = QStringLiteral("Sendet …");
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        m_laeuft = false;
        m_ok = code == 200 || code == 204;
        m_meldung = m_ok                         ? QStringLiteral("An Discord gesendet.")
            : code == 0                          ? QStringLiteral("Discord ist nicht erreichbar.")
            : code == 401 || code == 404         ? QStringLiteral("Discord kennt diesen Webhook nicht mehr. Bitte neu anlegen.")
            : code == 429                        ? QStringLiteral("Discord bremst gerade, gleich noch einmal versuchen.")
                                                 : QStringLiteral("Discord lehnt ab (Fehler %1).").arg(code);
        if (m_ok)
            qInfo().noquote() << "[DISCORD]" << m_id << "gesendet";
        else
            qWarning().noquote() << "[DISCORD]" << m_id << "nicht gesendet:" << m_meldung;
    });
    return QString();
}

QJsonObject Discord::zustand() const
{
    return {{"eingerichtet", !m_pfad.isEmpty()}, {"laeuft", m_laeuft}, {"id", m_id}, {"meldung", m_meldung}, {"ok", m_ok}};
}

}  // namespace kers::server
