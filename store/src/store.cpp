// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "store.h"
#include "appimage.h"
#include "deb.h"
#include "debplan.h"
#include "installed.h"
#include "windows.h"
#include "flatpakref.h"
#include <KIO/ApplicationLauncherJob>
#include <KService>
#include <QCollator>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QDir>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUrl>
#include <QWindow>

using namespace Qt::StringLiterals;

static const QString SERVICE = QStringLiteral(PROJECT_ID ".Installation"), PATH = QStringLiteral("/Installation");
static const QString MY = QStringLiteral(PROJECT_ID ".Store");

QNetworkAccessManager *Sit::create(QObject *parent)
{
    auto *m = new QNetworkAccessManager(parent);
    auto *c = new QNetworkDiskCache(m);
    c->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/"_s + QStringLiteral(PROJECT_ID) + u"/store-pictures"_s);
    c->setMaximumCacheSize(150'000'000);
    m->setCache(c);
    m->setTransferTimeout(20'000);
    return m;
}

Store::Store(QObject *parent) : QObject(parent) {}
QVariantList Store::fromFiles() const
{
    QVariantList v;
    for (const auto &a : AppImage::list())
        v << QVariantMap{{u"id"_s, a.id}, {u"label"_s, a.label}, {u"version"_s, a.version}, {u"icon"_s, a.icon}, {u"extent"_s, a.extent}};
    for (const auto &p : Windows::list(true))
        v << QVariantMap{{u"id"_s, u"windows:"_s + p.id}, {u"label"_s, p.label}, {u"version"_s, p.version}, {u"icon"_s, p.icon()}, {u"extent"_s, p.extent}, {u"windows"_s, true}, {u"docs"_s, QFileInfo(p.docs).fileName()}};
    for (const auto &p : Deb::list())
        v << QVariantMap{{u"id"_s, u"deb:"_s + p.id}, {u"label"_s, p.label}, {u"version"_s, p.version}, {u"icon"_s, p.icon()}, {u"extent"_s, p.extent}, {u"deb"_s, true}, {u"system"_s, p.system}, {u"window"_s, !p.entries.isEmpty()}};
    return v;
}
bool Store::isFileRunning(const QString &id) const
{
    return id.startsWith("windows:"_L1) ? Windows::is_running(id.mid(8)) : id.startsWith("deb:"_L1) && Deb::is_running(id.mid(4));
}
void Store::computeRemoval(const QVariantMap &a)
{
    QThreadPool::globalInstance()->start([ja = QPointer(this), a] {
        const QString id = a[u"id"_s].toString();
        const auto willVanish = Deb::vanishesWithRemoval(id.startsWith("apt:"_L1) ? id : id.mid(4));
        const bool protect = id.startsWith("apt:"_L1) && (Deb::isSystemPart(id.mid(4)) || std::any_of(willVanish.cbegin(), willVanish.cend(), Deb::isSystemPart));
        QMetaObject::invokeMethod(qApp, [ja, a, willVanish, protect] { if (ja) Q_EMIT ja->removalComputed(a, willVanish, protect); }, Qt::QueuedConnection);
    });
}
void Store::removeFromComputer(const QString &id, const QStringList &willVanish)
{
    const bool ours = id.startsWith("deb:system:"_L1);
    if ((!ours && !id.startsWith("apt:"_L1)) || m_removing.contains(id))
        return;
    m_removing << id;
    Q_EMIT fromFilesChanged();
    const QString package = id.mid(ours ? 11 : 4);
    QThreadPool::globalInstance()->start([ja = QPointer(this), id, package, willVanish] {
        const QString ch = Deb::administrator(QStringList{u"remove"_s, package} + willVanish, {}, [](double) {});
        QMetaObject::invokeMethod(qApp, [ja, id, ch] {
            if (!ja)
                return;
            ja->m_removing.removeAll(id);
            Q_EMIT ja->fromFilesChanged();
            ja->loadInstalledApps();
            // A dismissed password is not an error
            if (!ch.isEmpty() && ch != "secret"_L1)
                Q_EMIT ja->removalFailed(id, ch);
        }, Qt::QueuedConnection);
    });
}
bool Store::removeFile(const QString &id)
{
    const bool ok = id.startsWith("windows:"_L1) ? Windows::remove(id.mid(8)) : id.startsWith("deb:"_L1) ? Deb::remove(id.mid(4))
        : id.startsWith("byhand:"_L1) ? Installed::remove(id.mid(7)) : AppImage::remove(id);
    Q_EMIT fromFilesChanged();
    if (id.startsWith("byhand:"_L1))
        loadInstalledApps();
    return ok;
}
void Store::openFile(const QString &id) const { id.startsWith("windows:"_L1) ? Windows::open_up(id.mid(8)) : id.startsWith("deb:"_L1) ? Deb::open_up(id.mid(4)) : AppImage::open_up(id); }
void Store::loadInstalledApps()
{
    auto apps = Installed::collect();
    QThreadPool::globalInstance()->start([ja = QPointer(this), apps]() mutable {
        Installed::describe(apps);
        QMetaObject::invokeMethod(qApp, [ja, apps] {
            if (!ja)
                return;
            QVariantList v;
            for (const auto &a : apps) {
                // Without a package there is nothing to remove it with
                const bool known = !a.package.isEmpty(), byHand = Installed::isRemovable(a);
                v << QVariantMap{{u"id"_s, known ? u"apt:"_s + a.package : (byHand ? u"byhand:"_s : u"entry:"_s) + a.id}, {u"label"_s, a.label}, {u"icon"_s, a.icon}, {u"version"_s, a.version}, {u"extent"_s, a.extent},
                                 {u"package"_s, a.package}, {u"system"_s, a.system}, {u"protect"_s, known && Deb::isSystemPart(a.package)}, {u"launcher"_s, a.id}, {u"apt"_s, known}, {u"byHand"_s, byHand}, {u"kind"_s, known ? QString() : a.kind}};
            }
            const QCollator c;
            std::sort(v.begin(), v.end(), [&c](const QVariant &a, const QVariant &b) { return c.compare(a.toMap()[u"label"_s].toString(), b.toMap()[u"label"_s].toString()) < 0; });
            ja->m_installedApps = v;
            Q_EMIT ja->installedAppsChanged();
        }, Qt::QueuedConnection);
    });
}

void Store::begin()
{
    QDir().mkpath(AppImage::folder());
    m_watcher.addPath(AppImage::folder());
    QDir().mkpath(Windows::folder());
    m_watcher.addPath(Windows::folder());
    QDir().mkpath(Deb::folder());
    m_watcher.addPath(Deb::folder());
    // System packages are recorded by admin, the folder comes with the Store package
    if (QFileInfo::exists(Deb::registry()))
        m_watcher.addPath(Deb::registry());
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Store::fromFilesChanged);
    auto s = QDBusConnection::sessionBus();
    s.connect(SERVICE, PATH, SERVICE, u"changed"_s, this, SLOT(loadStatusFromBus()));
    s.connect(SERVICE, PATH, SERVICE, u"listChanged"_s, this, SLOT(loadCatalogFromBus()));
    loadCatalog();
    loadStatus();
    loadInstalledApps();
    invoke(u"checkNow"_s, {false});
}
Store::~Store() = default;

QString Store::idFromLink(const QString &link)
{
    QString id = link.trimmed();
    // Flathub Install button: flatpak+https://dl.flathub.org/repo/appstream/<id>.flatpakref
    if (id.startsWith("flatpak+https:"_L1)) {
        const QUrl u(id.mid(8));
        id = FlatpakRef::isFlathub(u) ? u.path().section(u'/', -1) : QString();
        if (id.endsWith(".flatpakref"_L1))
            id.chop(11);
    }
    if (id.startsWith("appstream:"_L1))
        id = id.mid(10);
    while (id.startsWith(u'/'))
        id.remove(0, 1);
    id = id.section(u'?', 0, 0).section(u'/', 0, 0);
    if (id.endsWith(".desktop"_L1))
        id.chop(8);
    // App id has only letters, digits, dots, hyphens and underscores
    return std::all_of(id.cbegin(), id.cend(), [](QChar z) { return z.isLetterOrNumber() || u"._-"_s.contains(z); }) ? id : QString();
}

bool Store::signIn(QString link)
{
    if (const QString file = link.startsWith("file:"_L1) ? QUrl(link).toLocalFile() : link; file.endsWith(".flatpakref"_L1, Qt::CaseInsensitive) && !link.startsWith("flatpak+"_L1)) {
        const auto r = FlatpakRef::read(file);
        // Foreign remote or broken file is explained by the downloaded file window
        if (!r.flathub && QProcess::startDetached(QCoreApplication::applicationDirPath() + "/leven-downloads"_L1, {file}))
            return false;
        link = r.id;
    }
    if (link.startsWith("remove:"_L1))
        m_removal = link.mid(7);
    else
        m_link = idFromLink(link);
    auto s = QDBusConnection::sessionBus();
    s.registerObject(u"/Store"_s, this, QDBusConnection::ExportScriptableSlots);
    if (s.registerService(MY))
        return true;
    auto m = QDBusMessage::createMethodCall(MY, u"/Store"_s, MY, u"reveal"_s);
    m.setArguments({qEnvironmentVariable("XDG_ACTIVATION_TOKEN"), link});
    return s.call(m, QDBus::Block, 2000).type() == QDBusMessage::ErrorMessage;
}
void Store::reveal(const QString &grant, const QString &link)
{
    if (link.startsWith("remove:"_L1)) {
        m_removal = link.mid(7);
        Q_EMIT wantsLink();
    } else if (const QString id = idFromLink(link); !id.isEmpty()) {
        m_link = id;
        Q_EMIT wantsLink();
    }
    if (!m_window)
        return;
    if (!grant.isEmpty())
        qputenv("XDG_ACTIVATION_TOKEN", grant.toUtf8());
    m_window->show();
    m_window->requestActivate();
}

void Store::loadCatalog()
{
    QThreadPool::globalInstance()->start([this] {
        auto k = std::make_shared<const Catalog>(Catalog::common());
        QMetaObject::invokeMethod(this, [this, k] {
            if (k->blank()) {
                m_list = m_listRequested && !m_isChecking ? u"missing"_s : u"loading"_s;
                if (!m_listRequested) {
                    m_listRequested = true;
                    m_isChecking = true;
                    invoke(u"checkNow"_s, {true});
                }
            } else {
                m_catalog = k;
                m_list = u"je"_s;
            }
            Q_EMIT listChanged();
        }, Qt::QueuedConnection);
    });
}
void Store::loadCatalogFromBus() { loadCatalog(); }
void Store::loadStatusFromBus() { loadStatus(); }

void Store::invoke(const QString &method_name, const QVariantList &params, const std::function<void(const QString &)> &done)
{
    auto z = QDBusMessage::createMethodCall(SERVICE, PATH, SERVICE, method_name);
    z.setArguments(params);
    auto *waiting = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(z, 60'000), this);
    connect(waiting, &QDBusPendingCallWatcher::finished, this, [waiting, done, method_name] {
        waiting->deleteLater();
        if (waiting->isError())
            qWarning("Install service, %s: %s", qPrintable(method_name), qPrintable(waiting->error().message()));
        if (done)
            done(waiting->isError() ? QString() : QDBusPendingReply<QString>(*waiting).value());
    });
}

void Store::loadStatus()
{
    if (m_waiting) {
        m_again = true;
        return;
    }
    m_waiting = true;
    invoke(u"status"_s, {}, [this](const QString &json) {
        m_waiting = false;
        receiveStatus(json);
        if (std::exchange(m_again, false))
            loadStatus();
    });
}

void Store::receiveStatus(const QString &json)
{
    const QJsonObject d = QJsonDocument::fromJson(json.toUtf8()).object();
    if (d.isEmpty())
        return;
    QVariantMap tasks;
    for (const auto &u : d["tasks"_L1].toArray())
        tasks[u.toObject()["id"_L1].toString()] = u.toObject().toVariantMap();
    const QVariantMap installed = d["installed"_L1].toObject().toVariantMap();
    m_jobs = tasks;
    m_isChecking = d["isChecking"_L1].toBool();
    m_checkedAt = d["checkedAt"_L1].toInteger();
    m_newPermissions = d["newPermissions"_L1].toObject().toVariantMap();
    m_updates.clear();
    m_others = 0;
    for (const auto &x : d["updates"_L1].toArray()) {
        const QString ref = x.toString();
        if (ref.startsWith("app/"_L1))
            m_updates << ref.section(u'/', 1, 1);
        else
            ++m_others;
    }
    if (installed != m_installed) {
        // An installed app has its version's permissions, a removed one its download size
        m_specifics.clear();
        m_installed = installed;
        Q_EMIT installedChanged();
    }
    if (m_list == "loading"_L1 && m_listRequested && !m_isChecking)
        loadCatalog();
    Q_EMIT statusChanged();
}

QVariantMap Store::app(const QString &id) const
{
    const Entry *p = m_catalog->find(id);
    if (!p) {
        const QVariantMap n = m_installed[id].toMap();
        return n.isEmpty() ? QVariantMap() : QVariantMap{{u"id"_s, id}, {u"label"_s, n["label"_L1].toString().isEmpty() ? id : n["label"_L1]}, {u"summary"_s, n["summary"_L1]}, {u"icon"_s, id}, {u"ref"_s, n["ref"_L1]}, {u"isExternal"_s, true}};
    }
    const Entry c = m_catalog->whole_word(*p);
    QVariantList frames;
    for (const Shot &s : c.frames)
        frames << QVariantMap{{u"preview"_s, s.preview}, {u"big"_s, s.big}, {u"breadth"_s, s.breadth}, {u"tallness"_s, s.tallness}};
    return {{u"id"_s, p->id}, {u"ref"_s, p->ref}, {u"label"_s, p->label}, {u"summary"_s, p->summary}, {u"description"_s, c.description}, {u"author"_s, p->author}, {u"verified"_s, p->verified}, {u"translated"_s, p->translated},
        {u"isProprietary"_s, p->licence.isEmpty() || p->licence.contains("proprietary"_L1, Qt::CaseInsensitive)}, {u"icon"_s, p->icon.isEmpty() ? QString() : QUrl::fromLocalFile(p->icon).toString()}, {u"frames"_s, frames}, {u"category"_s, p->category}, {u"web"_s, c.web}, {u"version"_s, p->version}, {u"whatsNew"_s, c.whatsNew}, {u"released"_s, p->released}};
}
QString Store::byLink(const QString &id) const
{
    if (m_catalog->find(id) || m_installed.contains(id))
        return id;
    for (const Entry &p : m_catalog->everything())
        if (p.id.compare(id, Qt::CaseInsensitive) == 0)
            return p.id;
    return {};
}
static QStringList names(const QList<const Entry *> &v)
{
    QStringList r;
    r.reserve(v.size());
    for (const Entry *p : v)
        r << p->id;
    return r;
}
QStringList Store::search(const QString &query, const QStringList &recommendedSize, const QVariantMap &words) const
{
    const QString d = Catalog::simplify(query).simplified();
    QStringList v;
    // "photoshop" finds GIMP, "word" LibreOffice
    if (d.size() > 2)
        for (auto i = words.cbegin(); i != words.cend(); ++i)
            if (m_catalog->find(i.key()) && (u' ' + Catalog::simplify(i.value().toString())).contains(u' ' + d))
                v << i.key();
    const QStringList following = names(m_catalog->search(query, recommendedSize));
    for (const QString &id : following)
        if (!v.contains(id))
            v << id;
    // An exact name beats a replacement
    if (!following.isEmpty() && Catalog::simplify(m_catalog->find(following[0])->label) == d)
        v.move(v.indexOf(following[0]), 0);
    return v;
}
QStringList Store::partition(const QStringList &category, const QStringList &without) const { return names(m_catalog->partition(category, without)); }

QStringList Store::similar(const QString &id, const QStringList &recommendedSize, int how_many) const { return names(m_catalog->similar(id, recommendedSize, how_many)); }

QVariantMap Store::specifics(const QString &id)
{
    if (const auto i = m_specifics.constFind(id); i != m_specifics.cend())
        return i->toMap();
    const Entry *p = m_catalog->find(id);
    if (p && !m_asking.contains(id)) {
        m_asking << id;
        invoke(u"specifics"_s, {p->ref}, [this, id](const QString &json) {
            m_asking.removeAll(id);
            const QVariantMap v = QJsonDocument::fromJson(json.toUtf8()).object().toVariantMap();
            // Failure is not cached, asked again next time
            if (v.contains(u"smi"_s))
                m_specifics[id] = v;
            Q_EMIT detailsDetected(id);
        });
    }
    return {};
}

void Store::obtain(const QString &id, const QString &label)
{
    if (const Entry *p = m_catalog->find(id))
        invoke(u"install"_s, {p->ref, label.isEmpty() ? p->label : label, p->icon});
}
void Store::remove(const QString &id) { invoke(u"remove"_s, {id}); }
void Store::runUpdate(const QString &id) { invoke(u"runUpdate"_s, {id}); }
void Store::updateWithPermissions(const QString &id, const QStringList &allowedPermissions) { invoke(u"updateWithPermissions"_s, {id, allowedPermissions}); }
void Store::cancel(const QString &id) { invoke(u"cancel"_s, {id}); }
void Store::forget(const QString &id) { invoke(u"forget"_s, {id}); }
void Store::changePermissions(const QString &id) const { QProcess::startDetached(u"leven-settings"_s, {u"app/"_s + id}); }
void Store::freeSpace() const { QProcess::startDetached(u"leven-settings"_s, {u"computer/spot"_s}); }
void Store::checkNow()
{
    m_listRequested = true;
    m_isChecking = true;
    if (m_list == "missing"_L1) {
        m_list = u"loading"_s;
        Q_EMIT listChanged();
    }
    Q_EMIT statusChanged();
    invoke(u"checkNow"_s, {true});
}
bool Store::canOpen(const QString &id) const { return bool(KService::serviceByDesktopName(id)); }
bool Store::open_up(const QString &id) const
{
    if (id.startsWith(u'/')) {
        Installed::open(id);
        return true;
    }
    const auto s = KService::serviceByDesktopName(id);
    if (!s)
        return false;
    (new KIO::ApplicationLauncherJob(s))->start();
    return true;
}
