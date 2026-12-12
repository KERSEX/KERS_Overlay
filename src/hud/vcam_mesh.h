// VirtualCam: die Netze, prozedural gebaut (keine Modelldateien, keine Lizenzen).
//
// Koordinaten wie im Spiel: rechtshaendig, y oben, Meter. Das Auto schaut nach
// +z - mit heading = atan2(vorwaerts.x, vorwaerts.z) um y gedreht zeigt es also
// in Fahrtrichtung.
#pragma once

#include "vcam_item.h"

#include <QVector2D>
#include <QVector3D>

#include <memory>

namespace kers::hud {

/// Quader in ein Netz haengen. teamfarbe = true: Instanzfarbe statt `farbe`.
void vcAddBox(VcMesh& m, QVector3D mitte, QVector3D groesse, QColor farbe, bool teamfarbe);

/// Ein F1-Auto nach den 2026er Regeln (glatte Koerper + Fluegel, ~5,3 m lang, 1,9 m breit).
std::shared_ptr<const VcMesh> vcCarMesh();

/// Eine Kurve der Kontur: Punkte von..bis (im Kreis, bis kann vor von liegen), Scheitel.
struct VcKurve {
    int von = 0, bis = 0, scheitel = 0;
    bool links = false;     // Linkskurve: innen ist links
};

/// Ein gemessener Randpunkt (Strecke einmessen, ab 0.3.6): Weltlage und Rundenanteil.
struct VcRandPt {
    float x = 0, z = 0;
    double frac = -1;
};

/// Wie weit die Streckenraender je Konturpunkt seitlich liegen: x = zur Seite von links(),
/// y = zur anderen Seite (Meter, positiv = nach aussen). Aus den zwei gemessenen Raendern,
/// ueber den Rundenanteil zugeordnet und leicht geglaettet. Ohne Messung - oder wo sie nicht
/// passt - je halbe `breite`.
QList<QVector2D> vcRandAbstaende(const QList<QVector3D>& kontur, const QList<double>& frac,
                                 const QList<VcRandPt>& randA, const QList<VcRandPt>& randB, float breite = 12.f);

/// Strecke aus einer geschlossenen Kontur (Mittellinie mit Hoehe): Asphaltband,
/// helle Randlinien, rot-weisse Randsteine in den Kurven, Start/Ziel-Strich bei
/// `startIdx`, die Boxengasse (offener Weg mit Hoehe, leer = keine) und eine
/// Bodenflaeche darunter. `raender` (je Konturpunkt, aus vcRandAbstaende) legt das Band
/// zwischen die gemessenen Raender, sonst `breite` um die Kontur.
std::shared_ptr<const VcMesh> vcStreckenNetz(const QList<QVector3D>& kontur, int startIdx,
                                             const QList<VcKurve>& kurven = {},
                                             const QList<QVector3D>& boxengasse = {}, float breite = 12.f,
                                             const QList<QVector2D>& raender = {});

}  // namespace kers::hud
