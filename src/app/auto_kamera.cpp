#include "auto_kamera.h"

#include "kers_server.h"

#include <QDebug>
#include <QFileInfo>
#include <QJsonObject>

#include <algorithm>
#include <iterator>

#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace kers::app {

using hud::jb;
using hud::jd;
using hud::ji;
using hud::js;
using hud::VcCar;
using hud::VcMotiv;

namespace {
constexpr int KEIN_FOKUS = 255;       // so meldet das Spiel "kein Zuschauer"
}

AutoKamera::AutoKamera(server::KersServer& server, QObject* parent)
    : QObject(parent)
    , m_server(server)
{
    m_regie.sperren = false;                       // das Spielbild IST hier das Ziel
    m_takt.setInterval(500);
    connect(&m_takt, &QTimer::timeout, this, [this] {
        if (m_server.isRunning())
            pruefen();
    });
    m_takt.start();
}

bool AutoKamera::spielVorn()
{
#ifdef Q_OS_WIN
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    HANDLE h = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
    if (!h)
        return false;
    wchar_t pfad[MAX_PATH * 4];
    DWORD n = static_cast<DWORD>(std::size(pfad));
    const bool ok = QueryFullProcessImageNameW(h, 0, pfad, &n);
    CloseHandle(h);
    return ok && QFileInfo(QString::fromWCharArray(pfad, static_cast<int>(n))).fileName().startsWith(QLatin1String("F1_"), Qt::CaseInsensitive);
#else
    return false;
#endif
}

void AutoKamera::melden(const QString& text)
{
    m_server.setAutokamText(text);
}

void AutoKamera::pruefen()
{
    if (!m_server.regie().value(QLatin1String("autocam")).toBool()) {
        m_an = false;
        return;
    }
    const double jetzt = m_server.now();
    const QJsonObject data = m_server.livePayload();
    const QJsonObject session = data.value(QLatin1String("session")).toObject();
    const int fokus = ji(session, "spectator_index", KEIN_FOKUS);
    if (!m_an) {                                   // gerade eingeschaltet
        m_an = true;
        m_regie.reset();
        m_fokus = fokus;
        m_ziel = -1;
        m_handBis = m_gedrueckt = -1e12;
    }
    if (!data.value(QLatin1String("connected")).toBool())
        return melden(QStringLiteral("wartet auf Daten vom Spiel"));
    if (!jb(session, "is_spectating")) {
        m_fokus = KEIN_FOKUS;
        return melden(QStringLiteral("nur als Zuschauer, nicht mit eigenem Auto"));
    }
    if (!data.value(QLatin1String("final_classification")).toArray().isEmpty())
        return melden(QStringLiteral("Session beendet"));

    const bool quali = jb(session, "is_quali");
    QList<VcCar> autos;
    const hud::DeriveResult stand = m_shared.derive(data);
    for (const QJsonObject& d : stand.drivers) {
        if (jb(d, "dnf") || jb(d, "dsq"))
            continue;
        VcCar c;
        c.idx = ji(d, "index");
        c.pos = ji(d, "position");
        c.name = js(d, "name");
        c.lapDist = jd(d, "lap_distance");
        c.gapAhead = jd(d, "gap_to_ahead");
        c.inPit = jb(d, "in_pit");
        c.imZiel = jb(d, "finished");
        c.hotlap = quali && m_shared.qualiStatus(d) == QLatin1String("track");
        autos.append(c);
    }
    m_regie.kaempfe = js(session, "safety_car_status", QStringLiteral("none")) == QLatin1String("none");
    const VcMotiv motiv = m_regie.waehle(autos, fokus, quali, jd(session, "track_length"), jetzt * 1000.0);

    // Das Spielbild ist umgesprungen, ohne dass KERS gedrueckt hat: da war ein Mensch.
    if (fokus != m_fokus) {
        if (m_fokus != KEIN_FOKUS && fokus != m_ziel && jetzt - m_gedrueckt > GREIFT_SEK) {
            m_handBis = jetzt + HAND_SEK;
            m_ziel = -1;
        }
        m_fokus = fokus;
    }
    if (jetzt < m_handBis)
        return melden(QStringLiteral("Pause nach einer Wahl von Hand, noch %1 s").arg(static_cast<int>(m_handBis - jetzt) + 1));

    // Kampf: der Angreifer, also der Zweite nach aktuellem Platz (vcFokus)
    QList<VcCar> szene;
    for (const VcCar& c : std::as_const(autos))
        if (motiv.autos.contains(c.idx))
            szene.append(c);
    if (szene.isEmpty())
        return melden(QStringLiteral("gerade keine Szene"));
    std::sort(szene.begin(), szene.end(), [](const VcCar& a, const VcCar& b) { return a.pos < b.pos; });
    const VcCar ziel = szene.at(hud::vcFokus(motiv.art, static_cast<int>(szene.size())));
    if (ziel.idx == fokus) {
        m_ziel = ziel.idx;
        return melden(QStringLiteral("P%1 %2").arg(ziel.pos).arg(ziel.name));
    }

    // Noch einmal, wenn das Spiel nicht umgeschaltet hat (Platz im selben Moment getauscht)
    const bool nochmal = ziel.idx == m_ziel && m_versuche < 3 && jetzt - m_gedrueckt > GREIFT_SEK;
    if (!nochmal && jetzt - m_gedrueckt < SZENE_SEK)
        return;
    if (!m_spielVorn())
        return melden(QStringLiteral("wartet: das Spiel ist nicht im Vordergrund"));
    const QString fehler = m_server.kameraAuf(ziel.pos);
    if (!fehler.isEmpty())
        return melden(fehler);
    m_versuche = ziel.idx == m_ziel ? m_versuche + 1 : 1;
    m_ziel = ziel.idx;
    m_gedrueckt = jetzt;
    melden(QStringLiteral("schaltet auf P%1 %2").arg(ziel.pos).arg(ziel.name));
}

}  // namespace kers::app
