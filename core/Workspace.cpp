#include "Workspace.h"
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace {
bool validPlayer(const Player &p) {
    if (p.id.trimmed().isEmpty() || p.name.trimmed().isEmpty()) return false;
    for (int v : {p.overall, p.attack, p.defense, p.speed, p.stamina})
        if (v < 0 || v > 100) return false;
    return true;
}
QVariantList values(const Player &p) {
    return {p.name.trimmed(), p.position.trimmed(), p.overall, p.attack, p.defense, p.speed, p.stamina, p.id.trimmed()};
}
QVariantList values(const Team &t) {
    return {t.name.trimmed(), t.shortName, t.country, t.league, t.stadium, t.id.trimmed()};
}
}

Workspace::Workspace(const QString &databasePath) : path_(databasePath) {
    connection_ = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QDir().mkpath(QFileInfo(path_).absolutePath());
    db_ = QSqlDatabase::addDatabase("QSQLITE", connection_);
    db_.setDatabaseName(path_);
    if (!db_.open()) { error_ = db_.lastError().text(); return; }
    open_ = run("PRAGMA foreign_keys=ON")
        && run("CREATE TABLE IF NOT EXISTS players(id TEXT PRIMARY KEY, name TEXT NOT NULL, position TEXT,"
               " overall INTEGER, attack INTEGER, defense INTEGER, speed INTEGER, stamina INTEGER)")
        && run("CREATE TABLE IF NOT EXISTS teams(id TEXT PRIMARY KEY, name TEXT NOT NULL, short_name TEXT,"
               " country TEXT, league TEXT, stadium TEXT)")
        && run("CREATE TABLE IF NOT EXISTS squad("
               " team_id TEXT NOT NULL REFERENCES teams(id) ON DELETE CASCADE,"
               " player_id TEXT NOT NULL REFERENCES players(id) ON DELETE CASCADE,"
               " shirt INTEGER NOT NULL CHECK(shirt BETWEEN 1 AND 99), role TEXT NOT NULL,"
               " PRIMARY KEY(team_id, player_id), UNIQUE(team_id, shirt))");
}

Workspace::~Workspace() {
    db_.close();
    db_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(connection_);
}

bool Workspace::fail(const QString &message) { error_ = message; return false; }

bool Workspace::run(const QString &sql, const QVariantList &args, int *affected) {
    QSqlQuery q(db_);
    if (!q.prepare(sql)) return fail(q.lastError().text());
    for (const auto &a : args) q.addBindValue(a);
    if (!q.exec()) return fail(q.lastError().text());
    if (affected) *affected = q.numRowsAffected();
    return true;
}

bool Workspace::addPlayer(const Player &p) {
    if (!validPlayer(p)) return fail("بيانات اللاعب ناقصة أو خارج 0-100");
    Player existing;
    if (findPlayer(p.id.trimmed(), &existing)) return fail("رقم اللاعب مستخدم بالفعل");
    return run("INSERT INTO players(name,position,overall,attack,defense,speed,stamina,id) VALUES(?,?,?,?,?,?,?,?)", values(p));
}
bool Workspace::updatePlayer(const Player &p) {
    if (!validPlayer(p)) return fail("بيانات اللاعب ناقصة أو خارج 0-100");
    int n = 0;
    if (!run("UPDATE players SET name=?,position=?,overall=?,attack=?,defense=?,speed=?,stamina=? WHERE id=?", values(p), &n)) return false;
    return n == 1 || fail("اللاعب غير موجود");
}
bool Workspace::upsertPlayer(const Player &p) {
    Player existing;
    return findPlayer(p.id.trimmed(), &existing) ? updatePlayer(p) : addPlayer(p);
}
bool Workspace::removePlayer(const QString &id) { return run("DELETE FROM players WHERE id=?", {id}); }

static Player readPlayer(const QSqlQuery &q) {
    return {q.value(0).toString(), q.value(1).toString(), q.value(2).toString(), q.value(3).toInt(),
            q.value(4).toInt(), q.value(5).toInt(), q.value(6).toInt(), q.value(7).toInt()};
}
static const char *playerColumns = "SELECT id,name,position,overall,attack,defense,speed,stamina FROM players";

QVector<Player> Workspace::players(const QString &search) const {
    QVector<Player> out;
    QSqlQuery q(db_);
    q.exec(QString(playerColumns) + " ORDER BY name COLLATE NOCASE");
    const QString s = search.trimmed();
    while (q.next()) {
        const Player p = readPlayer(q);
        if (s.isEmpty() || (p.id + ' ' + p.name + ' ' + p.position).contains(s, Qt::CaseInsensitive)) out.push_back(p);
    }
    return out;
}
bool Workspace::findPlayer(const QString &id, Player *out) const {
    QSqlQuery q(db_);
    q.prepare(QString(playerColumns) + " WHERE id=?");
    q.addBindValue(id);
    if (!q.exec() || !q.next()) return false;
    *out = readPlayer(q);
    return true;
}

bool Workspace::addTeam(const Team &t) {
    if (t.id.trimmed().isEmpty() || t.name.trimmed().isEmpty()) return fail("رقم الفريق واسمه مطلوبين");
    QSqlQuery q(db_);
    q.prepare("SELECT 1 FROM teams WHERE id=?");
    q.addBindValue(t.id.trimmed());
    if (q.exec() && q.next()) return fail("رقم الفريق مستخدم بالفعل");
    return run("INSERT INTO teams(name,short_name,country,league,stadium,id) VALUES(?,?,?,?,?,?)", values(t));
}
bool Workspace::updateTeam(const Team &t) {
    if (t.name.trimmed().isEmpty()) return fail("اسم الفريق مطلوب");
    int n = 0;
    if (!run("UPDATE teams SET name=?,short_name=?,country=?,league=?,stadium=? WHERE id=?", values(t), &n)) return false;
    return n == 1 || fail("الفريق غير موجود");
}
bool Workspace::removeTeam(const QString &id) { return run("DELETE FROM teams WHERE id=?", {id}); }

QVector<Team> Workspace::teams(const QString &search) const {
    QVector<Team> out;
    QSqlQuery q(db_);
    q.exec("SELECT id,name,short_name,country,league,stadium FROM teams ORDER BY name COLLATE NOCASE");
    const QString s = search.trimmed();
    while (q.next()) {
        Team t{q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
               q.value(3).toString(), q.value(4).toString(), q.value(5).toString()};
        if (s.isEmpty() || (t.id + ' ' + t.name + ' ' + t.league + ' ' + t.country).contains(s, Qt::CaseInsensitive)) out.push_back(t);
    }
    return out;
}

bool Workspace::assign(const QString &teamId, const QString &playerId, int shirt, const QString &role) {
    if (shirt < 1 || shirt > 99) return fail("رقم القميص لازم يكون من 1 إلى 99");
    QSqlQuery q(db_);
    q.prepare("SELECT 1 FROM squad WHERE team_id=? AND shirt=? AND player_id<>?");
    q.addBindValue(teamId); q.addBindValue(shirt); q.addBindValue(playerId);
    if (q.exec() && q.next()) return fail("رقم القميص مستخدم في الفريق ده");
    return run("INSERT INTO squad(team_id,player_id,shirt,role) VALUES(?,?,?,?) "
               "ON CONFLICT(team_id,player_id) DO UPDATE SET shirt=excluded.shirt, role=excluded.role",
               {teamId, playerId, shirt, role});
}
bool Workspace::unassign(const QString &teamId, const QString &playerId) {
    return run("DELETE FROM squad WHERE team_id=? AND player_id=?", {teamId, playerId});
}
QVector<SquadEntry> Workspace::squad(const QString &teamId) const {
    QVector<SquadEntry> out;
    QSqlQuery q(db_);
    q.prepare("SELECT p.id,p.name,p.position,s.role,s.shirt FROM squad s JOIN players p ON p.id=s.player_id "
              "WHERE s.team_id=? ORDER BY s.shirt");
    q.addBindValue(teamId);
    q.exec();
    while (q.next())
        out.push_back({q.value(0).toString(), q.value(1).toString(), q.value(2).toString(),
                       q.value(3).toString(), q.value(4).toInt()});
    return out;
}
int Workspace::count(const QString &table) const {
    if (table != "players" && table != "teams" && table != "squad") return 0;
    QSqlQuery q(db_);
    return q.exec("SELECT COUNT(*) FROM " + table) && q.next() ? q.value(0).toInt() : 0;
}

bool Workspace::backupTo(const QString &file) {
    if (QFileInfo::exists(file)) return fail("الملف موجود بالفعل، اختار اسم جديد");
    return run("VACUUM INTO ?", {file});
}

bool Workspace::importLegacy(const QString &file, int *imported) {
    *imported = 0;
    if (!QFileInfo(file).isFile()) return fail("الملف غير موجود");
    if (!run("ATTACH DATABASE ? AS old", {file})) return false;
    auto has = [this](const QString &table, const QString &column) {
        QSqlQuery q(db_);
        q.exec("PRAGMA old.table_info(" + table + ")");
        while (q.next()) if (q.value(1).toString() == column) return true;
        return false;
    };
    auto step = [this, imported](const QString &sql) {
        int n = 0;
        if (!run(sql, {}, &n)) return false;
        *imported += n;
        return true;
    };
    bool ok = db_.transaction();
    bool known = false;
    if (ok && has("players", "source_key")) {          // 0.4.0
        known = true;
        ok = step("INSERT OR IGNORE INTO players SELECT source_key,name,position,overall,attack,defense,speed,stamina "
                  "FROM old.players WHERE source_key IS NOT NULL AND name IS NOT NULL");
    }
    if (ok && has("teams", "short_name")) {
        known = true;
        ok = step("INSERT OR IGNORE INTO teams SELECT id,name,short_name,country,league,stadium FROM old.teams");
    }
    if (ok && has("squad", "player_name")) {           // 0.5.0 stored names inside the squad
        ok = step("INSERT OR IGNORE INTO players SELECT player_id,player_name,'',70,70,70,70,70 FROM old.squad")
          && step("INSERT OR IGNORE INTO squad SELECT team_id,player_id,shirt,role FROM old.squad "
                  "WHERE team_id IN (SELECT id FROM teams) AND shirt BETWEEN 1 AND 99 AND role IS NOT NULL");
    }
    if (ok) ok = db_.commit();
    if (!ok) db_.rollback();
    const QString keep = error_;
    run("DETACH DATABASE old");
    if (!ok) { *imported = 0; return fail(keep); }
    return known || fail("الملف مش قاعدة بيانات من 0.4.0 أو 0.5.0");
}
