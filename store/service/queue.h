// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "work.h"
#include <KJob>
#include <QDBusContext>
#include <QDBusMessage>
#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QThreadPool>
#include <QTimer>
#include <functional>

class KUiServerV2JobTracker;

// One install, removal or update; a KJob so KDE shows and cancels its progress
class Job : public KJob
{
    Q_OBJECT
public:
    Work::Kind kind = Work::Kind::Installation;
    QString id, label, icon, status = QStringLiteral("waiting"), error;
    qint64 isMissing = 0;
    // Times waited for internet; not a failed attempt
    int offlineCount = 0;
    bool isReported = false;
    QStringList refs, allowedPermissions;
    // fingerprint: revert to an earlier version; isAutomatic: result not reported
    QString fingerprint;
    bool isAutomatic = false;
    int attempts = 0;
    Work::Progress progress;
    std::shared_ptr<Work::Cancellation> cancellation = std::make_shared<Work::Cancellation>();

    Job() { setCapabilities(Killable); }
    void start() override {}
    void begin();
    void offset(const Work::Progress &p);
    void end(const Work::Outcome &v);
    QJsonObject describe() const;
Q_SIGNALS:
    void wantsCancel();
protected:
    bool doKill() override;
private:
    QElapsedTimer m_isRunning, m_motion;
    qint64 m_speedSince = 0, m_speedBytes = 0, m_speed = 0;
};

// Queue on D-Bus; persisted and resumed after a crash, at most three times
class Queue : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", PROJECT_ID ".Installation")
public:
    explicit Queue(const QString &file, QObject *parent = nullptr);
    ~Queue() override;
    void resume();
    // Handler of requests from other programs: asks the user in a window
    void setRequests(const std::function<void(const QString &id, bool removeButton, const QDBusMessage &message)> &submitRequest) { m_submitRequest = submitRequest; }
    void enqueueInstallation(const QString &ref, const QString &label, const QString &icon);
    // The service does not quit while the user is answering
    void hold(bool yes) { m_pendingQueries += yes ? 1 : -1; watchActivity(); }

public Q_SLOTS:
    // All the window needs as JSON: tasks, installed, updates, checkedAt
    Q_SCRIPTABLE QString status();
    // Store installs right away; for other programs a window asks
    Q_SCRIPTABLE void install(const QString &ref, const QString &label, const QString &icon);
    Q_SCRIPTABLE void remove(const QString &id);
    Q_SCRIPTABLE void runUpdate(const QString &id);
    // User approved the new permissions; if it wants even more, asks again
    Q_SCRIPTABLE void updateWithPermissions(const QString &id, const QStringList &allowedPermissions);
    Q_SCRIPTABLE void cancel(const QString &id);
    Q_SCRIPTABLE void forget(const QString &id);
    Q_SCRIPTABLE QString specifics(const QString &ref);
    // Reverts to the version before the last update and holds it until a newer one
    Q_SCRIPTABLE void undo(const QString &id);
    Q_SCRIPTABLE void setAutomatic(bool yes);
    // Refreshes the list and updates; without "hned" at most once per 20 hours
    Q_SCRIPTABLE void checkNow(bool immediateLimit);
Q_SIGNALS:
    Q_SCRIPTABLE void changed();
    Q_SCRIPTABLE void listChanged();

private Q_SLOTS:
    // NetworkManager: 70 = connected to the internet
    void networkChanged(uint status) { if (status == 70) attemptNetwork(); }

private:
    bool callsUs() const;
    void reportForeign();
    void add(Job *u);
    Job *find(const QString &id) const;
    void further();
    void done(Job *u, const Work::Outcome &v);
    void attemptNetwork();
    void watchFolders();
    void loadOverview(bool fromNetwork);
    void save();
    void autoUpdate();
    void writeHistory();
    void notify(const Job &u);
    void reportToPanel();
    void watchActivity();

    QString m_file;
    QList<Job *> m_jobs;
    Job *m_isRunning = nullptr;
    QThreadPool m_work, m_queries;
    QJsonObject m_installed;
    QStringList m_updates;
    QJsonObject m_newPermissions;
    // Last updates, newest first; m_versionsBefore: app state before it started
    QJsonArray m_history;
    QJsonObject m_versionsBefore, m_held;
    bool m_previousAuto = false, m_automatically = true, m_autoAfterwards = false;
    QString m_autoError;
    std::function<void(const QString &, bool, const QDBusMessage &)> m_submitRequest;
    // Known per-user apps; the user is told if one appears without us
    QStringList m_known;
    bool m_haveKnown = false, m_ours = false;
    qint64 m_checkedAt = 0;
    bool m_isChecking = false;
    int m_pendingQueries = 0;
    QTimer m_end, m_change, m_elsewhereTimer, m_network, m_heartbeat;
    QFileSystemWatcher m_watcher;
    KUiServerV2JobTracker *m_tracker;
};
