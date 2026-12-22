#pragma once
#include <QString>
#include <QVector>
#include <atomic>
#include <functional>

struct ScanEntry { QString path, type, sha256; qint64 size{0}; };
struct ScanResult { QVector<ScanEntry> files; int unreadable{0}; bool cancelled{false}; };

// Read-only: files are only ever opened with QIODevice::ReadOnly.
namespace Scanner {
QString detect(const QByteArray &header);
ScanResult scan(const QString &root, bool hash, const std::atomic_bool &cancel,
                const std::function<void(int)> &progress = {});
}
