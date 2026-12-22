#include "PlayersPage.h"
#include "Ui.h"
#include "../core/Csv.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSpinBox>
#include <QVBoxLayout>

PlayersPage::PlayersPage(Workspace &ws, QWidget *parent) : QWidget(parent), ws_(ws) {
    auto *layout = new QVBoxLayout(this);
    auto *bar = new QHBoxLayout;
    auto button = [&](const QString &text, void (PlayersPage::*slot)()) {
        auto *b = new QPushButton(text);
        bar->addWidget(b);
        connect(b, &QPushButton::clicked, this, slot);
    };
    button("إضافة لاعب", &PlayersPage::addPlayer);
    button("تعديل", &PlayersPage::editPlayer);
    button("حذف", &PlayersPage::removePlayers);
    button("مقارنة", &PlayersPage::compare);
    button("استيراد CSV", &PlayersPage::importCsv);
    button("تصدير CSV", &PlayersPage::exportCsv);
    layout->addLayout(bar);
    search_ = new QLineEdit;
    search_->setPlaceholderText("بحث بالاسم أو الرقم أو المركز");
    layout->addWidget(search_);
    table_ = Ui::table({"ID", "الاسم", "المركز", "العام", "الهجوم", "الدفاع", "السرعة", "اللياقة"}, "playersTable");
    layout->addWidget(table_);
    connect(search_, &QLineEdit::textChanged, this, &PlayersPage::refresh);
    connect(table_, &QTableWidget::cellDoubleClicked, this, &PlayersPage::editPlayer);
    refresh();
}

void PlayersPage::refresh() {
    table_->setSortingEnabled(false);
    table_->setRowCount(0);
    for (const auto &p : ws_.players(search_->text()))
        Ui::addRow(table_, {p.id, p.name, p.position, p.overall, p.attack, p.defense, p.speed, p.stamina});
    table_->setSortingEnabled(true);
}

// Keeps the dialog open until the record is saved, so typed data is never lost.
bool PlayersPage::edit(Player &p, bool isNew) {
    QDialog dialog(this);
    dialog.setWindowTitle(isNew ? "لاعب جديد" : "تعديل لاعب");
    auto *form = new QFormLayout(&dialog);
    auto *id = new QLineEdit(p.id);
    id->setReadOnly(!isNew);
    auto *name = new QLineEdit(p.name);
    auto *position = new QLineEdit(p.position);
    form->addRow("ID", id);
    form->addRow("الاسم", name);
    form->addRow("المركز", position);
    int *stats[] = {&p.overall, &p.attack, &p.defense, &p.speed, &p.stamina};
    const QStringList labels{"العام", "الهجوم", "الدفاع", "السرعة", "اللياقة"};
    QVector<QSpinBox *> boxes;
    for (int i = 0; i < 5; ++i) {
        auto *box = new QSpinBox;
        box->setRange(0, 100);
        box->setValue(*stats[i]);
        boxes << box;
        form->addRow(labels[i], box);
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        p.id = id->text().trimmed();
        p.name = name->text();
        p.position = position->text();
        for (int i = 0; i < 5; ++i) *stats[i] = boxes[i]->value();
        if (isNew ? ws_.addPlayer(p) : ws_.updatePlayer(p)) dialog.accept();
        else QMessageBox::warning(&dialog, "تعذر الحفظ", ws_.error());
    });
    return dialog.exec() == QDialog::Accepted;
}

void PlayersPage::addPlayer() {
    Player p;
    if (edit(p, true)) { refresh(); emit changed(); }
}
void PlayersPage::editPlayer() {
    const auto keys = Ui::selectedKeys(table_);
    Player p;
    if (keys.size() != 1 || !ws_.findPlayer(keys[0], &p)) return;
    if (edit(p, false)) { refresh(); emit changed(); }
}
void PlayersPage::removePlayers() {
    const auto keys = Ui::selectedKeys(table_);
    if (keys.isEmpty()) return;
    if (QMessageBox::question(this, "حذف", QString("حذف %1 لاعب من قاعدة البيانات وكل الفرق؟").arg(keys.size())) != QMessageBox::Yes) return;
    for (const auto &key : keys)
        if (!ws_.removePlayer(key)) { QMessageBox::warning(this, "تعذر الحذف", ws_.error()); break; }
    refresh();
    emit changed();
}
void PlayersPage::compare() {
    const auto keys = Ui::selectedKeys(table_);
    Player a, b;
    if (keys.size() != 2 || !ws_.findPlayer(keys[0], &a) || !ws_.findPlayer(keys[1], &b)) {
        QMessageBox::information(this, "مقارنة", "اختار لاعبين بالضبط (Ctrl + كليك).");
        return;
    }
    QString html = QString("<table cellpadding=6><tr><th></th><th>%1</th><th>%2</th></tr>")
                       .arg(a.name.toHtmlEscaped(), b.name.toHtmlEscaped());
    const auto row = [&](const QString &label, int x, int y) {
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td></tr>").arg(label).arg(x).arg(y);
    };
    row("العام", a.overall, b.overall); row("الهجوم", a.attack, b.attack); row("الدفاع", a.defense, b.defense);
    row("السرعة", a.speed, b.speed); row("اللياقة", a.stamina, b.stamina);
    QMessageBox::information(this, "مقارنة", html + "</table>");
}
void PlayersPage::importCsv() {
    const QString path = QFileDialog::getOpenFileName(this, "استيراد لاعبين", {}, "CSV (*.csv)");
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 20 * 1024 * 1024) {
        QMessageBox::warning(this, "استيراد", "تعذر قراءة الملف (الحد الأقصى 20 ميجا).");
        return;
    }
    if (QMessageBox::question(this, "استيراد", "اللاعبين اللي ليهم نفس الـ ID هيتحدثوا. تكمل؟") != QMessageBox::Yes) return;
    const auto report = Csv::importPlayers(ws_, QString::fromUtf8(file.readAll()));
    refresh();
    emit changed();
    QMessageBox::information(this, "استيراد", QString("تم: %1\nاتساب: %2\n%3")
        .arg(report.imported).arg(report.errors.size()).arg(report.errors.mid(0, 10).join('\n')));
}
void PlayersPage::exportCsv() {
    const QString path = QFileDialog::getSaveFileName(this, "تصدير لاعبين", "players.csv", "CSV (*.csv)");
    if (path.isEmpty()) return;
    QSaveFile file(path);
    const QByteArray data = "\xEF\xBB\xBF" + Csv::write(ws_.players()).toUtf8(); // BOM for Excel Arabic
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        QMessageBox::warning(this, "تصدير", file.errorString());
}
