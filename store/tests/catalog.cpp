// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "catalog.h"
#include <QBuffer>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

static const char *XML = R"(<?xml version="1.0" encoding="UTF-8"?>
<components version="0.8" origin="flatpak">
 <component type="desktop-application"><id>org.x.Skener.desktop</id><name>Scanner</name><name xml:lang="de">Leser</name><name xml:lang="cs">Čtečka stránek</name>
  <summary>Scan pages</summary><summary xml:lang="cs">Skenuje stránky</summary><summary xml:lang="de">Seiten</summary>
  <description xml:lang="be"><p>azbuka</p></description><description><p>English</p></description><description xml:lang="cs"><p>První   řádek
   pokračuje.</p><ul><li>Jedna</li><li>Dvě</li></ul></description>
  <developer id="x"><name>Autor</name><name xml:lang="ar">جيد</name></developer>
  <icon type="cached" width="64">org.x.Skener.png</icon><categories><category>Office</category><category>Scanning</category></categories>
  <keywords><keyword>paper</keyword><keyword xml:lang="cs">papír</keyword><keyword xml:lang="de">Papier</keyword></keywords>
  <screenshots><screenshot><image width="600" height="300">https://a/2</image></screenshot>
   <screenshot type="default"><image width="224" height="100">https://a/m</image><image width="752" height="400">https://a/s</image><image width="1248" height="700">https://a/v</image><image width="3000" height="1">http://nezabezpecene</image></screenshot></screenshots>
  <url type="homepage">https://x.org</url><url type="bugtracker">https://b</url>
  <releases><release type="development" version="3b"/><release version="2.1" timestamp="1700000000"><description><p>New</p></description><description xml:lang="cs"><p>Nové</p></description></release><release version="1"/></releases>
  <bundle type="flatpak" runtime="r">app/org.x.Skener/x86_64/stable</bundle>
  <custom><value key="flathub::verification::verified">true</value></custom></component>
 <component type="desktop-application"><id>org.x.Vadny</id><name>Vadný <b>zápis</b></name><bundle type="flatpak">nesmysl</bundle></component>
 <component type="addon"><id>org.x.Doplnek</id><name>Doplněk</name><bundle type="flatpak">runtime/a/b/stable</bundle></component>
 <component type="desktop"><id>org.x.Papir</id><name>Papír</name><summary>Paper toy</summary><categories><category>Game</category></categories><bundle type="flatpak">app/org.x.Papir/x86_64/stable</bundle></component>
 <component type="desktop-application"><id>org.x.Beta</id><name>Beta</name><bundle type="flatpak">app/org.x.Beta/x86_64/beta</bundle></component>
</components>)";

class CatalogTest : public QObject
{
    Q_OBJECT
    static QList<Entry> data(const QString &language = u"cs"_s)
    {
        QByteArray b(XML);
        QBuffer f(&b);
        f.open(QIODevice::ReadOnly);
        return Catalog::read(f, language, {});
    }
private Q_SLOTS:
    void reading()
    {
        const auto v = data();
        QCOMPARE(v.size(), 2); // broken, addon and pre-release are skipped, reading continues after them
        const Entry &p = v[0];
        QCOMPARE(p.id, u"org.x.Skener"_s);
        QCOMPARE(p.label, u"Čtečka stránek"_s);
        QCOMPARE(p.original, u"Scanner"_s);
        QCOMPARE(p.summary, u"Skenuje stránky"_s);
        QCOMPARE(p.description, u"První řádek pokračuje.\n• Jedna\n• Dvě"_s);
        QCOMPARE(p.author, u"Autor"_s);
        QVERIFY(p.verified && p.translated);
        QCOMPARE(p.words, QStringList({u"paper"_s, u"papír"_s}));
        QCOMPARE(p.frames.size(), 2);
        QCOMPARE(p.frames[0].big, u"https://a/v"_s);
        QCOMPARE(p.frames[0].preview, u"https://a/s"_s);
        QCOMPARE(p.web, u"https://x.org"_s);
        QCOMPARE(p.version, u"2.1"_s);
        QCOMPARE(p.whatsNew, u"Nové"_s);
        QCOMPARE(p.released, 1700000000);
        QVERIFY(!v[1].verified && !v[1].translated);
        QCOMPARE(data(u"en"_s)[0].description, u"English"_s);
    }
    void searching()
    {
        const Catalog k(data());
        QCOMPARE(k.search(u"ctecka"_s, {}).value(0)->id, u"org.x.Skener"_s);
        QCOMPARE(k.search(u"SCANN"_s, {}).value(0)->id, u"org.x.Skener"_s);
        const auto v = k.search(u"papir"_s, {});
        QCOMPARE(v.size(), 2);
        QCOMPARE(v[0]->id, u"org.x.Papir"_s);
        QCOMPARE(k.search(u"stránky skenuje"_s, {}).size(), 1);
        QVERIFY(k.search(u"  "_s, {}).isEmpty());
        QVERIFY(k.search(u"nic takového"_s, {}).isEmpty());
        QCOMPARE(k.partition({u"Office"_s}).size(), 1);
        QVERIFY(k.partition({u"Office"_s}, {u"Scanning"_s}).isEmpty());
        QVERIFY(k.find(u"org.x.Papir"_s) && !k.find(u"org.x.Beta"_s));
    }
    void thumbnail()
    {
        QTemporaryDir d;
        QDir(d.path()).mkpath(u"z"_s);
        const QString z = d.path() + "/z"_L1, m = d.path() + "/m/seznam"_L1;
        const auto write = [](const QString &destination, const QByteArray &co) { QFile f(destination); QVERIFY(f.open(QIODevice::WriteOnly)); f.write(co); };
        QVERIFY(Catalog::load(z, m, u"cs"_s).blank());
        write(z + "/appstream.xml"_L1, XML);
        QCOMPARE(Catalog::load(z, m, u"cs"_s).count(), 2);
        QVERIFY(QFile::exists(m));
        {
            const Catalog k = Catalog::load(z, m, u"cs"_s);
            const Entry *p = k.find(u"org.x.Skener"_s);
            QVERIFY(p->description.isEmpty() && p->frames.isEmpty() && p->hasShots);
            QCOMPARE(k.whole_word(*p).frames.size(), 2);
            QCOMPARE(k.whole_word(*p).description, u"První řádek pokračuje.\n• Jedna\n• Dvě"_s);
            // List downloaded again meanwhile, the open window keeps reading its own
            QFile::remove(m);
            QCOMPARE(k.whole_word(*p).frames.size(), 2);
            QVERIFY(!Catalog::load(z, m, u"cs"_s).blank());
        }
        QCOMPARE(Catalog::load(z, m, u"en"_s).find(u"org.x.Skener"_s)->label, u"Scanner"_s);
        QFile::remove(z + "/appstream.xml"_L1);
        QCOMPARE(Catalog::load(z, m, u"cs"_s).count(), 2); // without a source the last known one applies
        write(m, "poškozeno");
        QVERIFY(Catalog::load(z, m, u"cs"_s).blank());
        write(z + "/appstream.xml"_L1, XML);
        QCOMPARE(Catalog::load(z, m, u"cs"_s).count(), 2);
    }
    // Real list, only if the computer has it: KATALOG=<active folder>
    void real()
    {
        const QString z = qEnvironmentVariable("KATALOG");
        if (z.isEmpty())
            QSKIP("no real list");
        QTemporaryDir d;
        QElapsedTimer c;
        c.start();
        const Catalog k = Catalog::load(z, d.path() + "/s"_L1, u"cs"_s);
        const auto reading = c.restart();
        const Catalog k2 = Catalog::load(z, d.path() + "/s"_L1, u"cs"_s);
        const auto again = c.restart();
        for (const auto &q : {u"photoshop"_s, u"krita"_s, u"skenovani"_s, u"video"_s, u"word"_s}) {
            QStringList n;
            for (const auto *p : k2.search(q, {}, 6))
                n << p->label;
            qInfo().noquote() << q << "→" << n.join(", "_L1);
        }
        for (const auto &q : {u"org.kde.krita"_s, u"org.videolan.VLC"_s, u"com.valvesoftware.Steam"_s}) {
            QStringList n;
            for (const auto *p : k2.similar(q, {u"org.gimp.GIMP"_s}, 6))
                n << p->label;
            qInfo().noquote() << "jako" << q << "→" << n.join(", "_L1);
        }
        for (const auto *p : k2.similar(u"com.valvesoftware.Steam"_s, {}, 10000))
            QVERIFY(p->id != "com.heroicgameslauncher.hgl"_L1);
        QCOMPARE(k2.search(u"heroic"_s, {}, 1).value(0)->id, u"com.heroicgameslauncher.hgl"_s);
        int withoutIcon = 0, withoutShot = 0;
        for (const auto *p : k2.partition({u"Office"_s, u"Game"_s, u"Graphics"_s, u"AudioVideo"_s, u"Network"_s}))
            withoutIcon += p->icon.isEmpty(), withoutShot += !p->hasShots;
        qInfo() << "apps" << k.count() << "read" << reading << "ms, again" << again << "ms, 5 searches" << c.elapsed() << "ms, thumbnail" << QFileInfo(d.path() + "/s"_L1).size() / 1024 << "kB, no icon" << withoutIcon << "no screenshots" << withoutShot;
        QVERIFY(k.count() > 3000 && k2.count() == k.count());
    }
};
QTEST_GUILESS_MAIN(CatalogTest)
#include "catalog.moc"
