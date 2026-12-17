// Ergebnis-Karte (ab 0.3.6): das Rennergebnis als Bild, z. B. fuer Discord.
//
// Farben und Schriften kommen aus dem Design des HUD, Titel und Logo aus dem Tower-Kopf.
#pragma once

#include <QImage>
#include <QJsonObject>
#include <QString>

namespace kers::hud {
class Theme;
}
namespace kers::server {
class KersServer;
}

namespace kers::app {

/// `ergebnis` = Inhalt einer Datei aus data\ergebnisse (server/ergebnisse.h).
QImage ergebnisKarte(const QJsonObject& ergebnis, const hud::Theme& theme, const QString& titel, const QString& datum,
                     const QImage& logo);

/// Ab jetzt nach jedem Rennen das Bild neben die Ergebnis-Datei legen.
void ergebnisKartenAnlegen(server::KersServer& server);

}  // namespace kers::app
