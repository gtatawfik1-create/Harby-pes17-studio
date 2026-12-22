#pragma once
#include "../core/Workspace.h"
#include <QWidget>
class QLineEdit;
class QTableWidget;

class TeamsPage : public QWidget {
    Q_OBJECT
public:
    explicit TeamsPage(Workspace &ws, QWidget *parent = nullptr);
    void refresh();
signals:
    void changed();
private:
    void refreshSquad();
    bool edit(Team &t, bool isNew);
    void addTeam();
    void editTeam();
    void removeTeam();
    void assignPlayer();
    void unassignPlayer();
    QString selectedTeam() const;
    Workspace &ws_;
    QLineEdit *search_{};
    QTableWidget *teams_{};
    QTableWidget *squad_{};
};
