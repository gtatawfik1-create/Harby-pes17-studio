#include "ScannerPage.h"
#include "Ui.h"
#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QThread>
#include <QVBoxLayout>
#include <memory>

ScannerPage::ScannerPage(QWidget *parent) : QWidget(parent) {
    auto *layout = new QVBoxLayout(this);
    auto *bar = new QHBoxLayout;
    folder_ = new QLineEdit(QSettings().value("gameFolder").toString());
    folder_->setPlaceholderText("مجلد PES 2017 (مثلاً G:\\pes17)");
    auto *browse = new QPushButton("اختيار");
    scan_ = new QPushButton("فحص");
    stop_ = new QPushButton("إيقاف");
    export_ = new QPushButton("تصدير تقرير");
    stop_->setEnabled(false);
    export_->setEnabled(false);
    bar->addWidget(folder_, 1);
    for (auto *b : {browse, scan_, stop_, export_}) bar->addWidget(b);
    layout->addLayout(bar);
    hash_ = new QCheckBox("حساب SHA-256 (أبطأ بكتير مع ملفات CPK الكبيرة)");
    layout->addWidget(hash_);
    status_ = new QLabel("الفحص للقراءة فقط، ومش بيغير أي ملف.");
    layout->addWidget(status_);
    table_ = Ui::table({"الملف", "النوع", "الحجم (بايت)", "SHA-256"}, "filesTable");
    layout->addWidget(table_);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString p = QFileDialog::getExistingDirectory(this, "مجلد اللعبة", folder_->text());
        if (!p.isEmpty()) folder_->setText(QDir::toNativeSeparators(p));
    });
    connect(scan_, &QPushButton::clicked, this, [this] { start(folder_->text()); });
    connect(stop_, &QPushButton::clicked, this, [this] { cancel_ = true; });
    connect(export_, &QPushButton::clicked, this, &ScannerPage::exportReport);
}

ScannerPage::~ScannerPage() {
    cancel_ = true;
    if (thread_) thread_->wait(); // never destroy the page under a running scan
}

void ScannerPage::start(const QString &folder) {
    if (thread_) return;
    if (folder.trimmed().isEmpty() || !QDir(folder).exists()) {
        QMessageBox::warning(this, "الفحص", "المجلد غير موجود.");
        return;
    }
    QSettings().setValue("gameFolder", folder);
    cancel_ = false;
    scan_->setEnabled(false);
    stop_->setEnabled(true);
    export_->setEnabled(false);
    status_->setText("جاري الفحص...");
    const bool hash = hash_->isChecked();
    auto output = std::make_shared<ScanResult>();
    thread_ = QThread::create([this, folder, hash, output] {
        *output = Scanner::scan(folder, hash, cancel_, [this](int n) {
            QMetaObject::invokeMethod(this, [this, n] { status_->setText(QString("جاري الفحص... %1 ملف").arg(n)); });
        });
    });
    connect(thread_, &QThread::finished, this, [this, output] {
        thread_->deleteLater();
        thread_ = nullptr;
        finished(*output);
    });
    thread_->start();
}

void ScannerPage::finished(const ScanResult &result) {
    result_ = result;
    table_->setSortingEnabled(false);
    table_->setRowCount(0);
    for (const auto &e : result_.files) Ui::addRow(table_, {e.path, e.type, e.size, e.sha256});
    table_->setSortingEnabled(true);
    scan_->setEnabled(true);
    stop_->setEnabled(false);
    export_->setEnabled(!result_.files.isEmpty());
    status_->setText(QString("%1: %2 ملف، %3 تعذرت قراءته")
        .arg(result_.cancelled ? "اتوقف الفحص" : "اكتمل الفحص").arg(result_.files.size()).arg(result_.unreadable));
}

void ScannerPage::exportReport() {
    const QString path = QFileDialog::getSaveFileName(this, "تقرير الفحص", "scan.tsv", "TSV (*.tsv)");
    if (path.isEmpty()) return;
    QString text = "path\ttype\tsize\tsha256\n";
    for (const auto &e : result_.files)
        text += QStringList{e.path, e.type, QString::number(e.size), e.sha256}.join('\t') + '\n';
    QSaveFile file(path);
    const QByteArray data = text.toUtf8();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
        QMessageBox::warning(this, "تصدير", file.errorString());
}
