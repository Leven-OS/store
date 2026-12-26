// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QFile>
#include <QHash>
#include <QIODevice>
#include <QList>
#include <QSharedPointer>
#include <QStringList>

// Flathub app list: AppStream source read once and cached smaller; bad records skipped
struct Shot { QString preview, big; int breadth = 0, tallness = 0; };

struct Entry {
    QString id, ref;
    QString label, original;
    QString summary, description, author, licence, icon, web;
    QString version, whatsNew;
    qint64 released = 0;
    QStringList category, words;
    QList<Shot> frames;
    // Description, news, web and screenshots stay on disk; whole_word() adds them
    qint64 kde = -1;
    bool hasShots = false;
    bool verified = false, translated = false;
    QString searchField, searchName; // without diacritics, in memory only
};

class Catalog
{
public:
    // source: folder with appstream.xml and icons/; empty list = nothing readable
    static Catalog load(const QString &sourceRef, const QString &thumbnail, const QString &language);
    // List of this computer; onlyFinished = do not read the big source if no cache yet
    static Catalog common(bool onlyFinished = false);
    static QList<Entry> read(QIODevice &xml, const QString &language, const QString &icons);
    explicit Catalog(QList<Entry> entries = {});

    const QList<Entry> &everything() const { return m_entries; }
    bool blank() const { return m_entries.isEmpty(); }
    int count() const { return int(m_entries.size()); }
    Entry whole_word(const Entry &p) const;
    const Entry *find(const QString &id) const;
    // Best first: exact name, name start, name, keywords, description
    QList<const Entry *> search(const QString &query, const QStringList &recommendedSize, int most = 60) const;
    // Apps with any of the categories and none of the excluded
    QList<const Entry *> partition(const QStringList &category, const QStringList &without = {}) const;
    // Similar apps: the rarer the shared category, the closer
    QList<const Entry *> similar(const QString &id, const QStringList &recommendedSize, int how_many) const;
    static QString simplify(const QString &text);

private:
    QList<Entry> m_entries;
    // The open file stays valid even if a newer one replaces it
    QSharedPointer<QFile> m_file;
    qint64 m_detailed = 0;
    QHash<QString, int> m_byId, m_inCategory;
};
