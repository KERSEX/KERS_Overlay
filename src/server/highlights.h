// Highlights (ab 0.3.6): was im Rennen einen Clip wert ist - und wann er gesichert wird.
//
// Das Spiel meldet jede Ueberholung (OVTK) und jede Beruehrung (COLL) selbst, aber viel
// zu viele: Imola ueber 32 Runden 245 und 57. Deshalb zaehlt eine Ueberholung nur weit
// genug vorn und wenn sie haelt, eine Beruehrung nur mit Folgen. Hier stehen nur
// Erkennung und Takt; gesichert wird ueber OBS (KersServer::clipSichern).
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

namespace kers::server {

class RaceState;

class Highlights {
public:
    struct Regeln {
        bool ueberholen = true;
        bool kollision = true;                     // Unfaelle und Ausfaelle auf der Strecke
        bool safetyCar = true;                     // Safety Car, VSC, rote Flagge
        int bisPlatz = 5;                          // Ueberholungen nur um diese Plaetze
        double nachlauf = 8.0;                     // Sekunden vom Ereignis bis zum Sichern
    };
    struct Ereignis {
        double t = 0.0;
        int runde = 0;
        QString text;
    };
    static constexpr double ABSTAND_SEK = 20.0;    // mindestens zwischen zwei Clips
    static constexpr double HAELT_SEK = 3.0;       // so lange muss eine Ueberholung halten
    static constexpr double FOLGEN_SEK = 6.0;      // so lange zeigt sich, ob es gekracht hat

    void setRegeln(const Regeln& r) { m_regeln = r; }
    /// Mit jedem Paket, NACH RaceState::feed.
    void feed(int packetId, const QByteArray& d, const RaceState& st, double now);
    /// Clip faellig? Dann die Ereignisse darauf - sie gelten damit als gesichert.
    QList<Ereignis> faellig(double now);
    void leeren();

private:
    struct Probe { double t; double tempo; int platz; bool box; };
    struct Verdacht { bool kollision; int a; int b; double t; int runde; int platzA; int platzB; };

    void merken(double t, int runde, const QString& text);
    bool hatFolgen(const RaceState& st, const Verdacht& v, int idx) const;
    bool warInBox(int idx) const;                  // ... in den letzten Sekunden
    double tempoUm(int idx, double t) const;

    Regeln m_regeln;
    QHash<int, QList<Probe>> m_verlauf;            // je Auto die letzten Sekunden
    QList<Verdacht> m_verdacht;
    QList<Ereignis> m_offen;                       // warten auf den Nachlauf
    QHash<int, double> m_unfall;                   // Auto -> zuletzt in einen Unfall verwickelt
    double m_letzterClip = -1e12;
    QString m_sc;
};

}  // namespace kers::server
