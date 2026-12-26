// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "downloads.h"
#include "bundle.h"
#include "catalog.h"
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

static const QString SERVICE = QStringLiteral(PROJECT_ID ".Installation"), PATH = u"/Installation"_s;
static QDBusPendingCall invoke(const QString &method_name, const QVariantList &co = {})
{
    auto z = QDBusMessage::createMethodCall(SERVICE, PATH, SERVICE, method_name);
    z.setArguments(co);
    return QDBusConnection::sessionBus().asyncCall(z, 60'000);
}

Downloads::Downloads(const QString &file, const QString &unavailable, QObject *parent) : QObject(parent), m_file(file)
{
    m_queue.setMaxThreadCount(1);
    if (unavailable.startsWith("deb:"_L1)) {
        const auto p = Deb::find(unavailable.mid(4));
        m_unavailable = {{u"id"_s, unavailable}, {u"label"_s, p.label}, {u"icon"_s, p.icon()}, {u"deb"_s, true}};
        return;
    }
    if (!unavailable.isEmpty()) {
        const auto p = Windows::find(unavailable);
        m_unavailable = {{u"id"_s, p.id}, {u"label"_s, p.label}, {u"icon"_s, p.icon()}, {u"motor"_s, !Windows::hasEngine()}};
        return;
    }
    if (const QString suffix = QFileInfo(file).suffix().toLower(); suffix == "exe"_L1 || suffix == "msi"_L1) {
        readWindows();
        return;
    }
    if (!AppImage::isAppImage(file)) {
        const auto b = Bundle::read(file);
        if (b.kind.isEmpty())
            return;
        m_bundle = {{u"kind"_s, b.kind}, {u"name"_s, b.name}, {u"origin"_s, b.origin}};
        if (b.kind == "flatpakref"_L1 && !b.name.isEmpty())
            if (const auto k = Catalog::common(true); const auto *p = k.find(b.name))
                m_bundle.insert({{u"inStore"_s, p->id}, {u"label"_s, p->label}});
        if (b.kind == "deb"_L1)
            readDeb();
        return;
    }
    m_description = AppImage::read(file);
    m_map = {{u"error"_s, m_description.error}, {u"label"_s, m_description.label}, {u"version"_s, m_description.version}};
    if (!m_description.error.isEmpty())
        return;
    const QString icon = m_temporaryDir.filePath(u"icon."_s + m_description.iconExtension);
    if (QFile f(icon); !m_description.icon.isEmpty() && f.open(QIODevice::WriteOnly) && f.write(m_description.icon) > 0)
        m_map[u"icon"_s] = icon;
    for (const auto &a : AppImage::list())
        if (a.id == m_description.id)
            m_map.insert({{u"installed"_s, true}, {u"installedVersion"_s, a.version}});
    // Even a forged inner name can only lead to a Store app
    if (const auto k = Catalog::common(true); const auto *p = k.find(m_description.id))
        m_map[u"inStore"_s] = p->id;
}

void Downloads::install()
{
    if (m_status == u"is_running"_s || !m_description.error.isEmpty() || m_description.id.isEmpty())
        return;
    m_status = u"is_running"_s;
    Q_EMIT statusChanged();
    QThreadPool::globalInstance()->start([this, file = m_file, description = m_description] {
        const QString ch = AppImage::install(file, description);
        QMetaObject::invokeMethod(this, [this, ch] {
            m_status = ch.isEmpty() ? u"done"_s : u"error"_s;
            Q_EMIT statusChanged();
        }, Qt::QueuedConnection);
    });
}

// The same name is not enough, else a foreign program could pose as this one
static bool sameAuthor(const QString &a, const QString &b)
{
    static const QStringList genericWords{u"software"_s, u"team"_s, u"foundation"_s, u"project"_s, u"projects"_s, u"developers"_s, u"developer"_s, u"corporation"_s, u"limited"_s, u"company"_s, u"https"_s, u"http"_s, u"group"_s, u"technologies"_s,
        u"systems"_s, u"open"_s, u"source"_s, u"community"_s, u"contributors"_s, u"authors"_s, u"studio"_s, u"studios"_s, u"games"_s, u"gmbh"_s, u"tym"_s, u"the"_s, u"and"_s, u"org"_s, u"com"_s, u"net"_s, u"inc"_s, u"ltd"_s, u"llc"_s, u"www"_s};
    const auto words = [](const QString &s) {
        static const QRegularExpression between(u"[^\\p{L}\\p{N}]+"_s);
        QStringList v;
        for (const auto &x : Catalog::simplify(s).split(between, Qt::SkipEmptyParts))
            if (x.size() > 2 && !genericWords.contains(x))
                v << x;
        return v;
    };
    const auto sa = words(a), sb = words(b);
    return std::any_of(sa.cbegin(), sa.cend(), [&sb](const QString &x) { return sb.contains(x); });
}

// Is the program in the Store? matching: exactMatch (name and author), maybe (name only)
static QVariantMap matching(const QString &label, const QString &secondName, const QString &vendor)
{
    const auto k = Catalog::common(true);
    const QString searchField = Catalog::simplify(label), secondField = Catalog::simplify(secondName);
    const Entry *best = nullptr;
    bool certain = false;
    for (const auto &p : k.everything()) {
        const QString a = Catalog::simplify(p.label), b = Catalog::simplify(p.original);
        const bool name = a == searchField || b == searchField;
        if (!name && (secondField.isEmpty() || (a != secondField && b != secondField)))
            continue;
        // The second name alone means nothing, setup.exe is everywhere
        const bool exactMatch = sameAuthor(p.author, vendor);
        if (!name && !exactMatch)
            continue;
        if (!best || exactMatch)
            best = &p;
        if ((certain = exactMatch))
            break;
    }
    if (!best)
        return {};
    return {{u"matching"_s, certain ? u"exactMatch"_s : u"maybe"_s}, {u"inStore"_s, best->id}, {u"storeTitle"_s, best->label}};
}

// A large package takes seconds to read, the window must show meanwhile
void Downloads::readDeb()
{
    m_deb = {{u"reader"_s, true}, {u"error"_s, QString()}, {u"label"_s, m_bundle[u"name"_s]}};
    m_queue.start([this, file = m_file] {
        const auto p = Deb::read(file);
        QVariantMap m{{u"error"_s, p.error}, {u"label"_s, p.label}, {u"version"_s, p.version}, {u"proc"_s, p.proc}};
        if (p.error.isEmpty()) {
            const QString icon = m_temporaryDir.filePath(u"icon."_s + (p.icon.startsWith("\x89PNG") ? u"png"_s : u"svg"_s));
            if (QFile f(icon); !p.icon.isEmpty() && f.open(QIODevice::WriteOnly) && f.write(p.icon) > 0)
                m[u"icon"_s] = icon;
            for (const auto &id : {u"system:"_s + p.name, p.name})
                if (const auto a = Deb::find(id); !a.id.isEmpty())
                    m.insert({{u"installed"_s, a.system ? u"system"_s : u"me"_s}, {u"installedVersion"_s, a.version}});
            // The launcher is often named like the Flathub app
            const auto k = Catalog::common(true);
            const Entry *identicalApp = nullptr;
            for (const auto &x : p.entries)
                if (!identicalApp && x.launcher.count(u'.') >= 2)
                    identicalApp = k.find(x.launcher);
            if (identicalApp)
                m.insert({{u"matching"_s, u"exactMatch"_s}, {u"inStore"_s, identicalApp->id}, {u"storeTitle"_s, identicalApp->label}});
            else if (!p.entries.isEmpty())
                m.insert(matching(p.label, p.name, p.vendor));
        }
        QMetaObject::invokeMethod(this, [this, m, p] { m_debDescription = p; m_deb = m; Q_EMIT statusChanged(); }, Qt::QueuedConnection);
        if (!p.error.isEmpty() || m_cancel)
            return;
        const auto plan = Deb::plan(file, p.name);
        QMetaObject::invokeMethod(this, [this, plan] {
            m_debPlan = plan;
            m_deb[u"plan"_s] = QVariantMap{{u"done"_s, true}, {u"error"_s, plan.error}, {u"willVanish"_s, plan.willVanish}, {u"critical"_s, plan.critical}, {u"replacesSystem"_s, plan.replacesSystem}};
            Q_EMIT statusChanged();
        }, Qt::QueuedConnection);
    });
}

void Downloads::installDeb(bool system)
{
    if (!QStringList{QString(), u"error"_s}.contains(m_status) || m_debDescription.name.isEmpty() || (system && !m_deb.contains(u"plan"_s)))
        return;
    m_cancel = false;
    m_ratio = 0;
    setStatus(system ? u"secret"_s : u"is_running"_s);
    m_queue.start([this, system, file = m_file, description = m_debDescription] {
        QString ch;
        if (system) {
            // What is approved is exactly what the window shows
            const auto plan = m_debPlan;
            QCryptographicHash h(QCryptographicHash::Sha256);
            QFile f(file);
            if (!f.open(QIODevice::ReadOnly) || !h.addData(&f))
                ch = u"unreadable"_s;
            else
                ch = Deb::administrator(QStringList{u"install"_s, QString::fromLatin1(h.result().toHex()), description.name, description.label, plan.replacesSystem ? u"replace"_s : u"newer"_s} + plan.willVanish, file, [this](double d) {
                    QMetaObject::invokeMethod(this, [this, d] { m_ratio = d; setStatus(u"is_running"_s); }, Qt::QueuedConnection);
                });
        } else {
            // The plan was computed earlier, maybe not yet delivered to the window
            Deb::Plan plan;
            QMetaObject::invokeMethod(this, [this, &plan] { plan = m_debPlan; }, Qt::BlockingQueuedConnection);
            ch = Deb::install(file, description, plan, m_cancel);
        }
        const QString id = (system ? u"system:"_s : QString()) + description.name;
        const auto p = Deb::find(id);
        QMetaObject::invokeMethod(this, [this, ch, id, window = !p.entries.isEmpty()] {
            m_deb.insert({{u"id"_s, id}, {u"window"_s, window}});
            setStatus(ch.isEmpty() ? u"done"_s : ch == "cancelled"_L1 || ch == "secret"_L1 ? QString() : u"error"_s, ch);
        }, Qt::QueuedConnection);
    });
}

void Downloads::eraseFile()
{
    m_inTrash = QFile::moveToTrash(m_file);
    Q_EMIT statusChanged();
}

void Downloads::readWindows()
{
    m_details = Windows::read(m_file);
    m_windows = {{u"error"_s, m_details.error}, {u"label"_s, m_details.label.isEmpty() ? QFileInfo(m_file).completeBaseName() : m_details.label}, {u"version"_s, m_details.version}, {u"window"_s, m_details.window || !m_details.installer.isEmpty()}};
    if (!m_details.error.isEmpty())
        return;
    const QString label = m_windows[u"label"_s].toString();
    if (const QString icon = m_temporaryDir.filePath(u"icon.png"_s); !m_details.icon.isEmpty())
        if (QFile f(icon); f.open(QIODevice::WriteOnly) && f.write(m_details.icon) > 0)
            m_windows[u"icon"_s] = icon;
    if (const auto p = Windows::find(Windows::idFromTitle(label)); !p.id.isEmpty())
        m_windows.insert({{u"installed"_s, true}, {u"installedVersion"_s, p.version}});
    // Search by the name inside the file only, file names are arbitrary
    if (!m_details.label.isEmpty())
        m_windows.insert(matching(m_details.label, m_details.original, m_details.vendor));
    supplementEngine();
}

// Extra first-time download size, asked from the network
void Downloads::supplementEngine()
{
    if (Windows::hasEngine())
        return;
    auto *c = new QDBusPendingCallWatcher(invoke(u"specifics"_s, {Windows::ENGINE_REF}), this);
    connect(c, &QDBusPendingCallWatcher::finished, this, [this, c] {
        c->deleteLater();
        const QDBusPendingReply<QString> o = *c;
        if (o.isValid())
            m_downloadSize = QJsonDocument::fromJson(o.value().toUtf8()).object()["downloadSize"_L1].toInteger();
        Q_EMIT statusChanged();
    });
}

Downloads::~Downloads()
{
    m_cancel = true;
    m_queue.waitForDone(5000);
    if (auto *pool = QThreadPool::globalInstance())
        pool->waitForDone(5000);
}

void Downloads::setStatus(const QString &status, const QString &proc)
{
    m_status = status;
    m_why = proc;
    Q_EMIT statusChanged();
}

void Downloads::open_up() const
{
    if (const QString id = m_unavailable[u"id"_s].toString(); id.startsWith("deb:"_L1))
        Deb::open_up(id.mid(4));
    else if (!m_deb.isEmpty())
        Deb::open_up(m_deb.value(u"id"_s, (m_deb[u"installed"_s] == "system"_L1 ? u"system:"_s : QString()) + m_debDescription.name).toString());
    else if (!m_unavailable.isEmpty())
        Windows::open_up(m_unavailable[u"id"_s].toString());
    else if (!m_windows.isEmpty())
        Windows::open_up(Windows::idFromTitle(m_windows[u"label"_s].toString()));
    else
        AppImage::open_up(m_description.id);
}
void Downloads::remove()
{
    const QString id = m_unavailable[u"id"_s].toString();
    id.startsWith("deb:"_L1) ? Deb::remove(id.mid(4)) : Windows::remove(id);
}

void Downloads::installWindows()
{
    if (!QStringList{QString(), u"error"_s}.contains(m_status))
        return;
    m_cancel = false;
    if (Windows::hasEngine())
        return continueWindows();
    m_ratio = 0;
    m_engineSeen = false;
    setStatus(u"motor"_s);
    QDBusConnection::sessionBus().connect(SERVICE, PATH, SERVICE, u"changed"_s, this, SLOT(detectEngine()));
    invoke(u"forget"_s, {Windows::ENGINE});
    auto *c = new QDBusPendingCallWatcher(invoke(u"install"_s, {Windows::ENGINE_REF, tr("Support for Windows programs"), u"application-x-ms-dos-executable"_s}), this);
    connect(c, &QDBusPendingCallWatcher::finished, this, [this, c] {
        c->deleteLater();
        if (c->isError())
            return setStatus(u"error"_s, u"motor"_s);
        detectEngine();
    });
}

void Downloads::detectEngine()
{
    if (m_status != "motor"_L1)
        return;
    auto *c = new QDBusPendingCallWatcher(invoke(u"status"_s), this);
    connect(c, &QDBusPendingCallWatcher::finished, this, [this, c] {
        c->deleteLater();
        const QDBusPendingReply<QString> o = *c;
        if (m_status != "motor"_L1 || !o.isValid())
            return;
        for (const auto &x : QJsonDocument::fromJson(o.value().toUtf8()).object()["tasks"_L1].toArray()) {
            const auto u = x.toObject();
            if (u["id"_L1] != Windows::ENGINE)
                continue;
            m_engineSeen = true;
            if (u["status"_L1] == "error"_L1)
                return setStatus(u"error"_s, u["error"_L1] == "spot"_L1 ? u"spot"_s : u["error"_L1] == "network"_L1 ? u"network"_s : u"motor"_s);
            m_ratio = u["ratio"_L1].toDouble();
            m_waitingForNetwork = u["status"_L1] == "offlineCount"_L1 || u["isStalled"_L1].toBool();
            Q_EMIT statusChanged();
            return;
        }
        if (Windows::hasEngine())
            return continueWindows();
        // The job vanished and nothing arrived: cancelled in the Store
        if (m_engineSeen)
            setStatus({});
    });
}

void Downloads::continueWindows()
{
    if (!m_unavailable.isEmpty()) {
        open_up();
        return setStatus(u"done"_s);
    }
    setStatus(u"preparation"_s);
    QThreadPool::globalInstance()->start([this, file = m_file, details = m_details] {
        const QString ch = Windows::install(file, details, [this](const QString &f) {
            QMetaObject::invokeMethod(this, [this, f] { setStatus(f == "installation"_L1 ? u"is_running"_s : f); }, Qt::QueuedConnection);
        }, m_cancel);
        QMetaObject::invokeMethod(this, [this, ch] {
            if (ch.isEmpty()) {
                const auto p = Windows::find(Windows::idFromTitle(m_windows[u"label"_s].toString()));
                m_windows[u"folder"_s] = QFileInfo(p.docs).fileName();
                m_windows[u"icon"_s] = p.icon();
            }
            setStatus(ch.isEmpty() ? u"done"_s : ch == "cancelled"_L1 ? QString() : u"error"_s, ch);
        }, Qt::QueuedConnection);
    });
}

void Downloads::cancel()
{
    if (m_status == "motor"_L1) {
        invoke(u"cancel"_s, {Windows::ENGINE});
        return setStatus({});
    }
    m_cancel = true;
}
