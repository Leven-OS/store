// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "catalog.h"
#include <QFileSystemWatcher>
#include <QObject>
#include <QQmlNetworkAccessManagerFactory>
#include <QVariantMap>
#include <functional>
#include <memory>

class QWindow;

// Window state: app list, installed and running; the service in service/ installs
class Store : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", PROJECT_ID ".Store")
    Q_PROPERTY(QString list READ list NOTIFY listChanged)
    Q_PROPERTY(int count READ count NOTIFY listChanged)
    // id -> { status, ratio, done, total, remaining, error, kind, label }
    Q_PROPERTY(QVariantMap tasks READ tasks NOTIFY statusChanged)
    Q_PROPERTY(QVariantMap installed READ installed NOTIFY installedChanged)
    // Apps from files: id, label, version, icon, extent, windows, deb, system
    Q_PROPERTY(QVariantList fromFiles READ fromFiles NOTIFY fromFilesChanged)
    Q_PROPERTY(QStringList removing MEMBER m_removing NOTIFY fromFilesChanged)
    // Preinstalled, from the terminal or added by hand: id, label, icon, version, extent, package, system, protect, launcher
    Q_PROPERTY(QVariantList installedApps MEMBER m_installedApps NOTIFY installedAppsChanged)
    Q_PROPERTY(QStringList updates READ updates NOTIFY statusChanged)
    // Permissions apps would gain by updating: id -> words
    Q_PROPERTY(QVariantMap newPermissions MEMBER m_newPermissions NOTIFY statusChanged)
    Q_PROPERTY(int others READ others NOTIFY statusChanged)
    Q_PROPERTY(bool isChecking READ isChecking NOTIFY statusChanged)
    Q_PROPERTY(qint64 checkedAt READ checkedAt NOTIFY statusChanged)
public:
    explicit Store(QObject *parent = nullptr);
    ~Store() override;
    // A second launch just shows the first window; false if one is running
    bool signIn(QString link);
    void begin();
    void setWindow(QWindow *window) { m_window = window; }

    QString list() const { return m_list; }
    int count() const { return m_catalog->count(); }
    QVariantMap tasks() const { return m_jobs; }
    QVariantMap installed() const { return m_installed; }
    QStringList updates() const { return m_updates; }
    int others() const { return m_others; }
    bool isChecking() const { return m_isChecking; }
    qint64 checkedAt() const { return m_checkedAt; }

    Q_INVOKABLE QVariantMap app(const QString &id) const;
    // Links may lose capitals, so matching ignores case; unknown app: empty
    Q_INVOKABLE QString byLink(const QString &id) const;
    // slova: id -> what the user might search for (Windows program names)
    Q_INVOKABLE QStringList search(const QString &query, const QStringList &recommendedSize, const QVariantMap &words) const;
    Q_INVOKABLE QStringList similar(const QString &id, const QStringList &recommendedSize, int how_many) const;
    Q_INVOKABLE QStringList partition(const QStringList &category, const QStringList &without) const;
    // Size and permissions; reply comes by signal, at once the second time
    Q_INVOKABLE QVariantMap specifics(const QString &id);
    QVariantList fromFiles() const;
    Q_INVOKABLE bool isFileRunning(const QString &id) const;
    Q_INVOKABLE bool removeFile(const QString &id);
    // System package: first computes what goes with it, then the user approves
    Q_INVOKABLE void computeRemoval(const QVariantMap &a);
    Q_INVOKABLE void removeFromComputer(const QString &id, const QStringList &willVanish);
    Q_INVOKABLE void openFile(const QString &id) const;
    Q_INVOKABLE void obtain(const QString &id, const QString &label);
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE void runUpdate(const QString &id);
    Q_INVOKABLE void updateWithPermissions(const QString &id, const QStringList &allowedPermissions);
    Q_INVOKABLE void cancel(const QString &id);
    Q_INVOKABLE void forget(const QString &id);
    Q_INVOKABLE void changePermissions(const QString &id) const;
    Q_INVOKABLE void freeSpace() const;
    Q_INVOKABLE void checkNow();
    Q_INVOKABLE bool open_up(const QString &id) const;
    Q_INVOKABLE bool canOpen(const QString &id) const;
    Q_INVOKABLE QString link() { return std::exchange(m_link, {}); }
    // Removal asked for by Settings, a store id
    Q_INVOKABLE QString takeRemoval() { return std::exchange(m_removal, {}); }

public Q_SLOTS:
    Q_SCRIPTABLE void reveal(const QString &grant, const QString &link);
Q_SIGNALS:
    void fromFilesChanged();
    void removalComputed(const QVariantMap &a, const QStringList &willVanish, bool protect);
    void installedAppsChanged();
    // differs (apt would now do something else), error
    void removalFailed(const QString &id, const QString &proc);
    void listChanged();
    void statusChanged();
    void installedChanged();
    void detailsDetected(const QString &id);
    void wantsLink();

private Q_SLOTS:
    void loadCatalogFromBus();
    void loadStatusFromBus();

private:
    QFileSystemWatcher m_watcher;
    void loadCatalog();
    void loadStatus();
    void loadInstalledApps();
    void receiveStatus(const QString &json);
    void invoke(const QString &method_name, const QVariantList &params = {}, const std::function<void(const QString &)> &done = {});
    static QString idFromLink(const QString &link);

    std::shared_ptr<const Catalog> m_catalog = std::make_shared<Catalog>();
    QString m_list = QStringLiteral("loading"), m_link, m_removal;
    QVariantList m_installedApps;
    QVariantMap m_jobs, m_installed, m_specifics;
    QStringList m_updates, m_asking, m_removing;
    QVariantMap m_newPermissions;
    int m_others = 0;
    bool m_isChecking = false, m_waiting = false, m_again = false, m_listRequested = false;
    qint64 m_checkedAt = 0;
    QWindow *m_window = nullptr;
};

// App images from the internet, cached with a size limit
class Sit : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override;
};
