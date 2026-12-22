#include "app/MainWindow.h"
#include "app/ScannerPage.h"
#include "app/TeamsPage.h"
#include "app/Theme.h"
#include "core/Csv.h"
#include "core/Scanner.h"
#include <QtSql>
#include <QtTest>
#include <QtWidgets>

class Tests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    QString file(const QString &n) { return dir.filePath(n); }
    static void sql(const QString &path, const QStringList &statements) {
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", "setup");
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery q(db);
            for (const auto &s : statements) QVERIFY2(q.exec(s), qPrintable(q.lastError().text()));
        }
        QSqlDatabase::removeDatabase("setup");
    }
private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void playersAndTeams() {
        Workspace ws(file("a.sqlite"));
        QVERIFY2(ws.isOpen(), qPrintable(ws.error()));
        QVERIFY(ws.addPlayer({"p1", "Salah", "RW"}));
        QVERIFY(!ws.addPlayer({"p1", "Other", ""}));
        QVERIFY(!ws.addPlayer({"p2", "Bad", "", 101}));
        QVERIFY(ws.addPlayer({"p2", "Trezeguet", "LW"}));
        QVERIFY(!ws.updatePlayer({"nope", "x", ""}));
        QVERIFY(ws.addTeam({"t1", "Ahly", "", "", "", ""}));
        QVERIFY(!ws.addTeam({"t1", "Overwrite", "", "", "", ""}));
        QCOMPARE(ws.teams()[0].name, "Ahly");
        QVERIFY(ws.assign("t1", "p1", 10, "Starter"));
        QVERIFY(!ws.assign("t1", "p2", 10, "Starter"));
        QVERIFY(!ws.assign("t1", "ghost", 11, "Starter"));
        QVERIFY(ws.assign("t1", "p1", 7, "Reserve"));
        QCOMPARE(ws.squad("t1").size(), 1);
        QCOMPARE(ws.squad("t1")[0].shirt, 7);
        QVERIFY(ws.removePlayer("p1"));
        QCOMPARE(ws.count("squad"), 0);
        QVERIFY(ws.assign("t1", "p2", 1, "Starter"));
        QVERIFY(ws.removeTeam("t1"));
        QCOMPARE(ws.count("squad"), 0);
        QCOMPARE(ws.count("players"), 1);
        QVERIFY(ws.backupTo(file("backup.sqlite")));
        QVERIFY(!ws.backupTo(file("backup.sqlite")));
        QCOMPARE(Workspace(file("backup.sqlite")).count("players"), 1);
    }

    void csv() {
        Workspace ws(file("csv.sqlite"));
        const auto r = Csv::importPlayers(ws,
            "id,name,position,overall,attack,defense,speed,stamina\r\n"
            "1,\"Silva, Thiago \"\"TS\"\"\",CB,85,50,90,70,80\r\n"
            "2,أبو تريكة,AMF,88,90,40,75,80\n"
            "3,OldLayout,SomeTeam,CF,80,80,40,80,80\n"
            "4,Broken,CF,x,1,1,1,1\n5,Short\n");
        QCOMPARE(r.imported, 3);
        QCOMPARE(r.errors.size(), 2);
        Player p;
        QVERIFY(ws.findPlayer("1", &p));
        QCOMPARE(p.name, "Silva, Thiago \"TS\"");
        Workspace copy(file("csv2.sqlite"));
        QCOMPARE(Csv::importPlayers(copy, Csv::write(ws.players())).imported, 3);
        QCOMPARE(Csv::write(copy.players()), Csv::write(ws.players()));
        QVERIFY(Csv::write({{"9", "=HYPERLINK(1)", ""}}).contains("'=HYPERLINK"));
    }

    void legacyImport() {
        sql(file("old4.sqlite"), {
            "CREATE TABLE players(source_key TEXT PRIMARY KEY,name TEXT,team TEXT,position TEXT,overall INTEGER,attack INTEGER,defense INTEGER,speed INTEGER,stamina INTEGER,source_format TEXT)",
            "INSERT INTO players VALUES('1','A','T','CF',80,80,80,80,80,'CSV')"});
        sql(file("old5.sqlite"), {
            "CREATE TABLE teams(id TEXT PRIMARY KEY,name TEXT NOT NULL,short_name TEXT,country TEXT,league TEXT,stadium TEXT)",
            "CREATE TABLE squad(team_id TEXT,player_id TEXT,player_name TEXT,shirt INTEGER,role TEXT)",
            "INSERT INTO teams VALUES('t','Team','T','EG','L','S')",
            "INSERT INTO squad VALUES('t','1','A',9,'Starter')",
            "INSERT INTO squad VALUES('t','2','B',10,'Reserve')"});
        Workspace ws(file("new.sqlite"));
        int n = 0;
        QVERIFY2(ws.importLegacy(file("old4.sqlite"), &n), qPrintable(ws.error()));
        QCOMPARE(n, 1);
        QVERIFY2(ws.importLegacy(file("old5.sqlite"), &n), qPrintable(ws.error()));
        QCOMPARE(ws.count("players"), 2);
        QCOMPARE(ws.count("squad"), 2);
        QVERIFY(ws.importLegacy(file("old5.sqlite"), &n));
        QCOMPARE(n, 0);
        QVERIFY(!ws.importLegacy(file("missing"), &n));
        QFile junk(file("junk")); QVERIFY(junk.open(QIODevice::WriteOnly)); junk.write(QByteArray(200, 'x')); junk.close();
        QVERIFY(!ws.importLegacy(file("junk"), &n));
        QVERIFY(ws.addPlayer({"3", "C", ""}));
    }

    void scanner() {
        QDir().mkpath(file("game/dt"));
        const auto put = [&](const QString &n, const QByteArray &d) {
            QFile f(file("game/" + n)); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(d);
        };
        put("dt/a.cpk", "CPK data"); put("b.zip", QByteArray("PK\x03\x04", 4)); put("c.bin", "abc");
        std::atomic_bool cancel{false};
        auto r = Scanner::scan(file("game"), true, cancel);
        QCOMPARE(r.files.size(), 3);
        QStringList types;
        for (const auto &e : r.files) { types << e.type; QCOMPARE(e.sha256.size(), 64); }
        types.sort();
        QCOMPARE(types, (QStringList{"CRIWARE CPK", "Unknown", "ZIP container"}));
        cancel = true;
        QVERIFY(Scanner::scan(file("game"), false, cancel).cancelled);

        ScannerPage page;
        page.start(file("game"));
        QTRY_VERIFY(!page.isScanning());
        QCOMPARE(page.findChild<QTableWidget *>("filesTable")->rowCount(), 3);
    }

    void teamSelectionDoesNotCrash() {
        Workspace ws(file("gui.sqlite"));
        ws.addPlayer({"p", "Player", "CF"});
        ws.addTeam({"1", "Ahly", "", "", "", ""}); ws.addTeam({"2", "Zamalek", "", "", "", ""});
        ws.assign("1", "p", 10, "Starter");
        TeamsPage page(ws);
        auto *teams = page.findChild<QTableWidget *>("teamsTable");
        auto *squad = page.findChild<QTableWidget *>("squadTable");
        page.resize(900, 600); page.show();
        for (int row : {0, 1, 0}) {
            QTest::mouseClick(teams->viewport(), Qt::LeftButton, {}, teams->visualItemRect(teams->item(row, 1)).center());
        }
        QCOMPARE(teams->rowCount(), 2);
        QCOMPARE(squad->rowCount(), 1);
        page.refresh();
        QCOMPARE(squad->rowCount(), 1);
    }

    void dialogs() {
        Workspace ws(file("dlg.sqlite"));
        MainWindow w(ws);
        w.show();
        const auto click = [&](const QString &text) {
            for (auto *b : w.findChildren<QPushButton *>())
                if (b->text() == text) { b->click(); return; }
            QFAIL("button not found");
        };
        // Runs while the modal dialog is open: fill the text fields, then press Save.
        const auto fill = [](const QStringList &values) {
            QTimer::singleShot(100, [values] {
                auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                QVERIFY(d);
                QList<QLineEdit *> edits;
                for (auto *e : d->findChildren<QLineEdit *>())
                    if (!qobject_cast<QAbstractSpinBox *>(e->parentWidget()) && !qobject_cast<QComboBox *>(e->parentWidget())) edits << e;
                for (int i = 0; i < values.size(); ++i) edits[i]->setText(values[i]);
                d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
            });
        };
        fill({"7", "Dialog Player", "CF"}); click("إضافة لاعب");
        QCOMPARE(ws.count("players"), 1);
        fill({"9", "Dialog Team"}); click("إضافة فريق");
        QCOMPARE(ws.count("teams"), 1);
        auto *teams = w.findChild<QTableWidget *>("teamsTable");
        w.findChild<QTabWidget *>("tabs")->setCurrentIndex(2);
        QTest::mouseClick(teams->viewport(), Qt::LeftButton, {}, teams->visualItemRect(teams->item(0, 1)).center());
        fill({}); click("إضافة / تعديل لاعب");
        QCOMPARE(ws.count("squad"), 1);
        QCOMPARE(w.findChild<QTableWidget *>("squadTable")->rowCount(), 1);
    }

    void screenshots() {
        Workspace ws(file("shot.sqlite"));
        ws.addPlayer({"1", "محمد صلاح", "RWF", 90, 92, 45, 91, 85});
        ws.addPlayer({"2", "Player Two", "CB", 78, 50, 82, 70, 80});
        ws.addTeam({"1", "الأهلي", "AHL", "مصر", "الدوري المصري", "القاهرة"});
        ws.assign("1", "1", 10, "Starter");
        MainWindow w(ws);
        w.show();
        const QString out = qEnvironmentVariable("SHOTS");
        auto *tabs = w.findChild<QTabWidget *>("tabs");
        for (int i = 0; i < tabs->count(); ++i) {
            tabs->setCurrentIndex(i);
            if (i == 2) w.findChild<QTableWidget *>("teamsTable")->setCurrentCell(0, 0);
            QTest::qWait(50);
            if (!out.isEmpty()) QVERIFY(w.grab().save(out + QString("/tab%1.png").arg(i)));
        }
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setLayoutDirection(Qt::RightToLeft);
    app.setStyle("Fusion");
    app.setStyleSheet(kTheme);
    Tests t;
    return QTest::qExec(&t, argc, argv);
}
#include "tests.moc"
