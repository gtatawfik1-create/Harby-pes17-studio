#include "Scanner.h"
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>

namespace Scanner {
QString detect(const QByteArray &h) {
    if (h.startsWith("CPK ")) return "CRIWARE CPK";
    if (h.startsWith("DDS ")) return "DDS texture";
    if (h.startsWith("\x89PNG\r\n\x1a\n")) return "PNG image";
    if (h.startsWith("PK\x03\x04")) return "ZIP container";
    if (h.startsWith("SQLite format 3")) return "SQLite database";
    if (h.startsWith("RIFF") && h.mid(8, 4) == "WAVE") return "WAVE audio";
    if (h.startsWith("MZ")) return "Windows executable";
    if (h.startsWith("<?xml")) return "XML";
    return "Unknown";
}

ScanResult scan(const QString &root, bool hash, const std::atomic_bool &cancel,
                const std::function<void(int)> &progress) {
    ScanResult result;
    const QDir base(root);
    if (root.trimmed().isEmpty() || !base.exists()) return result;
    QDirIterator it(root, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        if (cancel) { result.cancelled = true; break; }
        QFile file(it.next());
        ScanEntry e;
        e.path = base.relativeFilePath(file.fileName());
        e.size = file.size();
        if (!file.open(QIODevice::ReadOnly)) { e.type = "Unreadable"; ++result.unreadable; }
        else {
            e.type = detect(file.peek(16));
            if (hash) {
                QCryptographicHash h(QCryptographicHash::Sha256);
                while (!file.atEnd() && !cancel) {
                    const QByteArray chunk = file.read(1 << 20);
                    if (chunk.isEmpty()) break;
                    h.addData(chunk);
                }
                if (cancel) { result.cancelled = true; break; }
                if (file.error() == QFileDevice::NoError) e.sha256 = h.result().toHex();
                else ++result.unreadable;
            }
        }
        result.files.push_back(e);
        if (progress && result.files.size() % 50 == 0) progress(int(result.files.size()));
    }
    return result;
}
}
