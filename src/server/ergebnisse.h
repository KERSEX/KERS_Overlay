// Rennergebnisse (ab 0.3.6): nach der Zielflagge eine Datei je Rennen in data\ergebnisse.
//
// Daraus entstehen das Bild (app/ergebnis_karte.h) und die WM-Punkte. In /settings unter
// WM-Stand stehen die Punkte je Fahrer zur Kontrolle und lassen sich aendern, erst ein
// Klick rechnet sie in die WM-Datei. Deren Liste "gewertet" merkt sich das Rennen - so
// zaehlt keins doppelt, auch nicht in der Live-Wertung (payload.cpp).
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace kers::server {

class RaceState;

class Ergebnisse {
public:
    explicit Ergebnisse(const QString& dataDir);

    /// Nach jedem Ergebnis-Paket (das Spiel schickt es alle paar Sekunden wieder).
    /// Rueckgabe: Kennung = Dateiname ohne Endung; leer = kein Rennen oder nichts Neues.
    QString aufnehmen(const RaceState& st, const QString& champPath);

    QStringList liste() const;                        // Kennungen, neueste zuerst
    QJsonObject lesen(const QString& id) const;       // leer = gibt es nicht
    QString bildPfad(const QString& id) const;

private:
    QString m_ordner;
    QString m_uid, m_id;                              // das Rennen, das gerade zu Ende ist
    QJsonArray m_fahrer;
};

/// Wer bekaeme wie viele Punkte: {gewertet, fahrer: [{name, team, bisher, platz, punkte}],
/// fehlt: [{name, platz, punkte}]} - "fehlt" war im Rennen, steht aber nicht in der WM-Datei.
QJsonObject wmVorschau(const QJsonObject& ergebnis, const QJsonObject& wm);

/// Nachricht fuer Discord: Titel, Strafen je Fahrer mit Grund und Runde und - sobald das Rennen
/// in der WM-Datei steckt - der WM-Stand.
QJsonObject discordEmbed(const QString& id, const QJsonObject& ergebnis, const QJsonObject& wm);

/// Punkte (Name in der WM-Datei -> Zahl) auf `wm` rechnen. Leer = erledigt, sonst der Grund;
/// dann ist `wm` unveraendert.
QString wmEintragen(QJsonObject& wm, const QString& uid, const QJsonObject& punkte);

}  // namespace kers::server
