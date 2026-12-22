// VirtualCam (ab 0.3.3): die Steuerung hinter dem Bild-im-Bild.
//
// Je Payload kommen Fahrer, Fokus und Regie herein (update) - als Probe mit ihrer
// Zeit nach der Uhr des Spiels (session.motion_t). tick() laeuft im Bildtakt des
// Fensters (FrameAnimation in VirtualCam.qml, vcam_fps begrenzt nach oben), spielt
// die Proben leicht verzoegert ab und rechnet ZWISCHEN zwei Proben - so fahren die
// Autos gleichmaessig statt im Paket-Takt zu ruckeln. Dazu Kamera und Bild
// (VcFrame) fuer den Renderer - geteilt von HUD- und OBS-Fenster.
//
// Auto-Regie: Motive nach Wichtigkeit (Platz, Abstand, ob der Abstand schrumpft),
// Kamera nach Lage (vor und in der Kurve die TV-Kamera dort, auf der Geraden Heli
// & Co.) und Wiederholungen von Ueberholmanoevern, Unfaellen und Ausfaellen auf der
// Strecke. Immer nur, was das Spielbild nicht zeigt (Fabians harte Regel).
//
// Koordinaten wie im Spiel: rechtshaendig, y oben, Meter (an 13 echten
// Streckenkonturen geprueft - nichts wird gespiegelt).
#pragma once

#include "derive.h"
#include "kers_prop.h"
#include "vcam_item.h"
#include "vcam_mesh.h"

#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QRectF>
#include <QSet>
#include <QObject>
#include <QVariantList>
#include <QVector3D>

#include <optional>

namespace kers::hud {

class Trackmap;

/// Ein Auto aus Sicht der Regie.
struct VcCar {
    int idx = -1;
    int pos = 0;
    QString name;
    QVector3D p;            // Weltposition
    double lapDist = 0;     // m in der Runde
    double gapAhead = 0;    // s zum Vordermann
    bool inPit = false;
    bool hotlap = false;    // Quali: auf schneller Runde
    bool imZiel = false;    // hat die Zielflagge gesehen - faehrt nur noch aus, kaempft nicht mehr
};

/// Was gezeigt wird.
struct VcMotiv {
    enum Art { Keins, Fahrer, Fuehrender, Kampf, Ueberholen, Box, Hotlap };   // Keins = Bild aus
    Art art = Keins;
    QList<int> autos;       // Fahrer-Indizes, vorn zuerst
    int fuerPlatz = 0;      // Kampf/Ueberholen: um welchen Platz
    /// Dieselben Autos in anderer Reihenfolge sind dasselbe Motiv (Kampf nach einem Platztausch).
    bool operator==(const VcMotiv& o) const
    {
        if (art != o.art || autos.size() != o.autos.size())
            return false;
        for (int a : autos)
            if (!o.autos.contains(a))
                return false;
        return true;
    }
    bool operator!=(const VcMotiv& o) const { return !(*this == o); }
};

/// Die Auto-Regie - reine Logik mit Uhr von aussen, damit testbar.
///
/// HARTE REGEL (Fabian): nie ein Auto zeigen, das die Spielkamera sehen kann.
/// Das Spiel sendet seine Kamera nicht - "sichtbar" heisst deshalb: das
/// Fokus-Auto selbst und alles in einer Zone darum (vor und hinter ihm auf der
/// Strecke getrennt, dazu Luftlinie). Die Zone haengt an der Kamera, die im Stream
/// laeuft (Einstellung vcam_spielkamera). "ignorieren" schaltet die Regel ab
/// (Fabian 28.11.: das Bild-im-Bild soll auch alles zeigen koennen).
class VcDirector {
public:
    static constexpr double HALT_MIN_MS = 8000;
    static constexpr double HALT_MAX_MS = 25000;
    static constexpr double UEBERHOL_MS = 6000;
    static constexpr double KAMPF_S = 1.0;
    static constexpr double WECHSEL_PUNKTE = 8;     // so viel spannender muss ein neues Motiv sein
    static constexpr int START_AB_PLATZ = 10;       // Runde 1: Kamera ins Feld ab hier (Streamer ist vorn)

    double sichtVorM = 120.0;        // vor dem Fokus-Auto auf der Strecke
    double sichtHintenM = 120.0;     // dahinter
    double sichtLuftM = 60.0;        // Luftlinie (Strecke liegt nebeneinander)
    double freiFaktor = 4.0 / 3.0;   // einmal gesperrt: erst ein Drittel weiter wieder frei
    bool kaempfe = true;             // Kampf/Ueberholen erlaubt (kein SC/VSC/rote Flagge)
    bool start = false;              // Runde 1 im Rennen: nur das Feld ab START_AB_PLATZ (wenn dort einer frei ist)
    bool sperren = true;             // false = "ignorieren": nichts gilt als im Spielbild

    /// Zone fuer die Kamera im Spiel: "tv" (Vorgabe: rundum), "verfolger" (kaum nach
    /// hinten), "onboard" (nur nach vorn und Spiegel), "ignorieren" (keine Zone).
    void setSpielkamera(const QString& art);

    /// focus = Index des Autos der Spielkamera (-1 = keins). nowMs = Uhr.
    VcMotiv waehle(const QList<VcCar>& autos, int focus, bool quali, double streckeM, double nowMs);
    bool sichtbar(const VcCar& c, const VcCar* fokus, double streckeM, bool warGesperrt = false) const;
    double seit() const { return m_seit; }
    void reset();

    /// Was beim letzten waehle() als "im Spielbild" galt.
    const QSet<int>& gesperrt() const { return m_gesperrt; }
    struct Manoever {
        int vorn, hinten, platz;     // vorn = wer vorbeigegangen ist
        double t;
    };
    /// Ueberholmanoever, die das letzte waehle() neu erkannt hat (fuer Wiederholungen).
    const QList<Manoever>& frisch() const { return m_frisch; }

private:
    void merkeUeberholen(const QList<VcCar>& autos, double nowMs, double streckeM);
    void merkeAbstaende(const QList<VcCar>& autos, double nowMs);
    bool rueckt(int idx, double gapJetzt, int pos, double nowMs) const;
    QList<QPair<double, VcMotiv>> kandidaten(const QList<VcCar>& autos, const QSet<int>& gesperrt, bool quali,
                                             double streckeM, double nowMs) const;
    bool gueltig(const VcMotiv& m, const QList<VcCar>& autos, const QSet<int>& gesperrt, bool quali,
                 double nowMs) const;

    VcMotiv m_motiv;
    double m_seit = 0;
    QHash<int, int> m_platz;
    QList<Manoever> m_manoever;
    QList<Manoever> m_frisch;
    QSet<int> m_gesperrt;
    struct GapProbe {
        double t, gap;
        int pos;
    };
    QHash<int, QList<GapProbe>> m_gaps;
};

/// Ein Stand eines Autos: Zeit (s, Server-Uhr), Ort, Fahrtrichtung, Rundenmeter (-1 = unbekannt), Tempo (km/h).
struct VcProbe {
    double t = 0;
    QVector3D p;
    double kurs = 0;
    double dist = -1;
    double v = 0;
};

/// Stand zur Zeit t zwischen zwei Proben (aufsteigend). Hinter der letzten hoechstens
/// 0,1 s weiter, Spruenge > 60 m (Rueckblende, Box) ohne Gleiten, Rundenmeter ueber Start/Ziel.
VcProbe vcProbeBei(const QList<VcProbe>& proben, double t, double streckeM);

/// Rundenmeter, dem man trauen kann. Meist lap_distance - aber in Runde 1 klemmt das
/// Spiel sie ab der Ziellinie auf die Streckenlaenge, bis an der Startlinie Runde 2
/// beginnt (Spa: ~400 m lang). Dort und bei negativen Werten zaehlt die Lage: der
/// naechste Konturpunkt (Rundenanteil aus `fracs`). Ohne Kontur: auf 0..Laenge begrenzt.
double vcRundenMeter(double lapDist, const QVector3D& p, double streckeM, const QList<QVector3D>& kontur,
                     const QList<double>& fracs);

/// Welches Motiv-Auto die Kamera traegt (Index, vorn zuerst): im Kampf der Zweite - der
/// Angreifer des Vordersten (P1-P3: P2, P2 gegen P3: P3; Fabian 29.11.) -, sonst das
/// erste (beim Ueberholen der Ueberholende). Ins Bild kommen seine direkten Nachbarn.
int vcFokus(VcMotiv::Art art, int anzahl);

/// An welchem Motiv-Auto (Index, vorn zuerst) Onboard bzw. Heck haengen: Onboard am Fokus,
/// wenn vor ihm einer faehrt, sonst am Auto dahinter (hat den Fokus vor sich); Heck am
/// Fokus, wenn hinter ihm einer faehrt, sonst am Auto davor (schaut auf ihn zurueck).
int vcKameraTraeger(bool heck, int fokus, int anzahl);

/// Kamera bei "Auto" nach Lage. Vor und in der Kurve die TV-Kamera dort (tvNah: eine in
/// Reichweite), auf der Geraden im Wechsel Heli, Verfolger, TV - im engen Kampf auch
/// Onboard und Heck. `schnitt` zaehlt die Einstellungen eines Motivs (0 = erste).
QString vcAutoKamera(VcMotiv::Art art, int schnitt, bool kurveNah, bool tvNah, bool eng);

/// Kurven der Kontur (Radius unter ~180 m) - fuer TV-Kameras, Randsteine und die Kamera-Lage.
QList<VcKurve> vcKurven(const QList<QVector3D>& kontur);

/// Feste TV-Kamera an der Strecke.
struct VcTvCam {
    QVector3D p;
    double frac = 0;
};

/// So weit vor oder hinter sich filmt eine TV-Kamera ein Auto hoechstens (m) - weiter
/// weg waere es winzig und das Band nur noch ein Strich. Kameras stehen hoechstens
/// doppelt so weit auseinander, also ist immer eine in Reichweite.
constexpr double TV_WEIT_M = 250.0;

/// TV-Kameras: eine an jeder Kurve (Kurvenaussenseite am Scheitel, Schikanen zusammen),
/// dazu auf langen Geraden alle `maxAbstandM` eine. Hoehe: 20 m ueber dem hoechsten
/// Punkt im Umkreis von TV_WEIT_M davor und danach.
QList<VcTvCam> vcTvKameras(const QList<QVector3D>& kontur, const QList<double>& fracs, const QList<VcKurve>& kurven,
                           double maxAbstandM);

/// Namensschilder (Rechtecke in 0..1, y nach unten, wichtigste zuerst) so nach oben
/// schieben, dass keins ein frueheres verdeckt.
void vcSchilderEntzerren(QList<QRectF>& schilder);

/// Die Steuerung fuer QML (`Kers.vcam`).
class VirtualCam : public QObject {
    Q_OBJECT
    KERS_PROP(bool, isVisible, false)
    KERS_PROP(QString, titel, QString())
    KERS_PROP(bool, replay, false)       // gerade laeuft eine Wiederholung
    Q_PROPERTY(QVariantList schilder READ schilder NOTIFY bildChanged)
public:
    static constexpr double VERLAUF_S = 25.0;        // so weit zurueck reichen die Proben (Wiederholungen)
    static constexpr double SCHNITT_MIN_MS = 4000;   // Auto-Kamera: so lange mindestens je Einstellung
    static constexpr double SCHNITT_MAX_MS = 10000;  // ... und hoechstens

    VirtualCam(SharedState& shared, Config& cfg, Trackmap* track, QObject* parent = nullptr);

    /// Je Payload. kameraWunsch: auto|vogel|heli|verfolger|onboard|heck|tv; ziel = Fahrer-Index, -1 = Auto-Regie.
    void update(const QList<QJsonObject>& drivers, const QJsonObject& session, int focus, bool connected,
                bool an, const QString& kameraWunsch, int ziel);

    const VcFrame& frame() const { return m_frame; }
    QVariantList schilder() const { return m_schilder; }
    VcDirector& regie() { return m_regie; }
    /// Ein Bild rechnen - aus QML je Bildschirmbild (FrameAnimation), vcam_fps begrenzt.
    Q_INVOKABLE void tick();

signals:
    void bildChanged();

private:
    struct Zustand {
        QList<VcProbe> proben;      // die letzten VERLAUF_S Sekunden, aufsteigend
        QVector3D ist;
        double kursIst = 0;
        QVector4D farbe;            // Teamfarbe von KERS (Schilder)
        VcLack lack;
        QVector4D reifen;
        float lenkung = 0;          // Einschlag der Vorderraeder (rad, links > 0)
        QString name;
        QString logo;               // Teamlogo (Dateiname wie im Tower) - fuer das F1-TV-Design
        double frac = -1;
        double neigung = 0;         // Steigung aus dem Hoehenprofil (rad, Nase hoch > 0)
        bool weg = false;           // nicht mehr im Feld (DNF) - bleibt fuer Wiederholungen
    };
    /// Eine Wiederholung: Zeitfenster (Server-Uhr), Motiv, Unterschrift.
    struct Wiederholung {
        VcMotiv motiv;
        QString titel;
        double von = 0, bis = 0;
        bool unfall = false;        // Unfall/Ausfall - geht vor Ueberholen
        QString kamera;             // beim Start gewaehlt
        double frei = 0;            // fruehestens ab dann zeigen (Server-Zeit)
    };
    static QMatrix4x4 modell(const Zustand& z);
    void baueStrecke();
    void profilRechnen();
    double hoehe(double frac) const;
    void kameraRechnen(double dt, bool schnitt);
    const VcMotiv& bildMotiv() const { return m_wdh ? m_wdh->motiv : m_motiv; }
    QList<int> motivReihe(const VcMotiv& m) const;
    void titelSetzen();
    bool kurveNah(double frac) const;
    double tvVoraus(double frac) const;
    bool tvAmOrt(double frac) const;
    void wiederholungMerken(const Wiederholung& w);
    void unfallMerken(int idx, double t);
    void ausfallMerken(int idx);
    QString name(int idx) const;

    SharedState& m_shared;
    Config& m_cfg;
    Trackmap* m_track;
    QElapsedTimer m_uhr;
    double m_letzterTick = 0;       // ms

    // Wiedergabe-Uhr fuer die Proben (s, Server-Uhr)
    double m_neuesteT = -1;         // Zeit der neuesten Probe
    double m_takt = 0.05;           // Abstand der Proben (geglaettet)
    double m_off = 0;               // kuerzeste Laufzeit Server -> hier (Uhrenversatz)
    double m_streu = 0;             // wie viel spaeter Proben darueber hinaus ankommen
    bool m_offDa = false;
    double m_spielT = -1;           // gerade gezeigte Zeit

    QList<VcCar> m_autos;
    QHash<int, Zustand> m_zustand;
    int m_fokus = -1;
    bool m_quali = false;
    double m_streckeM = 0;
    QString m_kameraWunsch = QStringLiteral("auto");
    int m_ziel = -1;
    VcDirector m_regie;
    VcMotiv m_motiv;
    QList<int> m_motivAutos;        // sortiert - neue Autos = Kamerafolge von vorn
    double m_motivSeit = 0;
    QString m_kameraArt;

    // Auto-Kamera: Einstellungen je Motiv
    QString m_autoKamera;
    int m_schnittNr = 0;
    double m_schnittSeit = 0;
    bool m_lageKurve = false;
    bool m_tvZuWeit = false;        // TV-Kamera vorn ist zu weit weg -> naechste Einstellung

    // Wiederholungen
    QList<Wiederholung> m_warteschlange;
    std::optional<Wiederholung> m_wdh;   // laeuft gerade
    bool m_wdhStart = false;
    double m_wdhEndeMs = -1e9;      // lokale Uhr
    double m_ueberholWdhMs = -1e9;  // letzte Ueberhol-Wiederholung (lokale Uhr)
    QHash<int, double> m_unfallT;   // idx -> Server-Zeit des letzten Unfalls
    QSet<int> m_aus;                // schon als DNF/DSQ gesehen
    QSet<int> m_imZiel;             // hat die Zielflagge gesehen (auch, wenn er danach aufgibt)

    // Hoehen- und Tempoprofil (Rundenanteil-Bins) + Streckennetz
    static constexpr int BINS = 600;
    QVector<double> m_hSumme, m_hAnzahl;
    QVector<double> m_vSumme, m_vAnzahl;
    int m_hBekannt = 0, m_hGebaut = -1;
    double m_gebautMs = -1e9;
    QVector<double> m_bandH;        // Hoehe je Bin, so wie das Band gebaut ist (Luecken interpoliert)
    int m_konturVer = -2, m_pitVer = -2;
    QList<QVector3D> m_kontur;      // x, (Hoehe), z
    QList<double> m_konturFrac;
    QList<VcKurve> m_kurven;
    QList<VcTvCam> m_tv;
    int m_tvAktiv = -1;
    VcBau m_bau;                    // ab Werk vermessen, leer = nicht
    std::shared_ptr<const VcMesh> m_streckenNetz;
    std::shared_ptr<const VcMesh> m_autoNetz;

    // Kamera
    QVector3D m_auge, m_ziel3, m_augeSoll, m_ziel3Soll;
    float m_fov = 45.f, m_fovSoll = 45.f;
    double m_kamKurs = 0;           // Blickrichtung der mitfahrenden Kameras (weich)
    QList<int> m_kameraAutos;       // sortiert - fuer "Schnitt?"
    QString m_kameraFuer;
    int m_kameraTraeger = -1;       // Onboard/Heck: an diesem Auto (bekommt kein Schild)
    bool m_zwangSchnitt = false;    // Sprung in der Zeit (Wiederholung an/aus)

    VcFrame m_frame;
    QVariantList m_schilder;
};

}  // namespace kers::hud
