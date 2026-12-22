#pragma once
#include <QSqlDatabase>
#include <QString>
#include <QVector>

struct Player {
    QString id, name, position;
    int overall{70}, attack{70}, defense{70}, speed{70}, stamina{70};
};
struct Team { QString id, name, shortName, country, league, stadium; };
struct SquadEntry { QString playerId, playerName, position, role; int shirt{1}; };

// Single local database for players, teams and squads. Never touches game files.
class Workspace {
public:
    explicit Workspace(const QString &databasePath);
    ~Workspace();
    Workspace(const Workspace &) = delete;
    Workspace &operator=(const Workspace &) = delete;

    bool isOpen() const { return open_; }
    QString error() const { return error_; }
    QString path() const { return path_; }

    bool addPlayer(const Player &p);      // fails if the ID already exists
    bool updatePlayer(const Player &p);   // fails if the ID does not exist
    bool upsertPlayer(const Player &p);
    bool removePlayer(const QString &id); // also removes squad links
    QVector<Player> players(const QString &search = {}) const;
    bool findPlayer(const QString &id, Player *out) const;

    bool addTeam(const Team &t);
    bool updateTeam(const Team &t);
    bool removeTeam(const QString &id);
    QVector<Team> teams(const QString &search = {}) const;

    bool assign(const QString &teamId, const QString &playerId, int shirt, const QString &role);
    bool unassign(const QString &teamId, const QString &playerId);
    QVector<SquadEntry> squad(const QString &teamId) const;
    int count(const QString &table) const;

    bool backupTo(const QString &file);
    // Imports a 0.4.0 (players) or 0.5.0 (teams/squad) database. Existing records are kept.
    bool importLegacy(const QString &file, int *imported);

private:
    bool run(const QString &sql, const QVariantList &args = {}, int *affected = nullptr);
    bool fail(const QString &message);
    QSqlDatabase db_;
    QString connection_, path_, error_;
    bool open_{false};
};
