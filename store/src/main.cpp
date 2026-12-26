// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "store.h"
#include "programs.h"
#include "launches.h"

int main(int argc, char **argv)
{
    static Sit network;
    return runApp(argc, argv, "store", "StoreApp", [](QApplication &app, QQmlApplicationEngine &engine) {
        auto *store = new Store(&app);
        if (!store->signIn(app.arguments().value(1)))
            std::quick_exit(0);
        store->begin();
        engine.setNetworkAccessManagerFactory(&network);
        qmlRegisterSingletonInstance("StoreApp.Core", 1, 0, "Store", store);
        qmlRegisterSingletonInstance("StoreApp.Core", 1, 0, "Programs", new Programs(&app));
        QObject::connect(&engine, &QQmlApplicationEngine::objectCreated, store, [store](QObject *o) { store->setWindow(qobject_cast<QWindow *>(o)); });
    });
}
