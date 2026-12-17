// Was ein Boxenstopp auf dieser Strecke kostet - gemessen statt geschaetzt (ab 0.3.6).
//
// Jedes Auto hinterlaesst alle 50 m eine Zeitmarke. Nach einem Stopp zaehlt der Abschnitt
// von VOR m vor der Einfahrt bis NACH m hinter der Ausfahrt, also mit Bremsen und
// Beschleunigen: die Zeit des Stoppers minus den Median der anderen, die dort zuletzt
// vorbeifuhren. Die Standzeit rechnet als 2,5 s - so taugt auch ein Stopp mit neuem
// Fluegel oder Zeitstrafe. Nur unter Gruen.
//
// Imola 3.12.: 27,7 s im Median, normale Stopps 27,3 bis 27,9 (bis 0.3.5 pauschal 22).
// Ueber Rundenzeiten gemessen streuten dieselben Stopps von 25,8 bis 31.
#pragma once

#include <QHash>
#include <QList>
#include <QString>

namespace kers::server {

class PitLoss {
public:
    static constexpr double VORGABE = 22.0;      // noch kein Stopp auf dieser Strecke gemessen
    static constexpr double STAND = 2.5;         // s, ein normaler Stopp
    static constexpr int VOR = 300, NACH = 500;  // m
    static constexpr int MERKEN = 20;            // so viele Stopps je Strecke

    explicit PitLoss(const QString& datei);

    void strecke(int trackId, int laenge);
    void sessionNeu();
    /// Ein Auto aus einem Rundendaten-Paket. stand = Standzeit des laufenden Stopps, t = Session-Zeit (s).
    void feed(int idx, int runde, double dist, bool inBox, double stand, bool gruen, double t);

    double sek() const;
    int stopps() const { return static_cast<int>(m_werte.value(m_track).size()); }   // 0 = VORGABE

private:
    struct Auto {
        QList<double> marken;                    // wann zuletzt vorbei (-1 = nie)
        double t = -1, weg = 0;                  // letzte Probe, Weg seit dem Start
        bool inBox = false;
        double boxT = -1;                        // zuletzt in der Box
        double einfahrt = 0, stand = 0;
        int von = 0;                             // Marke vor der Einfahrt ...
        double vonT = -1;                        // ... und wann er dort war
        double bis = -1;                         // Weg, an dem der Stopp zaehlt; -1 = keiner offen
    };
    void messen(const Auto& a, int bis, double t);

    QString m_datei;
    QHash<int, QList<double>> m_werte;           // Strecke -> Sekunden je Stopp
    QHash<int, Auto> m_autos;
    int m_track = -1;
    int m_laenge = 0;
    double m_gelb = -1;                          // zuletzt nicht gruen
};

}  // namespace kers::server
