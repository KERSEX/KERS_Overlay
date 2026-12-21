// Ruckelt das HUD, steht der Grund im Log (Fabian 21.12.: "game lief gut aber das Overlay
// halt nicht" - ohne laufendes Spiel nicht nachzustellen).
//
// Zaehlt je 10 s die Luecken zwischen zwei Bildern und ordnet sie zu: Windows/Grafikkarte
// (KERS wartet darauf, zeichnen oder zeigen zu duerfen), KERS (rechnet zu lange oder bekommt
// keine Rechenzeit) oder das Spiel (keine Daten). Passt nichts davon, gab es nur nichts Neues
// zu zeichnen - das zaehlt nicht. Ruhige 10 s ergeben keine Zeile.
#pragma once

#include <QMutex>
#include <QString>

namespace kers::hud {

class BildTakt {
public:
    static constexpr double LUECKE_MS = 25;      // darunter merkt man nichts
    static constexpr double RUHE_MS = 400;       // darueber stand das Bild (Menue, Pause)
    static constexpr int AB_LUECKEN = 5;
    static constexpr double FENSTER_MS = 10000;

    /// HUD-Thread, alle paar ms: kommt der Ruf spaet, war der Thread blockiert.
    void puls(double ms);
    /// HUD-Thread: neue Daten vom Spiel.
    void daten(double ms);
    /// Zeichen-Thread, in dieser Reihenfolge je Bild:
    void beginn(double ms);         // Bild angefordert
    void darf(double ms);           // die Karte hat es angenommen
    void gezeichnet(double ms);     // fertig gezeichnet
    QString gezeigt(double ms);     // abgegeben - alle 10 s die Zeile fuers Log, sonst leer

private:
    QMutex m_schloss;
    double m_letzterPuls = -1, m_letzteDaten = -1, m_pulsPause = 0, m_datenPause = 0;    // Pausen seit dem letzten Bild
    double m_beginn = 0, m_darf = 0, m_gezeichnet = 0, m_letztesBild = -1;
    double m_seit = -1, m_laengste = 0;
    int m_bilder = 0, m_karte = 0, m_kers = 0, m_spiel = 0;
};

}  // namespace kers::hud
