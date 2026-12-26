// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "programs.h"
#include "downloads.h"
#include "launches.h"
#include <QFileInfo>
#include <QUrl>

int main(int argc, char **argv)
{
    return runApp(argc, argv, "downloads", "DownloadsApp", [](QApplication &app, QQmlApplicationEngine &engine) {
        const bool unavailable = app.arguments().value(1) == QLatin1String("--unavailable");
        const QString a = unavailable ? QString() : app.arguments().value(1);
        const QString file = a.startsWith(QLatin1String("file:")) ? QUrl(a).toLocalFile() : a;
        qmlRegisterSingletonInstance("DownloadsApp.Core", 1, 0, "Programs", new Programs(&app));
        qmlRegisterSingletonInstance("DownloadsApp.Core", 1, 0, "Downloads", new Downloads(file, unavailable ? app.arguments().value(2) : QString(), &app));
        engine.setInitialProperties({{QStringLiteral("file"), QFileInfo(file).fileName()}});
    });
}
