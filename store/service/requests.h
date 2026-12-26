// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QHash>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QThreadPool>
#include <QTimer>

class Queue;

// Requests of other programs and AI agents (leven-apps); the user decides in a window
class Requests : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", PROJECT_ID ".Requests1")
public:
    Requests(Queue &queue, const QString &file, QObject *parent = nullptr);
    ~Requests() override;
    // Direct install or remove call not awaiting a result; the user is asked anyway
    void withoutReply(const QString &id, bool removeButton, const QDBusMessage &message);
public Q_SLOTS:
    // Replies once the user decides: {"status": ...} or {"error": ...}
    Q_SCRIPTABLE QString Install(const QString &appId);
    Q_SCRIPTABLE QString Remove(const QString &appId);
private:
    struct Request {
        QDBusMessage message;
        QString id, ref, label, icon, requester;
        bool removeButton = false, shouldReply = true;
    };
    // Returns the rejection reason, or empty if it will ask
    QString receive(const QString &id, bool removeButton, const QDBusMessage &message);
    QString submitRequest(const QString &appId, bool removeButton);
    void detected(const QJsonObject &details);
    void window(const QJsonObject &details);
    void end(const QJsonObject &answer);
    void error(const QString &word) { end({{QStringLiteral("error"), word}}); }
    void failure(bool rejected);
    void load();
    void save() const;

    Queue &m_queue;
    QString m_file;
    std::unique_ptr<Request> m_request;
    quint64 m_order = 0;
    QPointer<QProcess> m_window;
    QTimer m_expiryTimer;
    QDBusServiceWatcher m_requester;
    QThreadPool m_queries;
    QHash<QString, qint64> m_rejectedOnes;
    QList<qint64> m_failures;
};
