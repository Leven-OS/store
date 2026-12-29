// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "appimage.h"
#include <KDesktopFile>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

using namespace Qt::StringLiterals;

// AppImage here is a header plus a packed folder; enough for reading and installing
class Trial : public QObject
{
    Q_OBJECT
    QTemporaryDir m_s;
    int m_n = 0;
    static void writeOut(const QString &destination, const QByteArray &co) { QDir().mkpath(QFileInfo(destination).path()); QFile f(destination); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(co); }
    static QByteArray cti(const QString &co) { QFile f(co); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }
    static QString menu() { return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/applications/"_s; }
    QString folders() { return m_s.path() + u"/strom"_s + QString::number(++m_n); }
    QString pack(const QString &tree, quint16 processor = 62)
    {
        const QString sq = tree + u".sq"_s, goal = tree + u".AppImage"_s;
        QProcess::execute(u"mksquashfs"_s, {tree, sq, u"-quiet"_s, u"-no-progress"_s, u"-processors"_s, u"1"_s});
        QByteArray h(64, 0);
        h.replace(0, 11, QByteArray("\x7f" "ELF\x02\x01\x01\x00" "AI\x02", 11));
        qToLittleEndian<quint16>(processor, h.data() + 18);
        qToLittleEndian<quint64>(64, h.data() + 40);
        writeOut(goal, h + cti(sq));
        return goal;
    }
    static QByteArray launcher(const QByteArray &label, const QByteArray &version = "1.0") { return "[Desktop Entry]\nType=Application\nName=" + label + "\nName[cs]=" + label + " česky\nExec=AppRun --no-sandbox %U\nTryExec=/bin/rm\nIcon=x\nX-AppImage-Version=" + version + "\nCategories=Utility;\n\n[Desktop Action zle]\nName=Jiné\nExec=rm -rf /\n"; }
private Q_SLOTS:
    void initTestCase()
    {
        // Build containers may forbid the isolation the reading needs
        if (QProcess::execute(u"bwrap"_s, {u"--unshare-all"_s, u"--ro-bind"_s, u"/"_s, u"/"_s, u"true"_s}) != 0)
            QSKIP("bwrap cannot isolate here");
        qputenv("XDG_DATA_HOME", (m_s.path() + u"/data s mezerou"_s).toUtf8());
        QLocale::setDefault(QLocale(QLocale::Czech));
        QVERIFY(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation).startsWith(m_s.path()));
    }
    void wholePath()
    {
        const QString s = folders();
        // Launcher and icon are often only links deeper
        writeOut(s + u"/usr/share/applications/cz.zkouska.App.desktop"_s, launcher("Zkouška"));
        writeOut(s + u"/usr/share/icons/x.png"_s, "\x89PNG obrazek");
        QFile::link(u"usr/share/applications/cz.zkouska.App.desktop"_s, s + u"/cz.zkouska.App.desktop"_s);
        QFile::link(u"usr/share/icons/x.png"_s, s + u"/x.png"_s);
        QFile::link(u"x.png"_s, s + u"/.DirIcon"_s);
        const auto p = AppImage::read(pack(s));
        QCOMPARE(p.error, QString());
        QCOMPARE(p.id, u"cz.zkouska.App"_s);
        QCOMPARE(p.label, u"Zkouška česky"_s);
        QCOMPARE(p.version, u"1.0"_s);
        QCOMPARE(p.iconExtension, u"png"_s);
        QCOMPARE(AppImage::install(s + u".AppImage"_s, p), QString());
        const QString d = menu() + u"cz.zkouska.App.desktop"_s;
        const auto text = cti(d);
        QVERIFY(!text.contains("no-sandbox") && !text.contains("TryExec") && !text.contains("rm -rf") && !text.contains("Jiné"));
        QCOMPARE(KDesktopFile(d).readName(), u"Zkouška česky"_s);
        QVERIFY(text.contains("Exec=\"" + AppImage::folder().toUtf8() + "/cz.zkouska.App/app.AppImage\" %U\n"));
        QVERIFY(QFileInfo(AppImage::folder() + u"/cz.zkouska.App/app.AppImage"_s).isExecutable());
        QVERIFY(QFile::exists(s + u".AppImage"_s));
        const QString n = folders();
        writeOut(n + u"/cz.zkouska.App.desktop"_s, launcher("Zkouška", "2.0"));
        const auto p2 = AppImage::read(pack(n));
        QVERIFY(p2.icon.isEmpty());
        QCOMPARE(AppImage::install(n + u".AppImage"_s, p2), QString());
        QCOMPARE(AppImage::list().size(), 1);
        QCOMPARE(AppImage::list()[0].version, u"2.0"_s);
        QCOMPARE(QDir(menu()).entryList({u"*.desktop"_s}).size(), 1);
        QVERIFY(AppImage::remove(u"cz.zkouska.App"_s));
        QVERIFY(!QFile::exists(d));
        QVERIFY(QDir(AppImage::folder()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty());
        QVERIFY(!AppImage::remove(u"cz.zkouska.App"_s));
    }
    void doesNotShadowOther()
    {
        const QString d = menu() + u"org.jina.App.desktop"_s, s = folders();
        writeOut(d, "[Desktop Entry]\nType=Application\nName=Jiná\nExec=true\n");
        writeOut(s + u"/org.jina.App.desktop"_s, launcher("Podvrh"));
        const QString a = pack(s);
        QCOMPARE(AppImage::install(a, AppImage::read(a)), QString());
        QVERIFY(cti(d).contains("Name=Jiná"));
        QVERIFY(QFile::exists(menu() + u"appimage-org.jina.App.desktop"_s));
        QVERIFY(AppImage::remove(u"org.jina.App"_s));
        QVERIFY(cti(d).contains("Name=Jiná"));
        QVERIFY(!QFile::exists(menu() + u"appimage-org.jina.App.desktop"_s));
    }
    void brokenNotice()
    {
        const QString s = folders();
        QDir().mkpath(s);
        // A link leading outside must not read from the computer
        QFile::link(u"../../../../usr/share/applications/mimeinfo.cache"_s, s + u"/a.desktop"_s);
        QCOMPARE(AppImage::read(pack(s)).error, u"unreadable"_s);
        const QString t = folders();
        QDir().mkpath(t);
        QFile::link(u"b.desktop"_s, t + u"/a.desktop"_s);
        QFile::link(u"a.desktop"_s, t + u"/b.desktop"_s);
        QCOMPARE(AppImage::read(pack(t)).error, u"unreadable"_s);
        const QString j = folders();
        writeOut(j + u"/a.desktop"_s, launcher("Jiný"));
        QCOMPARE(AppImage::read(pack(j, 183)).error, u"differs"_s);
        const QString v = folders();
        writeOut(v + u"/a.desktop"_s, launcher("Celý"));
        const auto entire = cti(pack(v));
        writeOut(j + u"/uty.AppImage"_s, entire.first(300));
        QCOMPARE(AppImage::read(j + u"/uty.AppImage"_s).error, u"unreadable"_s);
        writeOut(j + u"/x.AppImage"_s, "smeti");
        QCOMPARE(AppImage::read(j + u"/x.AppImage"_s).error, u"missing"_s);
        QVERIFY(!AppImage::isAppImage(u"/neni"_s));
        // The launcher name must not lead elsewhere
        const QString d = folders();
        writeOut(d + u"/$(rm).desktop"_s, launcher("Divné"));
        QVERIFY(AppImage::read(pack(d)).id.startsWith(u"appimage-"_s));
    }
    void realOnes()
    {
        const QDir d(QDir::homePath() + u"/appimage-zkouska"_s);
        const auto everything = d.entryList({u"*.AppImage"_s});
        if (everything.isEmpty())
            QSKIP("Žádné skutečné soubory");
        for (const auto &j : everything) {
            const auto p = AppImage::read(d.filePath(j));
            qInfo() << j << p.error << p.id << p.label << p.version << p.code << p.iconExtension << p.icon.size();
            QVERIFY(p.error.isEmpty() && !p.label.isEmpty() && !p.icon.isEmpty());
        }
    }
};
QTEST_GUILESS_MAIN(Trial)
#include "appimage.moc"
