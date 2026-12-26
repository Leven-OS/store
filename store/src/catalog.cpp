// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "catalog.h"
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QStandardPaths>
#include <QSysInfo>
#include <QSaveFile>
#include <QXmlStreamReader>

using namespace Qt::StringLiterals;

static constexpr quint32 VERSION = 0x4F420004;

static QDataStream &operator<<(QDataStream &s, const Shot &p) { return s << p.preview << p.big << p.breadth << p.tallness; }
static QDataStream &operator>>(QDataStream &s, Shot &p) { return s >> p.preview >> p.big >> p.breadth >> p.tallness; }
static QDataStream &operator<<(QDataStream &s, const Entry &p)
{
    return s << p.id << p.ref << p.label << p.original << p.summary << p.author << p.licence << p.icon << p.category << p.words << p.verified << p.translated << p.version << p.released << p.kde << p.hasShots;
}
static QDataStream &operator>>(QDataStream &s, Entry &p)
{
    return s >> p.id >> p.ref >> p.label >> p.original >> p.summary >> p.author >> p.licence >> p.icon >> p.category >> p.words >> p.verified >> p.translated >> p.version >> p.released >> p.kde >> p.hasShots;
}

QString Catalog::simplify(const QString &text)
{
    const QString r = text.normalized(QString::NormalizationForm_D);
    QString v;
    v.reserve(r.size());
    for (const QChar z : r)
        if (!z.isMark())
            v += z.toLower();
    return v;
}

// 0 = other language, 1 = no language, 2 = user's language
static int elementLanguage(const QXmlStreamReader &x, const QString &language)
{
    const auto j = x.attributes().value("http://www.w3.org/XML/1998/namespace"_L1, "lang"_L1);
    return j.isEmpty() ? 1 : j == language ? 2 : 0;
}

static QString paragraphs(QXmlStreamReader &x, const QString &language)
{
    QString v;
    int depth = 1;
    while (depth > 0 && !x.atEnd()) {
        x.readNext();
        if (x.isEndElement()) {
            --depth;
        } else if (x.isStartElement()) {
            const bool pt = x.name() == "li"_L1;
            if (pt || x.name() == "p"_L1) {
                const bool nas = elementLanguage(x, language) > 0;
                const QString t = x.readElementText(QXmlStreamReader::IncludeChildElements).simplified();
                if (nas && !t.isEmpty())
                    v += (v.isEmpty() ? ""_L1 : pt ? "\n"_L1 : "\n\n"_L1) + (pt ? u"• "_s : QString()) + t;
            } else {
                ++depth;
            }
        }
    }
    return v;
}

static QList<Shot> pictures(QXmlStreamReader &x, const QString &language)
{
    QList<Shot> v;
    bool hadMain = false;
    while (x.readNextStartElement()) {
        if (x.name() != "screenshot"_L1) {
            x.skipCurrentElement();
            continue;
        }
        const bool main = x.attributes().value("type"_L1) == "default"_L1;
        Shot s;
        int small_calendar = 0;
        while (x.readNextStartElement()) {
            const bool nas = x.name() == "image"_L1 && elementLanguage(x, language) > 0;
            const int w = x.attributes().value("width"_L1).toInt(), h = x.attributes().value("height"_L1).toInt();
            const QString u = x.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
            if (!nas || !u.startsWith("https://"_L1))
                continue;
            // Large about 1250 px is enough for the window, preview about 750
            if (s.big.isEmpty() || qAbs(w - 1250) < qAbs(s.breadth - 1250))
                s.big = u, s.breadth = w, s.tallness = h;
            if (s.preview.isEmpty() || qAbs(w - 750) < qAbs(small_calendar - 750))
                s.preview = u, small_calendar = w;
        }
        if (!s.big.isEmpty())
            // Some authors mark all as primary, then their order applies
            main && !hadMain ? v.prepend(s) : v.append(s);
            hadMain |= main;
    }
    return v.mid(0, 8);
}

QList<Entry> Catalog::read(QIODevice &xml, const QString &language, const QString &icons)
{
    QList<Entry> v;
    QSet<QString> uz;
    const auto picture = [&icons](const QString &id, const QString &name) -> QString {
        // Some apps have the icon under an older name with a suffix
        for (const QString &j : {name, id + ".png"_L1, id + ".desktop.png"_L1})
            for (const auto &s : {"/128x128/"_L1, "/flatpak/128x128/"_L1, "/64x64/"_L1})
                if (!j.isEmpty() && !j.contains(u'/') && QFileInfo::exists(icons + s + j))
                    return icons + s + j;
        return {};
    };
    QXmlStreamReader x(&xml);
    if (!x.readNextStartElement() || x.name() != "components"_L1)
        return {};
    while (x.readNextStartElement()) {
        const auto kind = x.attributes().value("type"_L1);
        if (x.name() != "component"_L1 || (kind != "desktop-application"_L1 && kind != "desktop"_L1)) {
            x.skipCurrentElement();
            continue;
        }
        Entry p;
        QString icon;
        int description = 0, summary = 0;
        while (x.readNextStartElement()) {
            const auto n = x.name();
            const int j = elementLanguage(x, language);
            if (n == "id"_L1) {
                p.id = x.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
            } else if (n == "name"_L1 && j) {
                const QString t = x.readElementText(QXmlStreamReader::SkipChildElements).simplified();
                if (j == 1)
                    p.original = t;
                if (j == 2 || p.label.isEmpty())
                    p.label = t;
            } else if (n == "summary"_L1 && j > summary) {
                p.summary = x.readElementText(QXmlStreamReader::SkipChildElements).simplified();
                summary = j;
            } else if (n == "description"_L1 && j > description) {
                p.description = paragraphs(x, language);
                description = j;
            } else if (n == "project_license"_L1) {
                p.licence = x.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
            } else if (n == "developer_name"_L1 && j && (j == 2 || p.author.isEmpty())) {
                p.author = x.readElementText(QXmlStreamReader::SkipChildElements).simplified();
            } else if (n == "developer"_L1) {
                while (x.readNextStartElement()) {
                    // Only names without language or in the user's language
                    if (const int dj = elementLanguage(x, language); x.name() == "name"_L1 && dj && (dj == 2 || p.author.isEmpty()))
                        p.author = x.readElementText(QXmlStreamReader::SkipChildElements).simplified();
                    else
                        x.skipCurrentElement();
                }
            } else if (n == "icon"_L1) {
                const bool ours = x.attributes().value("type"_L1) == "cached"_L1;
                const QString t = x.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
                if (ours && icon.isEmpty())
                    icon = t;
            } else if (n == "categories"_L1) {
                while (x.readNextStartElement())
                    p.category << x.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
            } else if (n == "keywords"_L1) {
                const bool whole = j > 0;
                while (x.readNextStartElement()) {
                    const bool nas = whole && elementLanguage(x, language) > 0;
                    const QString t = x.readElementText(QXmlStreamReader::SkipChildElements).simplified();
                    if (nas)
                        p.words << t;
                }
            } else if (n == "screenshots"_L1) {
                p.frames = pictures(x, language);
            } else if (n == "url"_L1 && x.attributes().value("type"_L1) == "homepage"_L1) {
                p.web = x.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
                if (!p.web.startsWith("https://"_L1) && !p.web.startsWith("http://"_L1))
                    p.web.clear();
            } else if (n == "releases"_L1) {
                while (x.readNextStartElement()) {
                    const auto a = x.attributes();
                    if (x.name() != "release"_L1 || !p.version.isEmpty() || a.value("type"_L1) == "development"_L1) {
                        x.skipCurrentElement();
                        continue;
                    }
                    p.version = a.value("version"_L1).toString();
                    p.released = a.value("timestamp"_L1).toLongLong();
                    int text = 0;
                    while (x.readNextStartElement()) {
                        if (const int r = elementLanguage(x, language); x.name() == "description"_L1 && r > text) {
                            p.whatsNew = paragraphs(x, language).left(4000);
                            text = r;
                        } else {
                            x.skipCurrentElement();
                        }
                    }
                }
            } else if (n == "bundle"_L1 && x.attributes().value("type"_L1) == "flatpak"_L1) {
                p.ref = x.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
            } else if (n == "custom"_L1 || n == "metadata"_L1) {
                while (x.readNextStartElement()) {
                    const bool authprompt = x.attributes().value("key"_L1) == "flathub::verification::verified"_L1;
                    if (x.readElementText(QXmlStreamReader::SkipChildElements).trimmed() == "true"_L1 && authprompt)
                        p.verified = true;
                }
            } else {
                x.skipCurrentElement();
            }
        }
        // App name is in the bundle ref, the id may have a .desktop suffix
        const QStringList segments = p.ref.split(u'/');
        if (segments.size() != 4 || segments[0] != "app"_L1 || segments[3] != "stable"_L1 || p.label.isEmpty() || uz.contains(segments[1]))
            continue;
        p.id = segments[1];
        uz.insert(p.id);
        p.translated = summary == 2;
        if (p.original.isEmpty())
            p.original = p.label;
        p.icon = picture(p.id, icon);
        p.hasShots = !p.frames.isEmpty();
        v << p;
    }
    return v;
}

Catalog::Catalog(QList<Entry> entries) : m_entries(std::move(entries))
{
    m_byId.reserve(m_entries.size());
    QHash<QString, QString> once;
    const auto sharedReason = [&once](QString &s) { s = *once.tryEmplace(s, s).iterator; };
    for (int i = 0; i < m_entries.size(); ++i) {
        Entry &p = m_entries[i];
        m_byId.insert(p.id, i);
        sharedReason(p.author);
        sharedReason(p.licence);
        for (QString &k : p.category) {
            sharedReason(k);
            ++m_inCategory[k];
        }
        p.searchName = simplify(p.label + u'\n' + p.original);
        p.searchField = simplify(p.words.join(u' ') + u' ' + p.summary + u' ' + p.author);
        p.words = {};
    }
}

Catalog Catalog::common(bool onlyFinished)
{
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation), between = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    // Tests substitute a real list and install from a local remote
    const QString trial = qEnvironmentVariable("LEVEN_TRIAL_LIST"), sourceRef = !trial.isEmpty() ? trial : data + "/flatpak/appstream/flathub/"_L1 + QSysInfo::currentCpuArchitecture() + "/active"_L1, destination = between + "/" PROJECT_ID "/store-list"_L1;
    return onlyFinished && !QFile::exists(destination) ? Catalog() : load(sourceRef, destination, QLocale().name().section(u'_', 0, 0));
}

Catalog Catalog::load(const QString &sourceRef, const QString &thumbnail, const QString &language)
{
    const QFileInfo xml(sourceRef + "/appstream.xml"_L1);
    // Flatpak files may be dated 1970; age is from the "active" link target and size
    const QString fingerprint = QFileInfo(sourceRef).canonicalFilePath() + u' ' + QString::number(xml.size()) + u' ' + language;
    const auto fromFiles = [&thumbnail, &fingerprint, sourceExists = xml.exists()]() -> Catalog {
        const QSharedPointer<QFile> f(new QFile(thumbnail));
        if (!f->open(QIODevice::ReadOnly))
            return Catalog();
        QDataStream s(f.get());
        s.setVersion(QDataStream::Qt_6_8);
        quint32 version = 0;
        QString saved;
        QList<Entry> p;
        s >> version;
        if (version == VERSION && (s >> saved, saved == fingerprint || !sourceExists)) {
            s >> p;
            if (s.status() == QDataStream::Ok && !p.isEmpty()) {
                Catalog k(std::move(p));
                k.m_file = f;
                k.m_detailed = f->pos();
                return k;
            }
        }
        return Catalog();
    };
    if (Catalog k = fromFiles(); !k.blank())
        return k;
    QFile f(xml.filePath());
    if (!f.open(QIODevice::ReadOnly))
        return Catalog();
    QList<Entry> p = read(f, language, sourceRef + "/icons"_L1);
    if (!p.isEmpty()) {
        QDir().mkpath(QFileInfo(thumbnail).path());
        QSaveFile u(thumbnail);
        if (u.open(QIODevice::WriteOnly)) {
            QDataStream s(&u);
            s.setVersion(QDataStream::Qt_6_8);
            QByteArray detailed;
            QDataStream t(&detailed, QIODevice::WriteOnly);
            t.setVersion(QDataStream::Qt_6_8);
            for (Entry &x : p) {
                x.kde = t.device()->pos();
                t << x.description << x.whatsNew << x.web << x.frames;
            }
            s << VERSION << fingerprint << p;
            if (s.status() == QDataStream::Ok && u.write(detailed) == detailed.size() && u.commit())
                if (Catalog k = fromFiles(); !k.blank())
                    return k;
        }
    }
    return Catalog(std::move(p));
}

Entry Catalog::whole_word(const Entry &p) const
{
    Entry c = p;
    if (m_file && p.kde >= 0 && m_file->seek(m_detailed + p.kde)) {
        QDataStream s(m_file.get());
        s.setVersion(QDataStream::Qt_6_8);
        s >> c.description >> c.whatsNew >> c.web >> c.frames;
    }
    return c;
}

const Entry *Catalog::find(const QString &id) const
{
    const auto i = m_byId.constFind(id);
    return i == m_byId.cend() ? nullptr : &m_entries[*i];
}

QList<const Entry *> Catalog::search(const QString &query, const QStringList &recommendedSize, int most) const
{
    const QString d = simplify(query).simplified();
    const QStringList words = d.split(u' ', Qt::SkipEmptyParts);
    if (words.isEmpty())
        return {};
    QList<std::pair<int, const Entry *>> v;
    for (const Entry &p : m_entries) {
        int body = 0;
        const QStringList titles = p.searchName.split(u'\n');
        for (const QString &n : titles)
            body = qMax(body, n == d ? 1000 : n.startsWith(d) ? 700 : n.contains(u' ' + d) ? 500 : 0);
        if (!body) {
            bool inTitle = true, anywhere = true;
            for (const QString &s : words) {
                const bool n = p.searchName.contains(s);
                inTitle &= n;
                anywhere &= n || p.searchField.contains(s);
            }
            body = inTitle ? 350 : anywhere ? 100 : 0;
        }
        if (!body)
            continue;
        body += (recommendedSize.contains(p.id) ? 150 : 0) + (p.verified ? 40 : 0) + (p.translated ? 20 : 0);
        v.append({body, &p});
    }
    std::stable_sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    QList<const Entry *> r;
    for (int i = 0; i < qMin(most, int(v.size())); ++i)
        r << v[i].second;
    return r;
}

QList<const Entry *> Catalog::similar(const QString &id, const QStringList &recommendedSize, int how_many) const
{
    const Entry *ja = find(id);
    if (!ja)
        return {};
    static const QStringList generic = {u"Qt"_s, u"GTK"_s, u"KDE"_s, u"GNOME"_s, u"Utility"_s, u"Core"_s, u"ConsoleOnly"_s};
    // Not offered by us, still found by search and category
    static const QStringList neverOffer = {u"com.heroicgameslauncher.hgl"_s};
    QList<std::pair<double, const Entry *>> v;
    for (const Entry &p : m_entries) {
        double body = 0;
        if (&p != ja && !neverOffer.contains(p.id))
            for (const QString &k : p.category)
                if (ja->category.contains(k) && !generic.contains(k))
                    body += 100.0 / (20 + m_inCategory.value(k));
        if (body > 0)
            v.append({body * (recommendedSize.contains(p.id) ? 3 : p.verified ? 1.3 : 1) * (p.translated ? 1.2 : 1), &p});
    }
    std::stable_sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    QList<const Entry *> r;
    for (int i = 0; i < qMin(how_many, int(v.size())); ++i)
        r << v[i].second;
    return r;
}

QList<const Entry *> Catalog::partition(const QStringList &category, const QStringList &without) const
{
    QList<const Entry *> v;
    const auto ma = [](const Entry &p, const QStringList &k) { return std::any_of(k.cbegin(), k.cend(), [&p](const QString &x) { return p.category.contains(x); }); };
    for (const Entry &p : m_entries)
        if (ma(p, category) && !ma(p, without))
            v << &p;
    const auto fontWeight = [](const Entry *p) { return (p->verified ? 2 : 0) + (p->translated ? 1 : 0) + (!p->hasShots ? -4 : 0); };
    std::stable_sort(v.begin(), v.end(), [&fontWeight](auto a, auto b) { return fontWeight(a) != fontWeight(b) ? fontWeight(a) > fontWeight(b) : a->label.localeAwareCompare(b->label) < 0; });
    return v;
}
