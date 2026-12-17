#include "ergebnis_karte.h"

#include "designs.h"
#include "kers_server.h"
#include "models.h"
#include "paths.h"
#include "theme.h"

#include <QDate>
#include <QDebug>
#include <QDir>
#include <QFontDatabase>
#include <QJsonArray>
#include <QPainter>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <memory>

namespace kers::app {

namespace {

constexpr int BREITE = 1600, RAND = 48, KOPF = 184, SPALTEN = 40, ZEILE = 48;
constexpr int IM_ZIEL = 3, DSQ = 5;                // resultStatus des Spiels

/// Das HUD ist durchscheinend, ein Bild nicht.
QColor voll(QColor c)
{
    c.setAlpha(255);
    return c;
}

/// Theme liefert Adressen fuer QML ("qrc:/static/..." oder file:), QImage will einen Pfad.
QImage bild(const QString& adresse)
{
    const QUrl u(adresse);
    return QImage(u.isLocalFile() ? u.toLocalFile() : QLatin1Char(':') + u.path());
}

QString zeit(double sek)
{
    const qint64 ms = std::llround(sek * 1000);
    const QLatin1Char n('0');
    const QString rest = QStringLiteral("%1.%2").arg(ms / 1000 % 60, 2, 10, n).arg(ms % 1000, 3, 10, n);
    if (ms >= 3600000)
        return QStringLiteral("%1:%2:%3").arg(ms / 3600000).arg(ms / 60000 % 60, 2, 10, n).arg(rest);
    return QStringLiteral("%1:%2").arg(ms / 60000).arg(rest);
}

/// Zeit des Siegers, sonst der Rueckstand; ueberrundet in Runden, sonst warum nicht gewertet.
QString abstand(const QJsonObject& r, const QJsonObject& sieger)
{
    const int status = r.value("status").toInt(), runden = r.value("laps").toInt();
    if (status == DSQ)
        return QStringLiteral("Disqualifiziert");
    if (status != IM_ZIEL)                          // ohne Runde: war im Ziel und hat dann das Spiel verlassen
        return runden < sieger.value("laps").toInt() ? QStringLiteral("Ausfall, Runde %1").arg(runden + 1) : QStringLiteral("Ausfall");
    if (r.value("position").toInt() == sieger.value("position").toInt())
        return zeit(r.value("total_time").toDouble());
    const int hinten = sieger.value("laps").toInt() - runden;
    if (hinten > 0)
        return hinten == 1 ? QStringLiteral("+1 Runde") : QStringLiteral("+%1 Runden").arg(hinten);
    const double d = r.value("total_time").toDouble() - sieger.value("total_time").toDouble();
    return QLatin1Char('+') + (d < 60 ? QString::number(d, 'f', 3) : zeit(d));
}

}  // namespace

QImage ergebnisKarte(const QJsonObject& ergebnis, const hud::Theme& theme, const QString& titel, const QString& datum,
                     const QImage& logo)
{
    const QJsonArray fahrer = ergebnis.value("fahrer").toArray();
    const QJsonObject sieger = fahrer.first().toObject();
    double schnellste = 0;
    for (const QJsonValue& v : fahrer)
        if (const double b = v.toObject().value("best_lap").toDouble(); b > 0 && (schnellste == 0 || b < schnellste))
            schnellste = b;

    const QColor grund = voll(theme.panelBg()).darker(150), text = theme.textMain(), matt = theme.textMuted();
    const QColor zeile1 = voll(theme.rowBg());
    const QColor zeile2 = voll(theme.rowBgAlt()) == zeile1 ? zeile1.lighter(118) : voll(theme.rowBgAlt());
    const auto extra = [&theme](const char* key, const char* sonst) {
        const QColor c(theme.extra().value(QLatin1String(key)).toString());
        return c.isValid() ? c : QColor(QLatin1String(sonst));
    };

    QImage karte(BREITE, KOPF + SPALTEN + ZEILE * static_cast<int>(fahrer.size()) + RAND / 2, QImage::Format_RGB32);
    karte.fill(grund);
    QPainter p(&karte);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    const auto schreiben = [&p](const QRectF& feld, const QString& s, const QString& schrift, int px, int gewicht, const QColor& farbe,
                                Qt::AlignmentFlag seite = Qt::AlignLeft) {
        QFont f(schrift);
        f.setPixelSize(px);
        f.setWeight(static_cast<QFont::Weight>(gewicht));
        p.setFont(f);
        p.setPen(farbe);
        // Mittig nach der Hoehe der Grossbuchstaben: Teko sitzt in seiner Zeile viel hoeher als Titillium.
        const QFontMetricsF m(f);
        const QString kurz = m.elidedText(s, Qt::ElideRight, feld.width());
        const double frei = feld.width() - m.horizontalAdvance(kurz);
        p.drawText(QPointF(feld.x() + (seite == Qt::AlignRight ? frei : seite == Qt::AlignHCenter ? frei / 2 : 0.0),
                           feld.center().y() + m.capHeight() / 2), kurz);
    };
    const auto logoIn = [&p](const QRectF& feld, const QImage& b, bool rechts) {
        if (b.isNull())
            return;
        const QImage k = b.scaled(feld.size().toSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const double x = rechts ? feld.right() - k.width() : feld.center().x() - k.width() / 2.0;
        p.drawImage(QPointF(x, feld.center().y() - k.height() / 2.0), k);
    };

    // Kopf: Titel, Strecke, Runden und Datum, rechts das Logo
    // Balken sind nie rot (Fabian): nur eine eigene Farbe aus den Einstellungen faerbt den Strich.
    const QColor strich = theme.headerAccent();
    p.fillRect(QRectF(RAND, 38, 8, KOPF - 66), strich == QColor(0xe1, 0x06, 0x00) ? text : strich);
    const double kx = RAND + 30, kb = BREITE - kx - 360;
    schreiben({kx, 30, kb, 36}, titel.isEmpty() ? QStringLiteral("RENNERGEBNIS") : titel, theme.sans(), 24, QFont::Bold, matt);
    schreiben({kx, 60, kb, 72}, ergebnis.value("strecke").toString().toUpper(), theme.display(), 70, QFont::Bold, text);
    const int runden = ergebnis.value("runden").toInt();
    schreiben({kx, 132, kb, 32}, QStringLiteral("%1  ·  %2 Runden  ·  %3").arg(ergebnis.value("typ").toString()).arg(runden).arg(datum),
              theme.sans(), 22, QFont::Medium, matt);
    logoIn({BREITE - RAND - 320.0, 26, 320, KOPF - 44}, logo, true);

    // Spalten: linke Kante und Breite
    struct Feld {
        double x, b;
    };
    const Feld platz{RAND, 64}, wechsel{116, 62}, bar{182, 6}, wappen{196, 70}, name{282, 440}, team{730, 200}, stopps{930, 90},
        runde{1030, 150}, abst{1190, 220}, strafe{1416, 66}, pkt{1482, 58};
    const auto r = [](const Feld& f, double y, double h) { return QRectF(f.x, y, f.b, h); };
    const double ky = KOPF;
    const auto spalte = [&](const Feld& f, const QString& s, Qt::AlignmentFlag seite) {
        schreiben(r(f, ky, SPALTEN - 8), s, theme.sans(), 17, QFont::Medium, matt, seite);
    };
    spalte(name, QStringLiteral("Fahrer"), Qt::AlignLeft);
    spalte(team, QStringLiteral("Team"), Qt::AlignLeft);
    spalte(stopps, QStringLiteral("Stopps"), Qt::AlignHCenter);
    spalte(runde, QStringLiteral("Beste Runde"), Qt::AlignRight);
    spalte(abst, QStringLiteral("Zeit"), Qt::AlignRight);
    spalte(strafe, QStringLiteral("Strafe"), Qt::AlignRight);
    spalte(pkt, QStringLiteral("Pkt."), Qt::AlignRight);

    for (int i = 0; i < fahrer.size(); ++i) {
        const QJsonObject f = fahrer.at(i).toObject();
        const double y = KOPF + SPALTEN + i * ZEILE, h = ZEILE - 2;
        const bool gewertet = f.value("status").toInt() == IM_ZIEL;
        const QColor farbe = gewertet ? text : matt;
        const QString teamName = f.value("team").toString();
        p.fillRect(QRectF(RAND, y, BREITE - 2 * RAND, h), i % 2 ? zeile2 : zeile1);
        p.fillRect(r(platz, y, h), grund.lighter(80));
        schreiben(r(platz, y, h), QString::number(f.value("position").toInt()), theme.display(), 28, QFont::Bold, farbe, Qt::AlignHCenter);
        // Plaetze gegenueber dem Start: Dreieck und Zahl
        if (const int start = f.value("grid").toInt(), d = start - f.value("position").toInt(); start > 0 && d != 0 && gewertet) {
            const QColor c = d > 0 ? extra("gain", "#2ad04b") : extra("loss", "#e10600");
            const double cx = wechsel.x + 18, cy = y + h / 2, s = d > 0 ? 6 : -6;
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawPolygon(QPolygonF({{cx - 7, cy + s}, {cx + 7, cy + s}, {cx, cy - s}}));
            schreiben({wechsel.x + 30, y, 32, h}, QString::number(std::abs(d)), theme.sans(), 19, QFont::Bold, matt);
        }
        p.fillRect(QRectF(bar.x, y + 6, bar.b, h - 12), theme.teamColor(teamName));
        logoIn(r(wappen, y + 7, h - 14), bild(theme.teamLogo(hud::teamLogos().value(teamName))), false);
        schreiben(r(name, y, h), f.value("name").toString(), theme.sans(), 25, QFont::Bold, farbe);
        schreiben(r(team, y, h), teamName, theme.sans(), 20, QFont::Medium, matt);
        schreiben(r(stopps, y, h), QString::number(f.value("stops").toInt()), theme.sans(), 20, QFont::Medium, matt, Qt::AlignHCenter);
        if (const double beste = f.value("best_lap").toDouble(); beste > 0) {
            const bool top = beste == schnellste;
            if (top) {
                p.setPen(Qt::NoPen);
                p.setBrush(extra("purple", "#8f2ad8"));
                p.drawRoundedRect(QRectF(runde.x + 30, y + 7, runde.b - 22, h - 14), 4, 4);
            }
            schreiben(r(runde, y, h), zeit(beste), theme.sans(), 20, top ? QFont::Bold : QFont::Medium, top ? QColor(Qt::white) : matt, Qt::AlignRight);
        }
        schreiben(r(abst, y, h), abstand(f, sieger), theme.sans(), 22, QFont::Bold, farbe, Qt::AlignRight);
        if (const int s = f.value("penalties").toInt(); s > 0)
            schreiben(r(strafe, y, h), QStringLiteral("%1 s").arg(s), theme.sans(), 20, QFont::Medium, extra("scYellow", "#ffd200"), Qt::AlignRight);
        const double punkte = f.value("wertung").toDouble();
        schreiben(r(pkt, y, h), QString::number(punkte), theme.display(), 28, QFont::Bold, punkte > 0 ? text : matt, Qt::AlignRight);
    }
    return karte;
}

void ergebnisKartenAnlegen(server::KersServer& server)
{
    // Ein Theme fuer alle Karten: jedes neue laedt die Schriften eines Designs noch einmal.
    const auto theme = std::make_shared<hud::Theme>();
    QObject::connect(&server, &server::KersServer::ergebnisDa, &server, [&server, theme](const QString& id) {
        if (!QFontDatabase::hasFamily(QStringLiteral("Inter")))
            hud::loadFonts();                          // --server: das HUD hat sie nicht geladen
        const QJsonObject& s = server.settings();
        const designs::Info d = designs::find(paths::dataDir(), s.value("design").toString());
        theme->applyDesign(d.id, designs::readTokens(d), d.dir);
        theme->applySettings(1.0, 0.0, s.value("brand_accent").toString(), s.value("header_color").toString(), s.value("row_color").toString());
        const QString logo = s.value("tower_logo").toString(), pfad = server.ergebnisse().bildPfad(id);
        const QImage karte = ergebnisKarte(server.ergebnisse().lesen(id), *theme, s.value("brand_title").toString(),
                                           QDate::fromString(id.left(10), QStringLiteral("yyyy-MM-dd")).toString(QStringLiteral("dd.MM.yyyy")),
                                           logo.isEmpty() ? QImage() : bild(theme->brandLogo(logo)));
        if (!karte.save(pfad))
            qWarning().noquote() << "[ERGEBNIS] Bild nicht schreibbar:" << QDir::toNativeSeparators(pfad);
    });
}

}  // namespace kers::app
