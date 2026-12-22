#pragma once
#include "Workspace.h"
#include <QStringList>

namespace Csv {
QVector<QStringList> parse(const QString &text); // RFC 4180: quotes, commas, newlines
QString write(const QVector<Player> &players);
struct Report { int imported{0}; QStringList errors; };
Report importPlayers(Workspace &ws, const QString &text);
}
