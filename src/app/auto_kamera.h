// Automatische Kamera (ab 0.3.6): als Zuschauer waehlt KERS die Kamera im Spiel selbst.
//
// Welche Szene die spannendste ist, entscheidet dieselbe Auto-Regie wie beim
// Bild-im-Bild (VcDirector, hier ohne die Regel "nie das Spielbild"); gedrueckt wird
// ueber dieselben Kamera-Tasten wie aus der Regie. An und aus in der Regie, nach
// jedem Start aus.
//
// ⚠ Die Tasten gehen an das Fenster, das gerade vorne ist. Wer selbst tippt, weiss
// das - eine Automatik schriebe sonst Ziffern in den Chat. Deshalb drueckt sie nur,
// wenn das Spiel (F1_*.exe) vorne ist. Und nie mit eigenem Auto.
#pragma once

#include "derive.h"
#include "models.h"
#include "vcam.h"

#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>

namespace kers::server {
class KersServer;
}

namespace kers::app {

class AutoKamera : public QObject {
    Q_OBJECT
public:
    static constexpr double SZENE_SEK = 12.0;      // mindestens so lange auf einem Auto
    static constexpr double HAND_SEK = 30.0;       // Pause, wenn jemand selbst umschaltet
    static constexpr double GREIFT_SEK = 2.0;      // so lange braucht das Spiel zum Umschalten

    explicit AutoKamera(server::KersServer& server, QObject* parent = nullptr);

    /// Einmal nachsehen und notfalls umschalten - laeuft alle 0,5 s.
    void pruefen();
    /// Fuer Tests: statt des Fensters, das in Windows vorne ist.
    void setSpielVorn(std::function<bool()> f) { m_spielVorn = std::move(f); }
    /// Liegt das Spiel (F1_*.exe) im Vordergrund?
    static bool spielVorn();

private:
    void melden(const QString& text);

    server::KersServer& m_server;
    std::function<bool()> m_spielVorn = &AutoKamera::spielVorn;
    QTimer m_takt;
    hud::Config m_cfg;
    hud::SharedState m_shared{m_cfg};
    hud::VcDirector m_regie;
    bool m_an = false;
    int m_fokus = 255;                             // Auto im Spielbild, 255 = keins
    int m_ziel = -1;                               // Auto, auf das zuletzt geschaltet wurde
    int m_versuche = 0;
    double m_gedrueckt = -1e12;
    double m_handBis = -1e12;
};

}  // namespace kers::app
