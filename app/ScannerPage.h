#pragma once
#include "../core/Scanner.h"
#include <QWidget>
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QThread;

class ScannerPage : public QWidget {
    Q_OBJECT
public:
    explicit ScannerPage(QWidget *parent = nullptr);
    ~ScannerPage() override;
    void start(const QString &folder);
    bool isScanning() const { return thread_ != nullptr; }
private:
    void finished(const ScanResult &result);
    void exportReport();
    QLineEdit *folder_{};
    QCheckBox *hash_{};
    QPushButton *scan_{};
    QPushButton *stop_{};
    QPushButton *export_{};
    QLabel *status_{};
    QTableWidget *table_{};
    QThread *thread_{};
    std::atomic_bool cancel_{false};
    ScanResult result_;
};
