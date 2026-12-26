// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "queue.h"
#include "requests.h"
#include <KSignalHandler>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QStandardPaths>
#include <QTranslator>
#include <csignal>

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral(PROJECT_ID ".installation"));
    // KJob would quit the service with the last job, stranding the queue
    app.setQuitLockEnabled(false);
    QTranslator translator;
    if (translator.load(QLocale(), u"installation"_s, u"_"_s, u":/translations"_s))
        app.installTranslator(&translator);
    // Logout: cancel cleanly and continue after login
    KSignalHandler::self()->watchSignal(SIGTERM);
    KSignalHandler::self()->watchSignal(SIGINT);
    QObject::connect(KSignalHandler::self(), &KSignalHandler::signalReceived, &app, &QCoreApplication::quit);

    Queue queue(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/"_s + QStringLiteral(PROJECT_ID) + u"/installation.json"_s);
    queue.resume();
    Requests requests(queue, QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + u"/"_s + QStringLiteral(PROJECT_ID) + u"/requests.json"_s);
    queue.setRequests([&requests](const QString &id, bool removeButton, const QDBusMessage &z) { requests.withoutReply(id, removeButton, z); });
    auto s = QDBusConnection::sessionBus();
    s.registerObject(u"/Installation"_s, &queue, QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals);
    s.registerObject(u"/Requests"_s, &requests, QDBusConnection::ExportScriptableSlots);
    if (!s.registerService(QStringLiteral(PROJECT_ID ".Installation"))) {
        qWarning("Service is already running, exiting");
        return 0;
    }
    return app.exec();
}
