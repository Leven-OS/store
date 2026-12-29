// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "bundle.h"
#include "flatpakref.h"
#include <QDir>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

using namespace Qt::StringLiterals;

class Trial : public QObject
{
    Q_OBJECT
    QTemporaryDir m_t;
    QString writeOut(const QString &name, const QByteArray &co)
    {
        const QString c = m_t.filePath(name);
        QFile f(c);
        return f.open(QIODevice::WriteOnly) && f.write(co) == co.size() ? c : QString();
    }
    QString deb(const QString &name, const QByteArray &bundle)
    {
        const QDir d(m_t.filePath(name + u".d"_s));
        d.mkpath(u"DEBIAN"_s);
        QFile f(d.filePath(u"DEBIAN/control"_s));
        if (!f.open(QIODevice::WriteOnly))
            return {};
        f.write("Package: " + bundle + "\nVersion: 1.0\nArchitecture: all\nMaintainer: Z <z@example.org>\nDescription: Zkouska\n");
        f.close();
        const QString c = m_t.filePath(name);
        return QProcess::execute(u"dpkg-deb"_s, {u"-b"_s, d.path(), c}) == 0 ? c : QString();
    }
private Q_SLOTS:
    void debTellsItsName()
    {
        // Build containers may forbid the isolation the reading needs
        if (QProcess::execute(u"bwrap"_s, {u"--unshare-all"_s, u"--ro-bind"_s, u"/"_s, u"/"_s, u"true"_s}) != 0)
            QSKIP("bwrap cannot isolate here");
        // The file name lies, the content decides
        const auto p = Bundle::read(deb(u"viber.deb"_s, "google-chrome-stable"));
        QCOMPARE(p.kind, u"deb"_s);
        QCOMPARE(p.name, u"google-chrome-stable"_s);
    }
    void rpm()
    {
        QByteArray h("\xed\xab\xee\xdb\x03\x00\x00\x00\x00\x01", 10);
        h += QByteArray("google-chrome-stable-159.0.8154.112-1").leftJustified(66, '\0');
        QCOMPARE(Bundle::read(writeOut(u"a.rpm"_s, h + QByteArray(100, '\0'))).name, u"google-chrome-stable"_s);
        // An unterminated field is not read past
        QCOMPARE(Bundle::read(writeOut(u"b.rpm"_s, h.left(10) + QByteArray(300, 'x'))).name, QString());
    }
    void damagedOnes()
    {
        const auto p = Bundle::read(writeOut(u"uty.deb"_s, "!<arch>\ndebian-binary   smeti"));
        QCOMPARE(p.kind, u"deb"_s);
        QCOMPARE(p.name, QString());
        QCOMPARE(Bundle::read(writeOut(u"prazdny.deb"_s, "")).kind, u"deb"_s);
        QCOMPARE(Bundle::read(u"/neni.deb"_s).kind, QString());
        QCOMPARE(Bundle::read(writeOut(u"text.txt"_s, "ahoj")).kind, QString());
        QCOMPARE(Bundle::read(writeOut(u"x.apk"_s, "PK")).kind, u"phone"_s);
    }
    void flatpakref()
    {
        const auto r = FlatpakRef::read(writeOut(u"a.flatpakref"_s, "[Flatpak Ref]\nName=org.gimp.GIMP\nBranch=stable\nUrl=https://dl.flathub.org/repo/\nGPGKey=x\n"));
        QVERIFY(r.flathub);
        QCOMPARE(r.id, u"org.gimp.GIMP"_s);
        const auto c = FlatpakRef::read(writeOut(u"b.flatpakref"_s, "[Flatpak Ref]\nName=org.gimp.GIMP\nUrl=https://dl.flathub.org.podvod.cz/repo/\n"));
        QVERIFY(!c.flathub);
        QCOMPARE(c.origin, u"dl.flathub.org.podvod.cz"_s);
        QVERIFY(!FlatpakRef::read(writeOut(u"c.flatpakref"_s, "[Flatpak Ref]\nName=org.gimp.GIMP\nUrl=http://dl.flathub.org/repo/\n")).flathub);
        QCOMPARE(FlatpakRef::read(writeOut(u"d.flatpakref"_s, "[Flatpak Ref]\nName=../../etc\nUrl=https://dl.flathub.org/repo/\n")).id, QString());
        QCOMPARE(FlatpakRef::read(writeOut(u"e.flatpakref"_s, "[Neco]\nName=org.gimp.GIMP\n")).id, QString());
    }
};
QTEST_GUILESS_MAIN(Trial)
#include "bundle.moc"
