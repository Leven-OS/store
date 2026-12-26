// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#include "requests.h"
#include "queue.h"
#include "catalog.h"
#include <KDesktopFile>
#include <QCoreApplication>
#include <QDBusConnectionInterface>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace {
constexpr int PERSON_WAIT = 90'000;
constexpr qint64 AFTER_REJECTION = 3600, FAILURE_WINDOW = 600;
constexpr int MAX_FAILURES = 3;

QString text(const QJsonObject &o) { return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)); }

QByteArray fromProc(qint64 pid, const char *co)
{
    QFile f(u"/proc/%1/%2"_s.arg(pid).arg(QLatin1StringView(co)));
    return f.open(QIODevice::ReadOnly) ? f.read(65536) : QByteArray();
}

// Name of the windowed app owning the process, from its cgroup: app-org.kde.konsole-1234.scope
QString windowApp(qint64 pid)
{
    static const QRegularExpression group(u"/app-(?:flatpak-)?([^/]+?)(?:@[^/@]*)?(?:-\\d+)?\\.(?:scope|service)"_s);
    QString id = group.match(QString::fromUtf8(fromProc(pid, "cgroup"))).captured(1);
    id.replace(u"\\x2d"_s, u"-"_s);
    const QString file = id.isEmpty() ? QString() : QStandardPaths::locate(QStandardPaths::ApplicationsLocation, id + ".desktop"_L1);
    return file.isEmpty() ? QString() : KDesktopFile(file).readName();
}

// Who asked; indicative only, a program can choose any name
QString who(qint64 pid)
{
    static const QStringList skip{u"leven-apps"_s, u"bash"_s, u"sh"_s, u"dash"_s, u"zsh"_s, u"fish"_s, u"timeout"_s, u"env"_s, u"setsid"_s, u"nohup"_s, u"xdg-dbus-proxy"_s};
    static const QStringList interpreters{u"node"_s, u"python3"_s, u"python"_s, u"bun"_s, u"deno"_s, u"ruby"_s, u"perl"_s, u"MainThread"_s};
    const QString app = windowApp(pid);
    QString program;
    for (int i = 0; i < 12 && pid > 1; ++i) {
        const QByteArray status = fromProc(pid, "stat");
        const auto od = status.indexOf('('), to_ = status.lastIndexOf(')');
        if (od < 0 || to_ < od)
            break;
        QString name = QString::fromUtf8(status.mid(od + 1, to_ - od - 1));
        if (interpreters.contains(name)) {
            // A script is identified by its file, not the interpreter
            for (const QByteArray &c : fromProc(pid, "cmdline").split('\0').mid(1)) {
                if (!c.isEmpty() && !c.startsWith('-')) {
                    name = QFileInfo(QString::fromUtf8(c)).fileName();
                    break;
                }
            }
        }
        if (!skip.contains(name)) {
            program = name;
            break;
        }
        pid = status.mid(to_ + 2).split(' ').value(1).toLongLong();
    }
    static const QRegularExpression odd_chars(u"[^\\w .+-]"_s, QRegularExpression::UseUnicodePropertiesOption);
    program = program.remove(odd_chars).left(40);
    return app.isEmpty() || app == program ? program : program.isEmpty() ? app : u"%1 (%2)"_s.arg(program, app);
}
}

Requests::Requests(Queue &queue, const QString &file, QObject *parent)
    : QObject(parent), m_queue(queue), m_file(file)
{
    m_queries.setMaxThreadCount(1);
    m_expiryTimer.setSingleShot(true);
    m_expiryTimer.setInterval(PERSON_WAIT);
#ifdef TEST_WINDOW
    if (qEnvironmentVariableIsSet("LEVEN_TRIAL_WAITING"))
        m_expiryTimer.setInterval(qEnvironmentVariableIntValue("LEVEN_TRIAL_WAITING"));
#endif
    connect(&m_expiryTimer, &QTimer::timeout, this, [this] { failure(false); error(u"timeout"_s); });
    // A requester that quit does not wait, its window is closed
    m_requester.setConnection(QDBusConnection::sessionBus());
    m_requester.setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(&m_requester, &QDBusServiceWatcher::serviceUnregistered, this, [this] { if (m_request) error(u"cancelled"_s); });
    load();
}

Requests::~Requests()
{
    if (m_window) {
        m_window->disconnect(this);
        m_window->kill();
        m_window->waitForFinished(1000);
    }
    m_queries.waitForDone();
}

QString Requests::Install(const QString &appId) { return submitRequest(appId, false); }
QString Requests::Remove(const QString &appId) { return submitRequest(appId, true); }
QString Requests::submitRequest(const QString &appId, bool removeButton)
{
    if (!calledFromDBus())
        return {};
    const QString ne = receive(appId, removeButton, message());
    if (!ne.isEmpty())
        return text({{u"error"_s, ne}});
    setDelayedReply(true);
    return {};
}
void Requests::withoutReply(const QString &id, bool removeButton, const QDBusMessage &message)
{
    if (const QString ne = receive(id, removeButton, message); ne.isEmpty())
        m_request->shouldReply = false;
    else
        qInfo("Change %s requested by another program: %s", qPrintable(id), qPrintable(ne));
}

QString Requests::receive(const QString &id, bool removeButton, const QDBusMessage &message)
{
    static const QRegularExpression validLength(u"^[A-Za-z_][\\w-]*(\\.[\\w-]+){2,}$"_s);
    if (id.size() > 255 || !validLength.match(id).hasMatch())
        return u"usage"_s;
    const qint64 ted = QDateTime::currentSecsSinceEpoch();
    m_failures.removeIf([ted](qint64 t) { return t > ted || ted - t > FAILURE_WINDOW; });
    m_rejectedOnes.removeIf([ted](const auto &i) { return i.value() > ted || ted - i.value() > AFTER_REJECTION; });
    if (m_request)
        return u"busy"_s;
    if (m_rejectedOnes.contains(id) || m_failures.size() >= MAX_FAILURES)
        return u"rate_limited"_s;
    const qint64 pid = QDBusConnection::sessionBus().interface()->servicePid(message.service());
    // A remote requester: the user at the computer would not know what it is about
    if (pid <= 0 || fromProc(pid, "environ").contains("SSH_CONNECTION="))
        return u"no_session"_s;

    m_request = std::make_unique<Request>();
    m_request->message = message;
    m_request->id = id;
    m_request->removeButton = removeButton;
    m_request->requester = who(pid);
    m_requester.setWatchedServices({message.service()});
    m_queue.hold(true);
    // The service gets all window data itself; the requester passes no text
    m_queries.start([this, id, removeButton, order = ++m_order] {
        const QJsonObject installed = Work::overview(false)["installed"_L1].toObject()[id].toObject();
        QJsonObject u{{u"installed"_s, !installed.isEmpty()}, {u"system"_s, installed["system"_L1]}, {u"takesSpace"_s, installed["takesSpace"_L1]}, {u"label"_s, installed["label"_L1]}};
        const Catalog catalog = removeButton || !installed.isEmpty() ? Catalog::common(true) : Catalog::common();
        if (const Entry *p = catalog.find(id)) {
            u["label"_L1] = p->label;
            u["ref"_L1] = p->ref;
            u["icon"_L1] = p->icon;
            u["author"_L1] = p->author;
            u["verified"_L1] = p->verified;
            if (!removeButton && installed.isEmpty()) {
                const QJsonObject d = Work::specifics(p->ref);
                for (auto i = d.begin(); i != d.end(); ++i)
                    u[i.key()] = i.value();
            }
        } else if (catalog.blank()) {
            u["withoutList"_L1] = true;
        }
        QMetaObject::invokeMethod(this, [this, u, order] {
            // The requester may have quit and another arrived meanwhile
            if (m_request && m_order == order)
                detected(u);
        }, Qt::QueuedConnection);
    });
    return {};
}

void Requests::detected(const QJsonObject &u)
{
    Request &z = *m_request;
    const bool installed = u["installed"_L1].toBool();
    z.label = u["label"_L1].toString(z.id);
    z.ref = u["ref"_L1].toString();
    z.icon = u["icon"_L1].toString();
    if (z.removeButton) {
        if (!installed)
            return end({{u"status"_s, u"not_installed"_s}});
        if (u["system"_L1].toBool())
            return error(u"not_allowed"_s);
        return window(u);
    }
    if (installed)
        return end({{u"status"_s, u"installed"_s}});
    if (z.ref.isEmpty())
        return error(u["withoutList"_L1].toBool() ? u"no_catalog"_s : u"not_found"_s);
    // Without size and permissions the user cannot decide
    if (!u.contains("downloadSize"_L1)) {
        const QString proc = u["error"_L1].toString();
        return error(proc == "missing"_L1 ? u"not_found"_s : proc == "spot"_L1 ? u"disk_full"_s : proc == "network"_L1 || proc == "trust"_L1 ? u"network"_s : u"internal"_s);
    }
    window(u);
}

void Requests::window(const QJsonObject &u)
{
    QJsonObject v{{u"id"_s, m_request->id}, {u"removeButton"_s, m_request->removeButton}, {u"label"_s, m_request->label}, {u"requester"_s, m_request->requester}};
    for (const auto k : {"icon"_L1, "author"_L1, "verified"_L1, "downloadSize"_L1, "takesSpace"_L1, "smi"_L1})
        v[k] = u[k];
    QString program = QCoreApplication::applicationDirPath() + "/leven-confirm"_L1;
#ifdef TEST_WINDOW
    program = qEnvironmentVariable("LEVEN_TRIAL_WINDOW", program);
#endif
    auto *p = new QProcess(this);
    m_window = p;
    p->setProcessChannelMode(QProcess::ForwardedErrorChannel);
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart && p == m_window)
            error(u"no_session"_s);
    });
    connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus how) {
        if (p != m_window || !m_request)
            return;
        const QByteArray word = p->readAllStandardOutput().trimmed();
        if (how != QProcess::NormalExit || code != 0 || (word != "yes" && word != "ne"))
            return error(u"no_session"_s);
        if (word == "ne") {
            failure(true);
            return error(u"denied"_s);
        }
        const Request z = *m_request;
        z.removeButton ? m_queue.remove(z.id) : m_queue.enqueueInstallation(z.ref, z.label, z.icon);
        end({{u"status"_s, z.removeButton ? u"removing"_s : u"installing"_s}});
    });
    p->start(program, {});
    p->write(QJsonDocument(v).toJson(QJsonDocument::Compact));
    p->closeWriteChannel();
    m_expiryTimer.start();
}

void Requests::end(const QJsonObject &answer)
{
    m_expiryTimer.stop();
    m_requester.setWatchedServices({});
    if (QProcess *p = m_window) {
        m_window = nullptr;
        p->disconnect(this);
        if (p->state() == QProcess::NotRunning) {
            p->deleteLater();
        } else {
            connect(p, &QProcess::finished, p, &QObject::deleteLater);
            p->kill();
        }
    }
    if (m_request && m_request->shouldReply)
        QDBusConnection::sessionBus().send(m_request->message.createReply(text(answer)));
    m_request.reset();
    m_queue.hold(false);
}

void Requests::failure(bool rejected)
{
    const qint64 ted = QDateTime::currentSecsSinceEpoch();
    m_failures << ted;
    if (rejected)
        m_rejectedOnes[m_request->id] = ted;
    save();
}

// The idle service quits after a minute, so limits persist on disk
void Requests::load()
{
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object(), when = o["rejectedOnes"_L1].toObject();
    for (auto i = when.begin(); i != when.end(); ++i)
        m_rejectedOnes[i.key()] = i->toInteger();
    for (const auto &t : o["failures"_L1].toArray())
        m_failures << t.toInteger();
}

void Requests::save() const
{
    QJsonObject when;
    for (auto i = m_rejectedOnes.begin(); i != m_rejectedOnes.end(); ++i)
        when[i.key()] = i.value();
    QJsonArray failures;
    for (qint64 t : m_failures)
        failures << t;
    QDir().mkpath(QFileInfo(m_file).path());
    QSaveFile f(m_file);
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(QJsonObject{{u"rejectedOnes"_s, when}, {u"failures"_s, failures}}).toJson()) < 0 || !f.commit())
        qWarning("Cannot save request limits: %s", qPrintable(f.errorString()));
}
