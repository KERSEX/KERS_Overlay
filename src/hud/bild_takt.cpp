#include "bild_takt.h"

#include <QMutexLocker>

#include <algorithm>

namespace kers::hud {

void BildTakt::puls(double ms)
{
    const QMutexLocker l(&m_schloss);
    if (m_letzterPuls >= 0)
        m_pulsPause = std::max(m_pulsPause, ms - m_letzterPuls);
    m_letzterPuls = ms;
}

void BildTakt::daten(double ms)
{
    const QMutexLocker l(&m_schloss);
    if (m_letzteDaten >= 0)
        m_datenPause = std::max(m_datenPause, ms - m_letzteDaten);
    m_letzteDaten = ms;
}

void BildTakt::beginn(double ms)
{
    const QMutexLocker l(&m_schloss);
    m_beginn = m_darf = ms;
}

void BildTakt::darf(double ms)
{
    const QMutexLocker l(&m_schloss);
    m_darf = ms;
}

void BildTakt::gezeichnet(double ms)
{
    const QMutexLocker l(&m_schloss);
    m_gezeichnet = ms;
}

QString BildTakt::gezeigt(double ms)
{
    const QMutexLocker l(&m_schloss);
    const double luecke = m_letztesBild >= 0 ? ms - m_letztesBild : 0;
    m_letztesBild = ms;
    if (m_seit < 0)
        m_seit = ms;
    ++m_bilder;
    if (luecke > LUECKE_MS && luecke < RUHE_MS) {
        const double halb = luecke / 2;
        int* wer = nullptr;
        if ((m_darf - m_beginn) + (ms - m_gezeichnet) > halb)
            wer = &m_karte;
        else if (m_gezeichnet - m_darf > halb || m_pulsPause > halb)
            wer = &m_kers;
        else if (m_datenPause > halb)
            wer = &m_spiel;
        if (wer) {
            ++*wer;
            m_laengste = std::max(m_laengste, luecke);
        }
    }
    m_pulsPause = m_datenPause = 0;

    if (ms - m_seit < FENSTER_MS)
        return {};
    QString zeile;
    if (const int n = m_karte + m_kers + m_spiel; n >= AB_LUECKEN)
        zeile = QStringLiteral("[RUCKELN] %1 Bilder/s, %2 Luecken, laengste %3 ms - Windows/Grafikkarte %4x, KERS %5x, keine Daten vom Spiel %6x")
                    .arg(m_bilder * 1000.0 / (ms - m_seit), 0, 'f', 0)
                    .arg(n)
                    .arg(m_laengste, 0, 'f', 0)
                    .arg(m_karte)
                    .arg(m_kers)
                    .arg(m_spiel);
    m_seit = ms;
    m_laengste = 0;
    m_bilder = m_karte = m_kers = m_spiel = 0;
    return zeile;
}

}  // namespace kers::hud
