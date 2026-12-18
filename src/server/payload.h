// Der Live-Payload (/api/live, /api/stream) und die Nebendaten fuer die Routen.
// Portierung von build_live_payload, calculate_championship, api_track, api_tracks,
// api_lap_positions aus main.py.
#pragma once

#include "race_state.h"

#include <QJsonObject>
#include <QMap>

namespace kers::server {

/// Kompletter Live-Zustand fuers Overlay.
QJsonObject buildLivePayload(const RaceState& st, const QJsonObject& settings, const QJsonObject& regie);

/// WM-Stand aus championship.json plus Live-Hochrechnung. Ab 0.3.1 mit Team-WM
/// ("teams") und eigener Punkteliste ("points_system" in der Datei).
QJsonObject calculateChampionship(const RaceState& st, const QString& champPath);

/// Welcher Name aus dem Spiel gehoert zu einem Fahrer der WM-Datei? Erst in_game_name, dann
/// name, dann Teilstring. Leer = keiner davon.
QString wmName(const QJsonObject& fahrer, const QStringList& namen);

/// "points_system" einer WM-Datei lesen: Position -> Punkte. Leer = Standard.
QMap<int, double> pointsSystem(const QJsonObject& cfg);

/// /api/track - die gelernte Kontur samt Lernfortschritt.
QJsonObject trackJson(RaceState& st);

/// /api/tracks - alle bekannten Strecken, unter "fehlt" die uebrigen des Spiels.
QJsonObject tracksJson(const RaceState& st);

/// /api/lap_positions
QJsonObject lapPositionsJson(const RaceState& st);

}  // namespace kers::server
