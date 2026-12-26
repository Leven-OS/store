// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "queue.h"
#include <KUiServerV2JobTracker>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <utility>

using namespace Qt::StringLiterals;
using Work::Kind;

static QString idFrom(const QString &ref) { return ref.section(u'/', 1, 1); }
static QString word(Kind d) { return d == Kind::Removal ? u"removal"_s : d == Kind::Updates ? u"updates"_s : u"installation"_s; }
static constexpr int IDLE_TIME = 60'000;
static constexpr int MAX_ATTEMPTS = 3;
static constexpr int HISTORY = 40;
// Without internet retries for about half an hour, then it is an error
static int maxOffline()
{
    static const int n = qEnvironmentVariableIsSet("LEVEN_TRIAL_NETWORK") ? qEnvironmentVariableIntValue("LEVEN_TRIAL_NETWORK") : 32;
    return n;
}

// Good moment: unmetered connection and enough battery; no answer does not block
static bool goodMoment()
{
    const auto cti = [](const char *service, const char *path, const char *iface, const char *co) {
        auto z = QDBusMessage::createMethodCall(QLatin1String(service), QLatin1String(path), u"org.freedesktop.DBus.Properties"_s, u"Get"_s);
        z.setArguments({QLatin1String(iface), QLatin1String(co)});
        z.setAutoStartService(false);
        const auto o = QDBusConnection::systemBus().call(z, QDBus::Block, 1000);
        return o.type() == QDBusMessage::ReplyMessage && !o.arguments().isEmpty() ? o.arguments().constFirst().value<QDBusVariant>().variant() : QVariant();
    };
    if (const QByteArray z = qgetenv("LEVEN_TRIAL_SHORTWAIT"); !z.isEmpty())
        return z == "yes";
    // NMMetered: 1 yes, 3 guess yes
    const uint metered = cti("org.freedesktop.NetworkManager", "/org/freedesktop/NetworkManager", "org.freedesktop.NetworkManager", "Metered").toUInt();
    if (metered == 1 || metered == 3)
        return false;
    constexpr auto Upower = "org.freedesktop.UPower";
    return !cti(Upower, "/org/freedesktop/UPower", Upower, "OnBattery").toBool()
        || cti(Upower, "/org/freedesktop/UPower/devices/DisplayDevice", "org.freedesktop.UPower.Device", "Percentage").toDouble() >= 40;
}
static const QString EVERYTHING = QStringLiteral("@everything");

void Job::begin()
{
    status = u"isDownloading"_s;
    ++attempts;
    m_isRunning.start();
    m_motion.start();
    m_speed = m_speedSince = m_speedBytes = 0;
    Q_EMIT description(this, kind == Kind::Removal ? tr("Removing") : kind == Kind::Updates ? tr("Updating") : tr("Installing"), {QString(), label});
}
void Job::offset(const Work::Progress &p)
{
    if (p.done != progress.done || p.ratio != progress.ratio)
        m_motion.start();
    progress = p;
    status = p.isInstalling || kind == Kind::Removal ? u"isInstalling"_s : u"isDownloading"_s;
    const qint64 ted = m_isRunning.elapsed();
    if (ted - m_speedSince > 1000) {
        const qint64 freshOne = (p.done - m_speedBytes) * 1000 / (ted - m_speedSince);
        m_speed = m_speed ? (m_speed * 2 + freshOne) / 3 : freshOne;
        m_speedSince = ted;
        m_speedBytes = p.done;
        emitSpeed(ulong(qMax<qint64>(0, m_speed)));
    }
    if (p.total > 0) {
        setTotalAmount(Bytes, qulonglong(p.total));
        setProcessedAmount(Bytes, qulonglong(p.done));
    }
    setPercent(ulong(p.ratio * 100));
}
void Job::end(const Work::Outcome &v)
{
    error = v.error;
    isMissing = v.isMissing;
    status = v.ok() ? u"done"_s : u"error"_s;
    if (!v.ok()) {
        setError(v.error == "cancelled"_L1 ? KilledJobError : UserDefinedError);
        setErrorText(v.detail);
    }
    emitResult();
}
bool Job::doKill()
{
    // The queue stops it once Flatpak really ends; this only asks
    Q_EMIT wantsCancel();
    return false;
}
QJsonObject Job::describe() const
{
    const qint64 remaining = progress.total - progress.done;
    return {{u"id"_s, id}, {u"label"_s, label}, {u"icon"_s, icon}, {u"kind"_s, word(kind)}, {u"status"_s, status}, {u"error"_s, error}, {u"ratio"_s, progress.ratio},
        {u"done"_s, progress.done}, {u"total"_s, progress.total}, {u"isMissing"_s, isMissing},
        // Downloading, but nothing has arrived for a while
        {u"isStalled"_s, status == "isDownloading"_L1 && m_motion.isValid() && m_motion.elapsed() > 15'000}, {u"remaining"_s, status == "isDownloading"_L1 && m_speed > 1000 && m_isRunning.elapsed() > 3000 ? remaining / m_speed : -1}};
}

Queue::Queue(const QString &file, QObject *parent) : QObject(parent), m_file(file), m_tracker(new KUiServerV2JobTracker(this))
{
    // Only one Flatpak change at a time, queries do not wait for it
    m_work.setMaxThreadCount(1);
    m_queries.setMaxThreadCount(2);
    m_end.setSingleShot(true);
    m_end.setInterval(IDLE_TIME);
    connect(&m_end, &QTimer::timeout, qApp, &QCoreApplication::quit);
    // Progress comes per part, refreshing four times a second is enough
    m_change.setSingleShot(true);
    m_change.setInterval(250);
    connect(&m_change, &QTimer::timeout, this, [this] { reportToPanel(); Q_EMIT changed(); });
    // Others may change apps too; Flatpak touches .changed after every change
    m_elsewhereTimer.setSingleShot(true);
    m_elsewhereTimer.setInterval(500);
    connect(&m_elsewhereTimer, &QTimer::timeout, this, [this] { if (!m_isRunning) loadOverview(false); });
    m_network.setSingleShot(true);
    connect(&m_network, &QTimer::timeout, this, &Queue::attemptNetwork);
    QDBusConnection::systemBus().connect(u"org.freedesktop.NetworkManager"_s, u"/org/freedesktop/NetworkManager"_s, u"org.freedesktop.NetworkManager"_s, u"StateChanged"_s, this, SLOT(networkChanged(uint)));
    // A stalled download sends no progress and the estimate would go stale
    m_heartbeat.setInterval(5000);
    connect(&m_heartbeat, &QTimer::timeout, &m_change, qOverload<>(&QTimer::start));
    watchFolders();
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_elsewhereTimer, qOverload<>(&QTimer::start));

    QFile f(m_file);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject d = QJsonDocument::fromJson(f.readAll()).object();
        m_checkedAt = d["checkedAt"_L1].toInteger();
        m_updates = d["updates"_L1].toVariant().toStringList();
        m_newPermissions = d["newPermissions"_L1].toObject();
        m_history = d["history"_L1].toArray();
        m_held = d["held"_L1].toObject();
        m_automatically = d["automatically"_L1].toBool(true);
        m_haveKnown = d.contains("known"_L1);
        m_known = d["known"_L1].toVariant().toStringList();
        for (const auto &x : d["queue"_L1].toArray()) {
            const QJsonObject o = x.toObject();
            auto *u = new Job;
            u->id = o["id"_L1].toString();
            u->refs = o["refs"_L1].toVariant().toStringList();
            u->allowedPermissions = o["allowedPermissions"_L1].toVariant().toStringList();
            u->label = o["label"_L1].toString();
            u->icon = o["icon"_L1].toString();
            u->attempts = o["attempts"_L1].toInt();
            u->fingerprint = o["fingerprint"_L1].toString();
            u->isAutomatic = o["isAutomatic"_L1].toBool();
            const QString d = o["kind"_L1].toString();
            u->kind = d == word(Kind::Removal) ? Kind::Removal : d == word(Kind::Updates) ? Kind::Updates : Kind::Installation;
            if (u->id.isEmpty() || u->refs.isEmpty() || find(u->id)) {
                delete u;
                continue;
            }
            // A job that keeps killing the service would otherwise fail forever
            if (o.contains("error"_L1) || u->attempts >= MAX_ATTEMPTS) {
                u->status = u"error"_s;
                u->error = o["error"_L1].toString(u"otherFailure"_s);
                u->isMissing = o["isMissing"_L1].toInteger();
            }
            u->setAutoDelete(false);
            u->setParent(this);
            connect(u, &Job::wantsCancel, this, [this, u] { cancel(u->id); });
            m_jobs << u;
        }
    }
    watchActivity();
}
Queue::~Queue()
{
    if (m_isRunning) {
        // Logout is not a failed attempt
        --m_isRunning->attempts;
        save();
        m_isRunning->cancellation->cancel();
    }
    m_work.waitForDone();
    m_queries.waitForDone();
}
void Queue::resume()
{
    m_installed = Work::overview(false)["installed"_L1].toObject();
    further();
}

void Queue::watchActivity()
{
    if (m_isRunning || m_pendingQueries > 0 || m_isChecking || m_network.isActive())
        m_end.stop();
    else
        m_end.start();
}

Job *Queue::find(const QString &id) const
{
    for (Job *u : m_jobs)
        if (u->id == id)
            return u;
    return nullptr;
}

QString Queue::status()
{
    watchActivity();
    QJsonArray tasks;
    for (const Job *u : std::as_const(m_jobs))
        tasks << u->describe();
    return QString::fromUtf8(QJsonDocument(QJsonObject{{u"tasks"_s, tasks}, {u"installed"_s, m_installed}, {u"updates"_s, QJsonArray::fromStringList(m_updates)},
        {u"newPermissions"_s, m_newPermissions}, {u"checkedAt"_s, m_checkedAt}, {u"isChecking"_s, m_isChecking},
        {u"history"_s, m_history}, {u"automatically"_s, m_automatically}, {u"autoError"_s, m_autoError}}).toJson(QJsonDocument::Compact));
}

void Queue::add(Job *u)
{
    if (Job *former = find(u->id)) {
        if (former->status != "error"_L1) {
            delete u;
            return;
        }
        m_jobs.removeOne(former);
        former->deleteLater();
    }
    u->setAutoDelete(false);
    u->setParent(this);
    connect(u, &Job::wantsCancel, this, [this, u] { cancel(u->id); });
    m_jobs << u;
    save();
    further();
    m_change.start();
}

// Is the caller Store, Settings or the downloaded file window? Not a security lock
bool Queue::callsUs() const
{
    if (!calledFromDBus())
        return true;
#ifdef TEST_WINDOW
    if (qEnvironmentVariableIsSet("LEVEN_TRIAL_KDOKOLI"))
        return true;
#endif
    QString who = QFile::symLinkTarget(u"/proc/%1/exe"_s.arg(connection().interface()->servicePid(message().service()).value()));
    if (who.endsWith(" (deleted)"_L1))
        who.chop(10);
    const QFileInfo f(who);
    return f.path() == QCoreApplication::applicationDirPath() && QStringList{u"leven-store"_s, u"leven-settings"_s, u"leven-downloads"_s}.contains(f.fileName());
}

void Queue::install(const QString &ref, const QString &label, const QString &icon)
{
    if (callsUs())
        return enqueueInstallation(ref, label, icon);
    if (m_submitRequest)
        m_submitRequest(idFrom(ref), false, message());
}
void Queue::enqueueInstallation(const QString &ref, const QString &label, const QString &icon)
{
    const QStringList d = ref.split(u'/');
    if (d.size() != 4 || d[0] != "app"_L1 || d.contains(QString())) {
        if (calledFromDBus())
            sendErrorReply(QDBusError::InvalidArgs, u"app/name/architecture/branch"_s);
        return;
    }
    auto *u = new Job;
    u->id = d[1];
    u->refs = {ref};
    u->label = label.isEmpty() ? u->id : label;
    u->icon = icon;
    add(u);
}
void Queue::remove(const QString &id)
{
    if (!callsUs()) {
        if (m_submitRequest)
            m_submitRequest(id, true, message());
        return;
    }
    const QJsonObject n = m_installed[id].toObject();
    if (n.isEmpty())
        return;
    auto *u = new Job;
    u->kind = Kind::Removal;
    u->id = id;
    u->refs = {n["ref"_L1].toString()};
    u->label = n["label"_L1].toString(id);
    add(u);
}
void Queue::runUpdate(const QString &id) { updateWithPermissions(id, {}); }
void Queue::updateWithPermissions(const QString &id, const QStringList &allowedPermissions)
{
    // New permissions are approved only by the user in Store
    if (!allowedPermissions.isEmpty() && !callsUs()) {
        sendErrorReply(QDBusError::AccessDenied);
        return;
    }
    QStringList refs;
    for (const QString &r : std::as_const(m_updates))
        if (id.isEmpty() || idFrom(r) == id)
            refs << r;
    if (refs.isEmpty())
        return;
    auto *u = new Job;
    u->kind = Kind::Updates;
    u->id = id.isEmpty() ? EVERYTHING : id;
    u->refs = refs;
    // Consent is for one app, never for all at once
    if (!id.isEmpty())
        u->allowedPermissions = allowedPermissions;
    u->label = id.isEmpty() ? tr("App updates") : m_installed[id].toObject()["label"_L1].toString(id);
    add(u);
}
void Queue::undo(const QString &id)
{
    const QJsonObject n = m_installed[id].toObject();
    for (const auto &x : std::as_const(m_history)) {
        const QJsonObject h = x.toObject();
        if (h["id"_L1].toString() != id)
            continue;
        // Only the last one, and only if nobody changed it since
        if (h["wasRolledBack"_L1].toBool() || n.isEmpty() || n["system"_L1].toBool() || n["fingerprint"_L1] != h["freshOne"_L1])
            return;
        auto *u = new Job;
        u->kind = Kind::Updates;
        u->id = id;
        u->refs = {n["ref"_L1].toString()};
        u->fingerprint = h["former"_L1].toString();
        u->label = n["label"_L1].toString(id);
        add(u);
        return;
    }
}
void Queue::setAutomatic(bool yes)
{
    m_automatically = yes;
    m_autoError.clear();
    save();
    Q_EMIT changed();
}

void Queue::autoUpdate()
{
    if (!m_automatically || !m_jobs.isEmpty() || m_isChecking)
        return;
    QStringList refs;
    for (const QString &r : std::as_const(m_updates))
        if (!m_newPermissions.contains(idFrom(r)) && !m_held.contains(idFrom(r)))
            refs << r;
    if (refs.isEmpty() || !goodMoment())
        return;
    auto *u = new Job;
    u->kind = Kind::Updates;
    u->id = EVERYTHING;
    u->refs = refs;
    u->label = tr("App updates");
    u->isAutomatic = true;
    add(u);
}

// What really changed since the job started, not what should have
void Queue::writeHistory()
{
    bool change = false;
    for (auto i = m_versionsBefore.begin(); i != m_versionsBefore.end(); ++i) {
        const QJsonObject p = i.value().toObject(), n = m_installed[i.key()].toObject();
        if (n.isEmpty() || n["fingerprint"_L1] == p["fingerprint"_L1])
            continue;
        change = true;
        if (!m_history.isEmpty()) {
            bool isRollback = false;
            for (qsizetype k = 0; k < m_history.size() && !isRollback; ++k) {
                QJsonObject h = m_history[k].toObject();
                if (h["id"_L1].toString() != i.key())
                    continue;
                if (h["freshOne"_L1] == p["fingerprint"_L1] && h["former"_L1] == n["fingerprint"_L1]) {
                    h["wasRolledBack"_L1] = isRollback = true;
                    m_history[k] = h;
                }
                break;
            }
            if (isRollback)
                continue;
        }
        m_history.prepend(QJsonObject{{u"id"_s, i.key()}, {u"label"_s, n["label"_L1].toString(i.key())}, {u"when"_s, QDateTime::currentSecsSinceEpoch()}, {u"former"_s, p["fingerprint"_L1]}, {u"freshOne"_s, n["fingerprint"_L1]},
            {u"fromVersion"_s, p["version"_L1]}, {u"toVersion"_s, n["version"_L1]}, {u"isAutomatic"_s, m_previousAuto}});
    }
    m_versionsBefore = {};
    while (m_history.size() > HISTORY)
        m_history.removeLast();
    if (change)
        save();
}

// Reports apps added outside Store or approved requests (flatpak command, Bazaar)
void Queue::reportForeign()
{
    QStringList ted;
    for (auto i = m_installed.begin(); i != m_installed.end(); ++i)
        if (!i->toObject()["system"_L1].toBool())
            ted << i.key();
    if (ted == m_known && m_haveKnown) {
        m_ours = false;
        return;
    }
    QStringList newer;
    for (const QString &id : std::as_const(ted))
        if (!m_known.contains(id))
            newer << m_installed[id].toObject()["label"_L1].toString(id);
    if (std::exchange(m_haveKnown, true) && !m_ours && !newer.isEmpty()) {
        auto z = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s, u"Notify"_s);
        z.setArguments({tr("App store"), 0U, u"system-software-install"_s, tr("New app: %1").arg(newer.join(u", "_s)), tr("Another program added it, not the app store. You can remove it there under My apps."), QStringList(), QVariantMap{{u"desktop-entry"_s, QStringLiteral(PROJECT_ID ".store")}}, -1});
        QDBusConnection::sessionBus().asyncCall(z);
    }
    m_ours = false;
    m_known = ted;
    save();
}

void Queue::cancel(const QString &id)
{
    Job *u = find(id);
    if (!u)
        return;
    if (u == m_isRunning) {
        u->status = u"cancelling"_s;
        u->cancellation->cancel();
    } else {
        if (u->isReported)
            u->end({u"cancelled"_s, {}});
        forget(id);
    }
    m_change.start();
}
void Queue::forget(const QString &id)
{
    Job *u = find(id);
    if (!u || u == m_isRunning)
        return;
    m_jobs.removeOne(u);
    u->deleteLater();
    save();
    m_change.start();
}

void Queue::attemptNetwork()
{
    m_network.stop();
    for (Job *u : std::as_const(m_jobs))
        if (u->status == "offlineCount"_L1)
            u->status = u"waiting"_s;
    further();
    m_change.start();
}

void Queue::further()
{
    if (m_isRunning)
        return;
    for (Job *u : std::as_const(m_jobs))
        if (u->status == "waiting"_L1) {
            m_isRunning = u;
            break;
        }
    watchActivity();
    if (!m_isRunning)
        return;
    Job *u = m_isRunning;
    if (u->kind == Kind::Updates) {
        m_previousAuto = u->isAutomatic;
        for (const QString &r : std::as_const(u->refs))
            if (const auto n = m_installed.constFind(idFrom(r)); n != m_installed.constEnd() && !m_versionsBefore.contains(idFrom(r)))
                m_versionsBefore[idFrom(r)] = *n;
    }
    u->setProperty("desktopFileName", QStringLiteral(PROJECT_ID ".store"));
    u->setProperty("immediateProgressReporting", true);
    if (!std::exchange(u->isReported, true))
        m_tracker->registerJob(u);
    m_heartbeat.start();
    u->begin();
    // The attempt is saved before it starts, so a crash is detected
    save();
    m_work.start([this, u, assignment = Work::Assignment{u->kind, u->refs, u->allowedPermissions, u->fingerprint}, cancellation = u->cancellation] {
        const auto v = Work::proved(assignment, *cancellation, [this, u](const Work::Progress &p) {
            QMetaObject::invokeMethod(this, [this, u, p] {
                if (u != m_isRunning || u->status == "cancelling"_L1)
                    return;
                u->offset(p);
                if (!m_change.isActive())
                    m_change.start();
            }, Qt::QueuedConnection);
        });
        QMetaObject::invokeMethod(this, [this, u, v] { done(u, v); }, Qt::QueuedConnection);
    });
}

void Queue::done(Job *u, const Work::Outcome &v)
{
    m_isRunning = nullptr;
    m_heartbeat.stop();
    // A network outage is not final; an automatic update just tries next time
    if (v.error == "network"_L1 && !u->isAutomatic && u->status != "cancelling"_L1 && u->offlineCount < maxOffline()) {
        u->status = u"offlineCount"_s;
        u->attempts = 0;
        m_network.start(QList<int>{5, 15, 30}.value(u->offlineCount++, 60) * 1000);
        save();
        further();
        m_change.start();
        return;
    }
    u->end(v);
    if (!v.ok() && v.error != "cancelled"_L1)
        qWarning("%s: %s %s", qPrintable(u->id), qPrintable(v.error), qPrintable(v.detail));
    for (auto i = v.newPermissions.begin(); i != v.newPermissions.end(); ++i)
        m_newPermissions[i.key()] = i.value();
    if (u->isAutomatic)
        m_autoError = v.error == "cancelled"_L1 ? QString() : v.error;
    if (v.ok() && !u->fingerprint.isEmpty()) {
        // A reverted version must not install itself again
        m_held[u->id] = m_installed[u->id].toObject()["fingerprint"_L1];
        if (!m_updates.contains(u->refs.constFirst()))
            m_updates << u->refs.constFirst();
    } else if (v.ok())
        for (const QString &r : std::as_const(u->refs))
            if (!v.newPermissions.contains(idFrom(r))) {
                m_updates.removeAll(r);
                m_newPermissions.remove(idFrom(r));
                m_held.remove(idFrom(r));
            }
    notify(*u);
    m_ours = true;
    // An automatic update retries later without bothering the user
    if (v.ok() || v.error == "cancelled"_L1 || u->isAutomatic) {
        m_jobs.removeOne(u);
        u->deleteLater();
    }
    save();
    loadOverview(false);
    further();
    if (!m_isRunning)
        m_change.start();
}

// The folder may appear only at runtime, e.g. with the first installed app
void Queue::watchFolders()
{
    const QStringList uz = m_watcher.directories();
    for (const QString &s : Work::folders())
        if (!uz.contains(s))
            m_watcher.addPath(s);
}

void Queue::loadOverview(bool fromNetwork)
{
    ++m_pendingQueries;
    m_queries.start([this, fromNetwork] {
        QJsonObject p = Work::overview(fromNetwork);
        if (p.contains("updates"_L1))
            p["newPermissions"_L1] = Work::newPermissions(p["updates"_L1].toVariant().toStringList());
        QMetaObject::invokeMethod(this, [this, fromNetwork, p] {
            --m_pendingQueries;
            watchFolders();
            m_installed = p["installed"_L1].toObject();
            if (!m_isRunning) {
                writeHistory();
                reportForeign();
            }
            if (fromNetwork) {
                m_isChecking = false;
                if (p.contains("updates"_L1)) {
                    m_updates = p["updates"_L1].toVariant().toStringList();
                    m_newPermissions = p["newPermissions"_L1].toObject();
                    m_checkedAt = QDateTime::currentSecsSinceEpoch();
                    const QJsonObject newer = p["newFingerprints"_L1].toObject();
                    for (const QString &id : m_held.keys())
                        if (newer.contains(id) && newer[id] != m_held[id])
                            m_held.remove(id);
                    save();
                    if (std::exchange(m_autoAfterwards, false))
                        autoUpdate();
                }
            }
            watchActivity();
            m_change.start();
        }, Qt::QueuedConnection);
    });
}

void Queue::checkNow(bool immediateLimit)
{
    const qint64 od = QDateTime::currentSecsSinceEpoch() - m_checkedAt;
    // A time in the future (shifted clock) is invalid
    if (m_isChecking)
        return;
    if (!immediateLimit && od >= 0 && od < 20 * 3600) {
        autoUpdate();
        return;
    }
    m_autoAfterwards = !immediateLimit;
    m_isChecking = true;
    watchActivity();
    m_change.start();
    m_queries.start([this] {
        const auto v = Work::refreshList();
        QMetaObject::invokeMethod(this, [this, v] {
            if (v.ok())
                Q_EMIT listChanged();
            loadOverview(true);
        }, Qt::QueuedConnection);
    });
}

QString Queue::specifics(const QString &ref)
{
    if (!calledFromDBus())
        return {};
    setDelayedReply(true);
    ++m_pendingQueries;
    watchActivity();
    m_queries.start([this, ref, message = message(), bus = connection()] {
        const QString v = QString::fromUtf8(QJsonDocument(Work::specifics(ref)).toJson(QJsonDocument::Compact));
        QMetaObject::invokeMethod(this, [this, v, message, bus] {
            --m_pendingQueries;
            watchActivity();
            bus.send(message.createReply(v));
        }, Qt::QueuedConnection);
    });
    return {};
}

void Queue::save()
{
    QJsonArray queue;
    for (const Job *u : std::as_const(m_jobs)) {
        QJsonObject o{{u"id"_s, u->id}, {u"kind"_s, word(u->kind)}, {u"refs"_s, QJsonArray::fromStringList(u->refs)}, {u"allowedPermissions"_s, QJsonArray::fromStringList(u->allowedPermissions)}, {u"label"_s, u->label}, {u"icon"_s, u->icon}, {u"attempts"_s, u->attempts}, {u"fingerprint"_s, u->fingerprint}, {u"isAutomatic"_s, u->isAutomatic}};
        if (u->status == "error"_L1) {
            o["error"_L1] = u->error;
            o["isMissing"_L1] = u->isMissing;
        }
        queue << o;
    }
    QDir().mkpath(QFileInfo(m_file).path());
    QSaveFile f(m_file);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject{{u"queue"_s, queue}, {u"checkedAt"_s, m_checkedAt}, {u"newPermissions"_s, m_newPermissions}, {u"updates"_s, QJsonArray::fromStringList(m_updates)},
            {u"history"_s, m_history}, {u"held"_s, m_held}, {u"automatically"_s, m_automatically}, {u"known"_s, QJsonArray::fromStringList(m_known)}}).toJson()) < 0 || !f.commit())
        qWarning("Cannot save the queue: %s", qPrintable(f.errorString()));
}

// With Store open the result is visible, otherwise a notification
void Queue::notify(const Job &u)
{
    if (u.isAutomatic || u.error == "cancelled"_L1 || u.error == "permissions"_L1 || (u.kind == Kind::Removal && u.error.isEmpty()))
        return;
    const auto s = QDBusConnection::sessionBus();
    if (!s.isConnected() || s.interface()->isServiceRegistered(QStringLiteral(PROJECT_ID ".Store")))
        return;
    const QString headline = !u.error.isEmpty() ? tr("%1 couldn't be installed").arg(u.label) : u.kind == Kind::Updates ? tr("Updates are installed") : tr("%1 is installed").arg(u.label);
    const QString text = u.error.isEmpty() ? (u.kind == Kind::Updates ? QString() : tr("You will find it in the menu.")) : tr("Open the app store to see why.");
    auto z = QDBusMessage::createMethodCall(u"org.freedesktop.Notifications"_s, u"/org/freedesktop/Notifications"_s, u"org.freedesktop.Notifications"_s, u"Notify"_s);
    z.setArguments({tr("App store"), 0U, u.icon.isEmpty() ? u"system-software-install"_s : u.icon, headline, text, QStringList(), QVariantMap{{u"desktop-entry"_s, QStringLiteral(PROJECT_ID ".store")}}, -1});
    s.asyncCall(z);
}

// Progress bar on the panel icon, the signal Telegram uses too
void Queue::reportToPanel()
{
    auto z = QDBusMessage::createSignal(u"/Installation"_s, u"com.canonical.Unity.LauncherEntry"_s, u"Update"_s);
    z.setArguments({u"application://"_s + QStringLiteral(PROJECT_ID ".store.desktop"), QVariantMap{{u"progress"_s, m_isRunning ? m_isRunning->progress.ratio : 0.0}, {u"progress-visible"_s, m_isRunning != nullptr}}});
    QDBusConnection::sessionBus().send(z);
}
