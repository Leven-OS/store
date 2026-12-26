// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "bundle.h"
#include "flatpakref.h"
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace Bundle {
// Foreign data is read by dpkg-deb sandboxed, without network or write access
static QString debName(const QString &file)
{
    QProcess p;
    p.setStandardErrorFile(QProcess::nullDevice());
    p.start(u"bwrap"_s, {u"--unshare-all"_s, u"--die-with-parent"_s, u"--new-session"_s, u"--clearenv"_s, u"--ro-bind"_s, u"/usr"_s, u"/usr"_s, u"--symlink"_s, u"usr/lib"_s, u"/lib"_s, u"--symlink"_s, u"usr/lib64"_s, u"/lib64"_s,
                         u"--symlink"_s, u"usr/bin"_s, u"/bin"_s, u"--proc"_s, u"/proc"_s, u"--dev"_s, u"/dev"_s, u"--tmpfs"_s, u"/tmp"_s, u"--ro-bind"_s, file, u"/file"_s, u"/usr/bin/dpkg-deb"_s, u"--field"_s, u"/file"_s, u"Package"_s},
            QIODevice::ReadOnly);
    if (!p.waitForFinished(5000)) {
        p.kill();
        p.waitForFinished(1000);
        return {};
    }
    return QString::fromUtf8(p.read(200));
}

Description read(const QString &file)
{
    QFile f(file);
    const QFileInfo i(file);
    if (!i.isFile() || !f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray z = f.read(96);
    const QString suffix = i.suffix().toLower();
    static const QRegularExpression decentName(u"^[A-Za-z0-9][A-Za-z0-9+._-]{0,99}$"_s);
    const auto onlyKind = [](const QString &j) { return decentName.match(j).hasMatch() ? j : QString(); };
    if (z.startsWith("!<arch>\ndebian-binary"))
        return {u"deb"_s, onlyKind(debName(i.absoluteFilePath()).trimmed()), {}};
    if (z.size() == 96 && z.startsWith("\xed\xab\xee\xdb")) {
        // The header starts with name, version and release: zoom-7.3.0.7663-1
        const QString whole = QString::fromLatin1(z.constData() + 10, qsizetype(qstrnlen(z.constData() + 10, 66)));
        return {u"rpm"_s, onlyKind(whole.section(u'-', 0, -3)), {}};
    }
    if (suffix == "flatpakref"_L1) {
        const auto r = FlatpakRef::read(file);
        return {u"flatpakref"_s, r.id, r.origin};
    }
    static const QHash<QString, QString> byExtension{{u"deb"_s, u"deb"_s}, {u"rpm"_s, u"rpm"_s}, {u"snap"_s, u"snap"_s}, {u"apk"_s, u"phone"_s}, {u"dmg"_s, u"mac"_s}, {u"flatpak"_s, u"flatpak"_s}, {u"flatpakrepo"_s, u"flatpakrepo"_s},
        {u"msix"_s, u"windows"_s}, {u"appx"_s, u"windows"_s}, {u"msixbundle"_s, u"windows"_s}};
    return {byExtension.value(suffix), {}, {}};
}
}
