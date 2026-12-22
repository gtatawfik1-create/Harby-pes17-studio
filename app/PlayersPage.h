#pragma once
#include "../core/Workspace.h"
#include <QWidget>
class QLineEdit;
class QTableWidget;

class PlayersPage : public QWidget {
    Q_OBJECT
public:
    explicit PlayersPage(Workspace &ws, QWidget *parent = nullptr);
    void refresh();
signals:
    void changed();
private:
    bool edit(Player &p, bool isNew);
    void addPlayer();
    void editPlayer();
    void removePlayers();
    void compare();
    void importCsv();
    void exportCsv();
    Workspace &ws_;
    QLineEdit *search_{};
    QTableWidget *table_{};
};
