#include "MainWindow.h"
#include "PlayersPage.h"
#include "ScannerPage.h"
#include "TeamsPage.h"
#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

MainWindow::MainWindow(Workspace &ws, QWidget *parent) : QMainWindow(parent), ws_(ws) {
    setWindowTitle("HARBY PES 17 STUDIO 0.6.0");
    resize(1200, 780);
    auto *tabs = new QTabWidget;
    tabs->setObjectName("tabs");
    auto *home = dashboard();
    auto *players = new PlayersPage(ws_);
    auto *teams = new TeamsPage(ws_);
    tabs->addTab(home, "الرئيسية");
    tabs->addTab(players, "اللاعبين");
    tabs->addTab(teams, "الفرق");
    tabs->addTab(new ScannerPage, "فحص الملفات");
    setCentralWidget(tabs);
    connect(players, &PlayersPage::changed, teams, &TeamsPage::refresh);
    connect(players, &PlayersPage::changed, this, &MainWindow::updateCounts);
    connect(teams, &TeamsPage::changed, this, &MainWindow::updateCounts);
    connect(tabs, &QTabWidget::currentChanged, this, [this, players, teams] {
        players->refresh(); teams->refresh(); updateCounts();
    });
    updateCounts();
}

QWidget *MainWindow::dashboard() {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->addWidget(new QLabel("<h1>HARBY PES 17 STUDIO</h1>"));
    counts_ = new QLabel;
    layout->addWidget(counts_);
    auto *note = new QLabel("البرنامج بيدير بيانات محلية خاصة بيه. لسه مش بيقرا ولا بيعدل ملفات EDIT أو قواعد بيانات PES 2017.");
    note->setWordWrap(true);
    layout->addWidget(note);
    auto *location = new QLabel("مكان البيانات: " + QDir::toNativeSeparators(ws_.path()).toHtmlEscaped());
    location->setTextInteractionFlags(Qt::TextSelectableByMouse);
    location->setWordWrap(true);
    layout->addWidget(location);
    auto *backup = new QPushButton("نسخة احتياطية");
    auto *legacy = new QPushButton("استيراد بيانات 0.4.0 / 0.5.0");
    layout->addWidget(backup, 0, Qt::AlignLeading);
    layout->addWidget(legacy, 0, Qt::AlignLeading);
    layout->addStretch();
    connect(backup, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, "نسخة احتياطية", "harby-backup.sqlite", "SQLite (*.sqlite)",
                                                          nullptr, QFileDialog::DontConfirmOverwrite);
        if (path.isEmpty()) return;
        if (ws_.backupTo(path)) QMessageBox::information(this, "تم", "اتعملت النسخة الاحتياطية.");
        else QMessageBox::warning(this, "تعذر", ws_.error());
    });
    connect(legacy, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, "ملف data القديم (اللاعبين الأول ثم الفرق)", {}, "SQLite (*.sqlite)");
        if (path.isEmpty()) return;
        int n = 0;
        if (ws_.importLegacy(path, &n)) QMessageBox::information(this, "تم", QString("اتضاف %1 سجل.").arg(n));
        else QMessageBox::warning(this, "تعذر", ws_.error());
        updateCounts();
    });
    return page;
}

void MainWindow::updateCounts() {
    counts_->setText(QString("<h2>اللاعبين: %1 &nbsp; الفرق: %2 &nbsp; في القوائم: %3</h2>")
        .arg(ws_.count("players")).arg(ws_.count("teams")).arg(ws_.count("squad")));
}
