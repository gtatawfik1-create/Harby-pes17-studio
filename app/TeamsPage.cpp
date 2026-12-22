#include "TeamsPage.h"
#include "Ui.h"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QVBoxLayout>

TeamsPage::TeamsPage(Workspace &ws, QWidget *parent) : QWidget(parent), ws_(ws) {
    auto *layout = new QVBoxLayout(this);
    auto *bar = new QHBoxLayout;
    auto button = [&](const QString &text, void (TeamsPage::*slot)()) {
        auto *b = new QPushButton(text);
        bar->addWidget(b);
        connect(b, &QPushButton::clicked, this, slot);
    };
    button("إضافة فريق", &TeamsPage::addTeam);
    button("تعديل الفريق", &TeamsPage::editTeam);
    button("حذف الفريق", &TeamsPage::removeTeam);
    button("إضافة / تعديل لاعب", &TeamsPage::assignPlayer);
    button("إزالة من القائمة", &TeamsPage::unassignPlayer);
    layout->addLayout(bar);
    search_ = new QLineEdit;
    search_->setPlaceholderText("بحث عن فريق");
    layout->addWidget(search_);
    teams_ = Ui::table({"ID", "الفريق", "الاختصار", "الدولة", "الدوري", "الملعب"}, "teamsTable");
    teams_->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(teams_);
    layout->addWidget(new QLabel("قائمة الفريق"));
    squad_ = Ui::table({"ID", "اللاعب", "المركز", "القميص", "الدور"}, "squadTable");
    squad_->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(squad_);
    connect(search_, &QLineEdit::textChanged, this, &TeamsPage::refresh);
    // Selection only reloads the squad; rebuilding the team table here crashed 0.5.0.
    connect(teams_, &QTableWidget::itemSelectionChanged, this, &TeamsPage::refreshSquad);
    refresh();
}

QString TeamsPage::selectedTeam() const { return Ui::selectedKeys(teams_).value(0); }

void TeamsPage::refresh() {
    const QString keep = selectedTeam();
    {
        const QSignalBlocker block(teams_);
        teams_->setRowCount(0);
        for (const auto &t : ws_.teams(search_->text())) {
            Ui::addRow(teams_, {t.id, t.name, t.shortName, t.country, t.league, t.stadium});
            if (t.id == keep) teams_->setCurrentCell(teams_->rowCount() - 1, 0);
        }
    }
    refreshSquad();
}
void TeamsPage::refreshSquad() {
    squad_->setRowCount(0);
    for (const auto &s : ws_.squad(selectedTeam())) {
        const QString role = s.role == "Starter" ? "أساسي" : s.role == "Substitute" ? "بديل" : "احتياطي";
        Ui::addRow(squad_, {s.playerId, s.playerName, s.position, s.shirt, role});
    }
}

bool TeamsPage::edit(Team &t, bool isNew) {
    QDialog dialog(this);
    dialog.setWindowTitle(isNew ? "فريق جديد" : "تعديل فريق");
    auto *form = new QFormLayout(&dialog);
    QString *fields[] = {&t.id, &t.name, &t.shortName, &t.country, &t.league, &t.stadium};
    const QStringList labels{"ID", "الاسم", "الاختصار", "الدولة", "الدوري", "الملعب"};
    QVector<QLineEdit *> edits;
    for (int i = 0; i < 6; ++i) {
        auto *e = new QLineEdit(*fields[i]);
        edits << e;
        form->addRow(labels[i], e);
    }
    edits[0]->setReadOnly(!isNew);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        for (int i = 0; i < 6; ++i) *fields[i] = edits[i]->text().trimmed();
        if (isNew ? ws_.addTeam(t) : ws_.updateTeam(t)) dialog.accept();
        else QMessageBox::warning(&dialog, "تعذر الحفظ", ws_.error());
    });
    return dialog.exec() == QDialog::Accepted;
}
void TeamsPage::addTeam() {
    Team t;
    if (edit(t, true)) { refresh(); emit changed(); }
}
void TeamsPage::editTeam() {
    for (Team t : ws_.teams())
        if (t.id == selectedTeam()) {
            if (edit(t, false)) { refresh(); emit changed(); }
            return;
        }
}
void TeamsPage::removeTeam() {
    const QString id = selectedTeam();
    if (id.isEmpty() || QMessageBox::question(this, "حذف", "حذف الفريق وقائمته؟ (اللاعبين نفسهم هيفضلوا)") != QMessageBox::Yes) return;
    if (!ws_.removeTeam(id)) QMessageBox::warning(this, "تعذر الحذف", ws_.error());
    refresh();
    emit changed();
}
void TeamsPage::assignPlayer() {
    const QString team = selectedTeam();
    const auto players = ws_.players();
    if (team.isEmpty() || players.isEmpty()) {
        QMessageBox::information(this, "القائمة", "اختار فريق، ولازم يكون فيه لاعبين في صفحة اللاعبين.");
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle("لاعب في الفريق");
    auto *form = new QFormLayout(&dialog);
    auto *player = new QComboBox;
    for (const auto &p : players) player->addItem(p.name + " (" + p.id + ")", p.id);
    auto *shirt = new QSpinBox;
    shirt->setRange(1, 99);
    auto *role = new QComboBox;
    role->addItem("أساسي", "Starter");
    role->addItem("بديل", "Substitute");
    role->addItem("احتياطي", "Reserve");
    // Show current shirt/role, or the first free number for a new player.
    const auto load = [&] {
        const auto squad = ws_.squad(team);
        QSet<int> used;
        for (const auto &s : squad) {
            if (s.playerId == player->currentData().toString()) {
                shirt->setValue(s.shirt);
                role->setCurrentIndex(role->findData(s.role));
                return;
            }
            used << s.shirt;
        }
        int n = 1;
        while (n < 99 && used.contains(n)) ++n;
        shirt->setValue(n);
    };
    connect(player, &QComboBox::currentIndexChanged, &dialog, load);
    const int current = player->findData(Ui::selectedKeys(squad_).value(0));
    if (current >= 0) player->setCurrentIndex(current);
    load();
    form->addRow("اللاعب", player);
    form->addRow("رقم القميص", shirt);
    form->addRow("الدور", role);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (ws_.assign(team, player->currentData().toString(), shirt->value(), role->currentData().toString())) dialog.accept();
        else QMessageBox::warning(&dialog, "تعذر الحفظ", ws_.error());
    });
    if (dialog.exec() == QDialog::Accepted) { refreshSquad(); emit changed(); }
}
void TeamsPage::unassignPlayer() {
    const QString player = Ui::selectedKeys(squad_).value(0);
    if (player.isEmpty() || QMessageBox::question(this, "إزالة", "إزالة اللاعب من الفريق؟") != QMessageBox::Yes) return;
    if (!ws_.unassign(selectedTeam(), player)) QMessageBox::warning(this, "تعذر", ws_.error());
    refreshSquad();
    emit changed();
}
