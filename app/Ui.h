#pragma once
#include <QHeaderView>
#include <QTableWidget>

namespace Ui {
inline QTableWidget *table(const QStringList &headers, const QString &name) {
    auto *t = new QTableWidget(0, headers.size());
    t->setObjectName(name);
    t->setHorizontalHeaderLabels(headers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->verticalHeader()->hide();
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setAlternatingRowColors(true);
    return t;
}
inline void addRow(QTableWidget *t, const QVariantList &cells) {
    const int row = t->rowCount();
    t->insertRow(row);
    for (int c = 0; c < cells.size(); ++c) {
        auto *item = new QTableWidgetItem;
        item->setData(Qt::DisplayRole, cells[c]); // numbers sort as numbers
        t->setItem(row, c, item);
    }
}
inline QStringList selectedKeys(const QTableWidget *t) {
    QStringList keys;
    for (const auto &index : t->selectionModel()->selectedRows()) keys << t->item(index.row(), 0)->text();
    return keys;
}
}
