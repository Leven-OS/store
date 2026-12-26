// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// leven-apps command: app search for scripts and AI agents, always outputs one JSON
#include "catalog.h"
#include "work.h"
#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QThread>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <cstdio>

using namespace Qt::StringLiterals;

namespace {
enum Code { Done = 0, Internal = 1, Usage = 2, NotHere = 3, Rejected = 4, Expired = 5, DriveFull = 6, WithoutWindow = 7, Sit = 8, Disk = 9, StillRunning = 10, Unavailable = 11 };

int listing(QJsonObject o, int code = Done)
{
    o["schema"_L1] = 1;
    o["ok"_L1] = code == Done;
    const QByteArray d = QJsonDocument(o).toJson(QJsonDocument::Compact);
    printf("%s\n", d.constData());
    return code;
}

int error(int code, const QString &word, const QString &sentence) { return listing({{u"error"_s, word}, {u"message"_s, sentence}}, code); }

// Flathub texts are by strangers: one line, limited length, no control characters
QString shorten(QString t, int most)
{
    static const QRegularExpression controlChars(u"[\\p{Cc}\\p{Cf}]+"_s);
    t = t.replace(controlChars, u" "_s).simplified();
    return t.size() > most ? t.left(most - 1) + u'…' : t;
}

QJsonObject appJson(const Entry &p, const QJsonObject &installed)
{
    const QJsonObject n = installed[p.id].toObject();
    QJsonObject o{{u"id"_s, p.id}, {u"name"_s, shorten(p.label, 100)}, {u"summary"_s, shorten(p.summary, 200)}, {u"developer"_s, shorten(p.author, 100)},
        {u"verified"_s, p.verified}, {u"proprietary"_s, p.licence.contains("proprietary"_L1, Qt::CaseInsensitive)}, {u"version"_s, shorten(p.version, 40)}, {u"installed"_s, !n.isEmpty()}};
    if (!n.isEmpty())
        o["scope"_L1] = n["system"_L1].toBool() ? u"system"_s : u"user"_s;
    return o;
}

QJsonArray permissions(const QJsonArray &smi)
{
    static const QHash<QString, QString> words{{u"system"_s, u"full-system"_s}, {u"files"_s, u"files"_s}, {u"docs"_s, u"documents"_s}, {u"pictures"_s, u"pictures"_s}, {u"music"_s, u"music"_s},
        {u"videos"_s, u"videos"_s}, {u"downloads"_s, u"downloads"_s}, {u"area"_s, u"desktop"_s}, {u"internet"_s, u"internet"_s}, {u"sound"_s, u"sound"_s}, {u"devices"_s, u"devices"_s}, {u"printing"_s, u"printing"_s}};
    QJsonArray v;
    for (const auto &s : smi)
        v << words.value(s.toString(), s.toString());
    return v;
}

// What is happening with the app; does not start the service just to ask
QJsonObject job(const QString &id)
{
    const auto s = QDBusConnection::sessionBus();
    const QString name = QStringLiteral(PROJECT_ID ".Installation");
    if (!s.isConnected() || !s.interface()->isServiceRegistered(name))
        return {};
    const auto o = s.call(QDBusMessage::createMethodCall(name, u"/Installation"_s, name, u"status"_s), QDBus::Block, 5000);
    const auto tasks = QJsonDocument::fromJson(o.arguments().value(0).toString().toUtf8()).object()["tasks"_L1].toArray();
    for (const auto &u : tasks) {
        if (u.toObject()["id"_L1] == id)
            return u.toObject();
    }
    return {};
}

constexpr auto USAGE_HELP = "Usage: leven-apps search <query> [--limit N] | info <id> | list | status <id> | install <id> [--wait S] | remove <id> [--wait S]";

struct Problem { int code; QString sentence; };
Problem problem(const QString &word)
{
    static const QHash<QString, Problem> v{
        {u"usage"_s, {Usage, u"This is not a valid app id."_s}}, {u"not_found"_s, {NotHere, u"No such app on Flathub."_s}},
        {u"denied"_s, {Rejected, u"The person declined the request. Do not ask again and do not install it another way."_s}},
        {u"timeout"_s, {Expired, u"The person did not answer in time."_s}}, {u"busy"_s, {DriveFull, u"Another request is waiting for an answer."_s}},
        {u"rate_limited"_s, {DriveFull, u"The person declined recently. Do not ask again now."_s}}, {u"no_session"_s, {WithoutWindow, u"The request window cannot be shown here."_s}},
        {u"network"_s, {Sit, u"Flathub cannot be reached."_s}}, {u"no_catalog"_s, {Sit, u"The app list is not downloaded yet. Open the store once while online."_s}},
        {u"disk_full"_s, {Disk, u"There is not enough disk space."_s}}, {u"not_allowed"_s, {Unavailable, u"The app is running or was installed for the whole computer."_s}},
        {u"cancelled"_s, {Unavailable, u"The work was cancelled."_s}}};
    return v.value(word, {Internal, u"Something went wrong."_s});
}
int reportProblem(const QString &word) { const Problem p = problem(word); return error(p.code, p.code == Internal ? u"internal"_s : word, p.sentence); }

bool isInstalled(const QString &id) { return Work::overview(false)["installed"_L1].toObject().contains(id); }

// Requests and waits for the user and completion; on timeout the job keeps running
int requestChange(const QString &id, bool removeButton, int waitSeconds)
{
    const QDeadlineTimer end(waitSeconds * 1000);
    const QString name = QStringLiteral(PROJECT_ID ".Installation");
    const auto s = QDBusConnection::sessionBus();
    if (!s.isConnected())
        return reportProblem(u"no_session"_s);
    auto z = QDBusMessage::createMethodCall(name, u"/Requests"_s, QStringLiteral(PROJECT_ID ".Requests1"), removeButton ? u"Remove"_s : u"Install"_s);
    z << id;
    const auto o = s.call(z, QDBus::Block, waitSeconds * 1000);
    if (o.type() == QDBusMessage::ErrorMessage)
        return reportProblem(end.hasExpired() || o.errorName() == "org.freedesktop.DBus.Error.NoReply"_L1 ? u"timeout"_s : u"internal"_s);
    const QJsonObject v = QJsonDocument::fromJson(o.arguments().value(0).toString().toUtf8()).object();
    if (v.contains("error"_L1))
        return reportProblem(v["error"_L1].toString());
    const QString goal = removeButton ? u"not_installed"_s : u"installed"_s;
    if (v["status"_L1] == goal)
        return listing({{u"id"_s, id}, {u"status"_s, goal}});
    while (!end.hasExpired()) {
        const QJsonObject u = job(id);
        if (u["status"_L1] == "error"_L1) {
            const QString c = u["error"_L1].toString();
            return reportProblem(c == "network"_L1 || c == "trust"_L1 ? u"network"_s : c == "spot"_L1 ? u"disk_full"_s : c == "missing"_L1 ? u"not_found"_s : c == "is_running"_L1 ? u"not_allowed"_s : u"internal"_s);
        }
        // The job vanishes when done or cancelled; the disk tells which
        if (u.isEmpty())
            return isInstalled(id) != removeButton ? listing({{u"id"_s, id}, {u"status"_s, goal}}) : reportProblem(u"cancelled"_s);
        QThread::msleep(400);
    }
    return listing({{u"id"_s, id}, {u"status"_s, removeButton ? u"removing"_s : u"installing"_s}, {u"message"_s, u"Approved and still running, check status."_s}}, StillRunning);
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral(PROJECT_ID ".apps"));
    QStringList a = app.arguments().mid(1);
    int most = 10, waitSeconds = 100;
    if (const auto i = a.indexOf("--limit"_L1); i >= 0) {
        bool ok = false;
        most = a.value(i + 1).toInt(&ok);
        if (!ok || most < 1 || most > 50)
            return error(Usage, u"usage"_s, u"--limit must be 1 to 50"_s);
        a.remove(i, 2);
    }
    if (const auto i = a.indexOf("--wait"_L1); i >= 0) {
        bool ok = false;
        waitSeconds = a.value(i + 1).toInt(&ok);
        if (!ok || waitSeconds < 1 || waitSeconds > 3600)
            return error(Usage, u"usage"_s, u"--wait must be 1 to 3600 seconds"_s);
        a.remove(i, 2);
    }
    const QString co = a.value(0);
    static const QRegularExpression validLength(u"^[A-Za-z_][\\w-]*(\\.[\\w-]+){2,}$"_s);
    const bool single = co == "info"_L1 || co == "status"_L1 || co == "install"_L1 || co == "remove"_L1;
    if (!(co == "search"_L1 ? a.size() >= 2 : co == "list"_L1 ? a.size() == 1 : single && a.size() == 2 && validLength.match(a[1]).hasMatch()))
        return error(Usage, u"usage"_s, QString::fromLatin1(USAGE_HELP));

    if (co == "install"_L1 || co == "remove"_L1)
        return requestChange(a[1], co == "remove"_L1, waitSeconds);
    if (co == "status"_L1) {
        const QJsonObject u = job(a[1]);
        const QString status = u["status"_L1].toString();
        if (status == "error"_L1)
            return listing({{u"id"_s, a[1]}, {u"status"_s, u"failed"_s}});
        if (!u.isEmpty())
            return listing({{u"id"_s, a[1]}, {u"status"_s, status == "waiting"_L1 || status == "offlineCount"_L1 ? u"waiting"_s : u"installing"_s}, {u"progress"_s, u["ratio"_L1].toDouble()}});
        return listing({{u"id"_s, a[1]}, {u"status"_s, isInstalled(a[1]) ? u"installed"_s : u"not_installed"_s}});
    }

    const QJsonObject installedApps = Work::overview(false)["installed"_L1].toObject();
    const Catalog catalog = Catalog::common();
    if (co == "list"_L1) {
        QJsonArray v;
        for (auto i = installedApps.begin(); i != installedApps.end(); ++i) {
            const QJsonObject n = i->toObject();
            Entry p;
            if (const Entry *z = catalog.find(i.key()))
                p = *z;
            else {
                p.id = i.key();
                p.label = n["label"_L1].toString();
                p.summary = n["summary"_L1].toString();
            }
            p.version = n["version"_L1].toString();
            v << appJson(p, installedApps);
        }
        return listing({{u"apps"_s, v}});
    }
    if (catalog.blank())
        return error(Sit, u"no_catalog"_s, u"The app list is not downloaded yet. Open the store once while online."_s);
    if (co == "search"_L1) {
        QJsonArray v;
        for (const Entry *p : catalog.search(a.mid(1).join(u' '), {}, most))
            v << appJson(*p, installedApps);
        return listing({{u"apps"_s, v}});
    }
    const Entry *p = catalog.find(a[1]);
    if (!p)
        return error(NotHere, u"not_found"_s, u"No such app on Flathub."_s);
    QJsonObject o = appJson(*p, installedApps);
    // Size and permissions only Flathub knows; offline the rest is returned
    if (const QJsonObject d = Work::specifics(p->ref); d.contains("downloadSize"_L1)) {
        o["downloadBytes"_L1] = d["downloadSize"_L1];
        o["installedBytes"_L1] = d["takesSpace"_L1];
        o["permissions"_L1] = permissions(d["smi"_L1].toArray());
    }
    return listing({{u"app"_s, o}});
}
