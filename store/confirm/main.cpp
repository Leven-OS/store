// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// Install confirmation window run by leven-installation; data on stdin, "yes"/"ne" on stdout
#include "design.h"
#include <LayerShellQt/Window>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QUrl>
#include <cstdio>

using LS = LayerShellQt::Window;
using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral(PROJECT_ID ".confirm"));
    app.setDesktopFileName(QStringLiteral(PROJECT_ID ".store"));
    Design::prepare(app, "confirm");
    QFile input;
    if (!input.open(stdin, QIODevice::ReadOnly))
        return 2;
    QVariantMap u = QJsonDocument::fromJson(input.readAll()).object().toVariantMap();
    if (u[u"id"_s].toString().isEmpty())
        return 2;
    const QLocale l;
    for (const auto &k : {u"downloadSize"_s, u"takesSpace"_s})
        u[k + "Text"_L1] = l.formattedDataSize(u[k].toLongLong(), 1, QLocale::DataSizeSIFormat);
    if (const QString i = u[u"icon"_s].toString(); i.startsWith(u'/'))
        u[u"icon"_s] = QUrl::fromLocalFile(i).toString();

    QQmlEngine machine;
    machine.addImportPath(u"qrc:/"_s);
    QObject::connect(&machine, &QQmlEngine::quit, &app, &QGuiApplication::quit);
    QQmlComponent c(&machine, u"ConfirmApp"_s, u"Confirmation"_s);
    const std::unique_ptr<QObject> o(c.createWithInitialProperties({{u"details"_s, u}}));
    auto *window = qobject_cast<QQuickWindow *>(o.get());
    if (!window) {
        qWarning() << c.errors();
        return 2;
    }
    auto *v = LS::get(window);
    v->setScope(u"menu"_s);
    v->setLayer(LS::LayerOverlay);
    v->setAnchors(LS::Anchors(LS::AnchorTop) | LS::AnchorBottom | LS::AnchorLeft | LS::AnchorRight);
    v->setExclusiveZone(-1);
    v->setKeyboardInteractivity(LS::KeyboardInteractivityExclusive);
    window->show();
    app.exec();
    printf(window->property("consent").toBool() ? "yes\n" : "ne\n");
    return 0;
}
