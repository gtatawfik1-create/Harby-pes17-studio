#include "Csv.h"

namespace Csv {
QVector<QStringList> parse(const QString &text) {
    QVector<QStringList> rows;
    QStringList row;
    QString cell;
    bool quoted = false;
    auto endRow = [&] {
        row << cell; cell.clear();
        if (!(row.size() == 1 && row[0].trimmed().isEmpty())) rows << row;
        row.clear();
    };
    for (qsizetype i = text.startsWith(QChar(0xFEFF)) ? 1 : 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (quoted) {
            if (c != '"') cell += c;
            else if (i + 1 < text.size() && text[i + 1] == '"') { cell += '"'; ++i; }
            else quoted = false;
        } else if (c == '"' && cell.isEmpty()) quoted = true;
        else if (c == ',') { row << cell; cell.clear(); }
        else if (c == '\n') endRow();
        else if (c != '\r') cell += c;
    }
    if (!cell.isEmpty() || !row.isEmpty()) endRow();
    return rows;
}

static QString quote(QString s) {
    // Stop spreadsheet programs from running imported text as a formula.
    if (!s.isEmpty() && QString("=+-@").contains(s[0])) s.prepend('\'');
    if (s.contains(',') || s.contains('"') || s.contains('\n') || s.contains('\r'))
        return '"' + s.replace("\"", "\"\"") + '"';
    return s;
}

QString write(const QVector<Player> &players) {
    QString out = "id,name,position,overall,attack,defense,speed,stamina\n";
    for (const auto &p : players) {
        QStringList cells{quote(p.id), quote(p.name), quote(p.position)};
        for (int v : {p.overall, p.attack, p.defense, p.speed, p.stamina}) cells << QString::number(v);
        out += cells.join(',') + '\n';
    }
    return out;
}

Report importPlayers(Workspace &ws, const QString &text) {
    Report report;
    const auto rows = parse(text);
    for (int i = 0; i < rows.size(); ++i) {
        const QStringList &c = rows[i];
        if (i == 0 && c.value(0).trimmed().compare("id", Qt::CaseInsensitive) == 0) continue;
        const auto error = [&](const QString &why) { report.errors << QString("سطر %1: %2").arg(i + 1).arg(why); };
        // 8 columns, or the 0.4.0 layout: id,name,team,position,5 stats
        if (c.size() != 8 && c.size() != 9) { error("عدد الأعمدة غلط"); continue; }
        const int at = c.size() == 9 ? 3 : 2;
        Player p;
        p.id = c[0].trimmed(); p.name = c[1].trimmed(); p.position = c[at].trimmed();
        int *stats[] = {&p.overall, &p.attack, &p.defense, &p.speed, &p.stamina};
        bool numbers = true;
        for (int s = 0; s < 5; ++s) {
            bool ok = false;
            *stats[s] = c[at + 1 + s].trimmed().toInt(&ok);
            numbers = numbers && ok;
        }
        if (!numbers) { error("القدرات لازم تكون أرقام"); continue; }
        if (ws.upsertPlayer(p)) ++report.imported; else error(ws.error());
    }
    return report;
}
}
