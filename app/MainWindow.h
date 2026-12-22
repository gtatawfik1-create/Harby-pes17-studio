#pragma once
#include "../core/Workspace.h"
#include <QMainWindow>
class QLabel;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(Workspace &ws, QWidget *parent = nullptr);
private:
    QWidget *dashboard();
    void updateCounts();
    Workspace &ws_;
    QLabel *counts_{};
};
