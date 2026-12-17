#include "ergebnisse.h"

#include "jsonfile.h"
#include "payload.h"
#include "pyconv.h"
#include "race_state.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QHash>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace kers::server {

namespace {

constexpr int IM_ZIEL = 3;                            // resultStatus des Spiels

/// Ohne eigene Punkteliste zaehlt, was das Spiel gibt. Die Liste gilt fuer ein ganzes
/// Rennen, im Sprint also auch die Punkte des Spiels. Ausgefallen = keine Punkte.
double punkteFuer(const QJsonObject& zeile, const QMap<int, double>& eigene, bool sprint)
{
    if (eigene.isEmpty() || sprint)
        return zeile.value("points").toDouble();
    return zeile.value("status").toInt() == IM_ZIEL ? eigene.value(zeile.value("position").toInt(), 0.0) : 0.0;
}

/// Fuer Dateinamen und Adressen: "Österreich" -> "Osterreich", "Las Vegas" -> "Las-Vegas".
QString schlicht(const QString& s)
{
    static const QRegularExpression akzente(QStringLiteral("\\p{Mn}")), rest(QStringLiteral("[^A-Za-z0-9]+"));
    return s.normalized(QString::NormalizationForm_D).remove(akzente).replace(rest, QStringLiteral("-"));
}

}  // namespace

Ergebnisse::Ergebnisse(const QString& dataDir)
    : m_ordner(QDir(dataDir).filePath(QStringLiteral("ergebnisse")))
{
}

QString Ergebnisse::aufnehmen(const RaceState& st, const QString& champPath)
{
    const SessionInfo& s = st.session();
    if (!s.isRace() || st.finalClassification().isEmpty())
        return {};
    const QMap<int, double> eigene = pointsSystem(json::readObject(champPath));
    QJsonArray fahrer;
    for (QJsonObject r : st.finalClassification()) {
        r["wertung"] = punkteFuer(r, eigene, s.is_sprint);
        fahrer.append(r);
    }
    const QString uid = QString::number(st.sessionUid());
    if (uid == m_uid && fahrer == m_fahrer)
        return {};
    if (uid != m_uid) {
        m_uid = uid;
        m_id = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(st.now())).toString(QStringLiteral("yyyy-MM-dd_HHmmss"))
            + QLatin1Char('_') + schlicht(s.track_name) + QLatin1Char('_') + schlicht(s.type_name);
    }
    const QJsonObject e{{"uid", uid}, {"strecke", s.track_name}, {"typ", s.type_name}, {"sprint", s.is_sprint},
                        {"runden", s.total_laps}, {"fahrer", fahrer}, {"strafen", st.strafen()}};
    if (!QDir().mkpath(m_ordner) || !json::writeObject(m_ordner + QLatin1Char('/') + m_id + QStringLiteral(".json"), e)) {
        qWarning().noquote() << "[ERGEBNIS] nicht schreibbar:" << QDir::toNativeSeparators(m_ordner);
        return {};
    }
    m_fahrer = fahrer;
    qInfo().noquote() << "[ERGEBNIS]" << m_id;
    return m_id;
}

QStringList Ergebnisse::liste() const
{
    QStringList l = QDir(m_ordner).entryList({QStringLiteral("*.json")}, QDir::Files, QDir::Name | QDir::Reversed);
    for (QString& f : l)
        f.chop(5);
    return l;
}

QJsonObject Ergebnisse::lesen(const QString& id) const
{
    // ⚠ Die Kennung kommt von aussen: nur, was im Ordner liegt, ist ein gueltiger Name.
    return liste().contains(id) ? json::readObject(m_ordner + QLatin1Char('/') + id + QStringLiteral(".json")) : QJsonObject();
}

QString Ergebnisse::bildPfad(const QString& id) const
{
    return m_ordner + QLatin1Char('/') + id + QStringLiteral(".png");
}

// ── WM-Punkte ────────────────────────────────────────────────────────────────
QJsonObject wmVorschau(const QJsonObject& ergebnis, const QJsonObject& wm)
{
    const QMap<int, double> eigene = pointsSystem(wm);
    const bool sprint = ergebnis.value("sprint").toBool();
    QStringList namen;
    QHash<QString, QJsonObject> zeilen;
    for (const QJsonValue& v : ergebnis.value("fahrer").toArray()) {
        const QJsonObject r = v.toObject();
        namen << r.value("name").toString();
        zeilen[namen.last()] = r;
    }
    QList<QJsonObject> fahrer;
    QStringList gefunden;
    for (const QJsonValue& v : wm.value("drivers").toArray()) {
        const QJsonObject d = v.toObject();
        const QString name = wmName(d, namen);
        const QJsonObject r = zeilen.value(name);
        gefunden << name;
        fahrer.append({{"name", d.value("name")}, {"team", d.value("team")}, {"bisher", d.value("base_points").toDouble()},
                       {"platz", r.value("position").toInt()}, {"punkte", punkteFuer(r, eigene, sprint)}});
    }
    // In der Reihenfolge des Rennens; wer nicht dabei war (Platz 0), steht am Ende.
    const auto rang = [](const QJsonObject& f) { const int p = f.value("platz").toInt(); return p ? p : 1000; };
    std::stable_sort(fahrer.begin(), fahrer.end(), [&](const QJsonObject& a, const QJsonObject& b) { return rang(a) < rang(b); });
    QJsonArray liste, fehlt;
    for (const QJsonObject& f : std::as_const(fahrer))
        liste.append(f);
    for (const QString& n : std::as_const(namen))
        if (!gefunden.contains(n))
            fehlt.append(QJsonObject{{"name", n}, {"platz", zeilen[n].value("position")}, {"punkte", punkteFuer(zeilen[n], eigene, sprint)}});
    return {{"gewertet", wm.value("gewertet").toArray().contains(ergebnis.value("uid"))}, {"fahrer", liste}, {"fehlt", fehlt}};
}

QJsonObject discordEmbed(const QString& id, const QJsonObject& ergebnis, const QJsonObject& wm)
{
    // Namen kommen von fremden Spielern: jedes Sonderzeichen entschaerfen, sonst baut ein Name
    // einen Link oder macht den Rest kursiv (leon_bork ... basti_R3AP).
    const auto sicher = [](const QString& s) {
        QString r;
        for (const QChar c : s) {
            if (c.unicode() < 128 && c.isPrint() && !c.isLetterOrNumber() && c != QLatin1Char(' '))
                r += QLatin1Char('\\');
            r += c;
        }
        return r;
    };
    QStringList zeilen;
    if (wm.value("gewertet").toArray().contains(ergebnis.value("uid"))) {
        QList<QPair<double, QString>> stand;
        for (const QJsonValue& v : wm.value("drivers").toArray())
            stand.append({py::toFloat(v.toObject().value("base_points")).value_or(0), v.toObject().value("name").toString()});
        std::stable_sort(stand.begin(), stand.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        zeilen << QStringLiteral("**WM-Stand**");
        for (int i = 0; i < stand.size(); ++i)
            zeilen << QStringLiteral("%1. %2: %3").arg(QString::number(i + 1), sicher(stand.at(i).second), QString::number(stand.at(i).first));
        zeilen << QString();
    }
    // Je Fahrer: gleiche Strafen zusammen, "3 s zu viele Verwarnungen (Rd. 10, 29, 31)"
    QStringList fahrer;
    QHash<QString, QStringList> was;
    QHash<QString, QStringList> runden;
    for (const QJsonValue& v : ergebnis.value("strafen").toArray()) {
        const QJsonObject s = v.toObject();
        const QString f = s.value("fahrer").toString(), w = (s.value("strafe").toString() + QLatin1Char(' ') + s.value("grund").toString()).trimmed();
        if (!fahrer.contains(f))
            fahrer << f;
        if (!was[f].contains(w))
            was[f] << w;
        runden[f + QLatin1Char('\n') + w] << QString::number(s.value("runde").toInt());
    }
    if (!fahrer.isEmpty())
        zeilen << QStringLiteral("**Strafen**");
    for (const QString& f : std::as_const(fahrer)) {
        QStringList teile;
        for (const QString& w : std::as_const(was[f]))
            teile << QStringLiteral("%1 (Rd. %2)").arg(w, runden[f + QLatin1Char('\n') + w].join(QStringLiteral(", ")));
        zeilen << QStringLiteral("%1: %2").arg(sicher(f), teile.join(QStringLiteral(", ")));
    }
    // Discord nimmt 4096 Zeichen; lieber ganze Zeilen weglassen als mitten im Wort enden
    QString text;
    for (const QString& z : std::as_const(zeilen)) {
        if (text.size() + z.size() > 4000) {
            text += QStringLiteral("…");
            break;
        }
        text += z + QLatin1Char('\n');
    }
    const QStringList t = id.left(10).split(QLatin1Char('-'));
    return {{"title", QStringLiteral("%1, %2, %3").arg(ergebnis.value("strecke").toString(), ergebnis.value("typ").toString(), QStringList(t.crbegin(), t.crend()).join(QLatin1Char('.')))},
            {"description", text.trimmed()}};
}

QString wmEintragen(QJsonObject& wm, const QString& uid, const QJsonObject& punkte)
{
    QJsonArray gewertet = wm.value("gewertet").toArray();
    if (gewertet.contains(uid))
        return QStringLiteral("Dieses Rennen steht schon in der WM-Datei");
    QJsonArray fahrer = wm.value("drivers").toArray();
    QHash<QString, double> jeTeam;
    bool etwas = false;
    for (int i = 0; i < fahrer.size(); ++i) {
        QJsonObject d = fahrer.at(i).toObject();
        const QString name = d.value("name").toString();
        if (!punkte.contains(name))
            continue;
        const double neu = punkte.value(name).toDouble(1e9);
        if (std::abs(neu) > 100 || neu != std::floor(neu))
            return QStringLiteral("%1: ganze Zahl von -100 bis 100").arg(name);
        const auto bisher = d.contains("base_points") ? py::toFloat(d.value("base_points")) : 0.0;
        if (!bisher)
            return QStringLiteral("base_points von %1 ist keine Zahl").arg(name);
        d["base_points"] = *bisher + neu;
        jeTeam[d.value("team").toString().trimmed().toLower()] += neu;
        fahrer[i] = d;
        etwas = true;
    }
    if (!etwas)
        return QStringLiteral("Keine Punkte angegeben");
    // Teams mit eigenem Eintrag rechnen nicht aus ihren Fahrern (calculateChampionship).
    QJsonArray teams = wm.value("teams").toArray();
    for (int i = 0; i < teams.size(); ++i) {
        QJsonObject t = teams.at(i).toObject();
        if (const auto bisher = py::toFloat(t.value("base_points"))) {
            t["base_points"] = *bisher + jeTeam.value(t.value("name").toString().trimmed().toLower());
            teams[i] = t;
        }
    }
    gewertet.append(uid);
    wm["drivers"] = fahrer;
    if (!teams.isEmpty())
        wm["teams"] = teams;
    wm["gewertet"] = gewertet;
    return QString();
}

}  // namespace kers::server
