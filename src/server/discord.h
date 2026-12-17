// Rennergebnisse nach Discord schicken (ab 0.3.6), ueber einen Webhook des Servers.
//
// ⚠ Wer die Adresse kennt, kann in den Kanal schreiben - sie ist so gut wie ein Passwort.
// Deshalb: nur echte Discord-Adressen, per DPAPI verschluesselt gespeichert, nach aussen
// nur "eingerichtet", nie im Log. QNetworkReply::errorString() enthaelt sie - nie ausgeben.
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

namespace kers::server {

class Discord : public QObject {
    Q_OBJECT
public:
    /// datei: data\discord.json {"webhook": DPAPI + Base64}
    explicit Discord(const QString& datei, QObject* parent = nullptr);

    /// Adresse setzen, leer = entfernen. Rueckgabe leer = gespeichert, sonst der Grund.
    QString setzen(const QString& adresse);
    /// Losschicken. Rueckgabe leer = unterwegs, sonst der Grund; wie es ausging, steht in zustand().
    QString senden(const QString& id, const QJsonObject& embed, const QByteArray& png);
    /// {eingerichtet, laeuft, id: zuletzt verschicktes Rennen, meldung, ok}
    QJsonObject zustand() const;

    /// Nur fuer Tests: statt https://discord.com
    void setServer(const QString& anfang) { m_server = anfang; }

private:
    QString m_datei;
    QString m_pfad;                                // "<id>/<token>"
    QString m_server = QStringLiteral("https://discord.com");
    QString m_id, m_meldung;
    bool m_laeuft = false, m_ok = false;
    QNetworkAccessManager m_nam;
};

}  // namespace kers::server
