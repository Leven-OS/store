// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "appimage.h"
#include "deb.h"
#include "windows.h"
#include <QFileInfo>
#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QThreadPool>
#include <QVariantMap>

class Catalog;

class Downloads : public QObject
{
    Q_OBJECT
    // Empty if not AppImage: error, label, version, icon, inStore, installed, installedVersion
    Q_PROPERTY(QVariantMap appimage READ appimage CONSTANT)
    // .deb and similar, empty = none: kind, name, origin, inStore
    Q_PROPERTY(QVariantMap bundle READ bundle CONSTANT)
    // Windows program: error label version icon window installed installedVersion matching inStore storeTitle
    Q_PROPERTY(QVariantMap windows READ windows NOTIFY statusChanged)
    // .deb: reader, error, label, version, icon, proc, installed, installedVersion, matching, inStore, plan
    Q_PROPERTY(QVariantMap deb READ deb NOTIFY statusChanged)
    Q_PROPERTY(bool inTrash READ inTrash NOTIFY statusChanged)
    // Program that failed to start from the menu: id, label, motor (no Windows support)
    Q_PROPERTY(QVariantMap unavailable READ unavailable CONSTANT)
    // "", secret (waiting for admin), motor (downloading support), preparation, is_running, done, error
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    // Why it failed: spot, network, motor, nothing, is_running
    Q_PROPERTY(QString proc READ proc NOTIFY statusChanged)
    Q_PROPERTY(double ratio READ ratio NOTIFY statusChanged)
    Q_PROPERTY(bool waitingForNetwork READ waitingForNetwork NOTIFY statusChanged)
    // Extra bytes to download if Windows program support is missing
    Q_PROPERTY(qint64 downloadSize READ downloadSize NOTIFY statusChanged)
public:
    explicit Downloads(const QString &file, const QString &unavailable = {}, QObject *parent = nullptr);
    ~Downloads() override;
    QVariantMap appimage() const { return m_map; }
    QVariantMap bundle() const { return m_bundle; }
    QVariantMap windows() const { return m_windows; }
    QVariantMap deb() const { return m_deb; }
    bool inTrash() const { return m_inTrash; }
    QVariantMap unavailable() const { return m_unavailable; }
    QString proc() const { return m_why; }
    double ratio() const { return m_ratio; }
    bool waitingForNetwork() const { return m_waitingForNetwork; }
    qint64 downloadSize() const { return m_downloadSize; }
    QString status() const { return m_status; }
    Q_INVOKABLE void install();
    Q_INVOKABLE void printers() const { QProcess::startDetached(QStringLiteral("leven-settings"), {QStringLiteral("printers")}); }
    Q_INVOKABLE void open_up() const;
    Q_INVOKABLE void installWindows();
    Q_INVOKABLE void installDeb(bool system);
    Q_INVOKABLE void eraseFile();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void remove();
Q_SIGNALS:
    void statusChanged();
private Q_SLOTS:
    void detectEngine();
private:
    void readDeb();
    void readWindows();
    void setStatus(const QString &status, const QString &proc = {});
    void supplementEngine();
    void continueWindows();
    const QString m_file;
    AppImage::Description m_description;
    QVariantMap m_map, m_bundle, m_windows, m_deb, m_unavailable;
    Deb::Description m_debDescription;
    Deb::Plan m_debPlan;
    // One thread: installation waits for the plan
    QThreadPool m_queue;
    Windows::Details m_details;
    QString m_status, m_why;
    double m_ratio = 0;
    bool m_inTrash = false, m_waitingForNetwork = false, m_engineSeen = false;
    qint64 m_downloadSize = 0;
    std::atomic_bool m_cancel = false;
    QTemporaryDir m_temporaryDir;
};
