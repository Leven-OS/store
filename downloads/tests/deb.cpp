// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "deb.h"
#include <QElapsedTimer>
#include <QFileInfo>
#include <QTest>

using namespace Qt::StringLiterals;

class DebTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void listing()
    {
        const auto p = Deb::fromListing(u"Inst libccid (1.7.1-1 Ubuntu:26.04/resolute [amd64])\nInst libibus-1.0-5 [1.5.34~rc2-1] (1.5.34~rc2-1ubuntu0.1 Ubuntu:26.04 [amd64])\nRemv kwin-wayland:amd64 [6.6]\nInst eobcanka (3.5.2 local-deb [amd64])\nConf eobcanka (3.5.2 local-deb [amd64])\n"_s, u"eobcanka"_s);
        QCOMPARE(p.error, QString());
        // Upgrading what is installed is not an extra download
        QCOMPARE(p.newer, QStringList{u"libccid"_s});
        QCOMPARE(p.willVanish, QStringList{u"kwin-wayland"_s});
        QVERIFY(p.critical && !p.replacesSystem);
        QVERIFY(Deb::fromListing(u"Inst sudo [1.9] (99 local-deb [amd64])"_s, u"sudo"_s).replacesSystem);
        QVERIFY(!Deb::fromListing(u"Inst hra (1 local-deb [amd64])\nRemv stara-hra [1]"_s, u"hra"_s).critical);
        // apt writes a purge differently from a removal
        QCOMPARE(Deb::fromListing(u"Purg hra [1]\nPurg kwin-wayland:amd64 [6.6]"_s, {}).willVanish, (QStringList{u"hra"_s, u"kwin-wayland"_s}));
        QCOMPARE(Deb::fromListing(u"The following packages have unmet dependencies:\n x : Depends: libstare1 but it is not installable"_s, u"x"_s).error, u"dependencies"_s);
        QCOMPARE(Deb::fromListing(u"E: Could not get lock"_s, u"x"_s).error, u"apt"_s);
    }
    void separated()
    {
        QCOMPARE(Deb::whyNot({u"/opt/viber/Viber"_s, u"/etc/cron.daily/google-chrome"_s, u"/usr/lib/systemd/user/x.service"_s}, {u"libc6"_s}), QString());
        QCOMPARE(Deb::whyNot({u"/lib/systemd/system/vpn.service"_s}, {}), u"service"_s);
        QCOMPARE(Deb::whyNot({u"/usr/lib/udev/rules.d/60-x.rules"_s, u"/lib/systemd/system/x.service"_s}, {}), u"driver"_s);
        QCOMPARE(Deb::whyNot({u"/opt/x/x"_s}, {u"pcscd"_s}), u"service"_s);
        QCOMPARE(Deb::whyNot({u"/etc/pam.d/x"_s}, {}), u"greeter"_s);
    }
    // Real packages: LEVEN_DEB="a.deb b.deb"
    void realOnes()
    {
        const auto files = qEnvironmentVariable("LEVEN_DEB").split(u' ', Qt::SkipEmptyParts);
        for (const auto &s : files) {
            QElapsedTimer t;
            t.start();
            const auto p = Deb::read(s);
            const auto reading = t.restart();
            const auto plan = Deb::plan(s, p.name);
            qInfo().noquote() << QFileInfo(s).fileName() << "|" << p.error << p.label << p.version << "| proc:" << p.proc << "primo:" << p.directly << "ikona:" << p.icon.size() << "|" << reading << "ms, plan" << t.elapsed() << "ms" << plan.error << plan.newer << plan.willVanish;
            for (const auto &x : p.entries)
                qInfo().noquote() << "    " << x.label << x.launcher << x.program << x.arguments << x.code;
        }
    }
};
QTEST_GUILESS_MAIN(DebTest)
#include "deb.moc"
