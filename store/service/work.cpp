// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// GLib uses "signals" as a name, so it goes before Qt
#include <flatpak/flatpak.h>
#include "work.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QStorageInfo>
#include <cerrno>
#include <pwd.h>

using namespace Qt::StringLiterals;

namespace
{
struct Cleanup { void operator()(void *o) const { if (o) g_object_unref(o); } };
template<typename T> using Obj = std::unique_ptr<T, Cleanup>;
struct Failure
{
    GError *e = nullptr;
    ~Failure() { g_clear_error(&e); }
    GError **operator&() { g_clear_error(&e); return &e; }
};
constexpr auto ORIGIN_SOURCE = "flathub";
// Flatpak keeps a disk reserve and installs nothing below it
constexpr qint64 RESERVE = 500'000'000;

Work::Outcome result(const GError *e)
{
    if (!e)
        return {u"otherFailure"_s, {}};
    const QString text = QString::fromUtf8(e->message);
    if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        return {u"cancelled"_s, {}};
    if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_NO_SPACE) || g_error_matches(e, FLATPAK_ERROR, FLATPAK_ERROR_OUT_OF_SPACE)
        // Disk full mid-download leaves only error text: Flatpak reserve or system message
        || text.contains("min-free-space"_L1) || text.contains(QString::fromUtf8(g_strerror(ENOSPC))))
        return {u"spot"_s, text};
    if (g_error_matches(e, FLATPAK_ERROR, FLATPAK_ERROR_REF_NOT_FOUND) || g_error_matches(e, FLATPAK_ERROR, FLATPAK_ERROR_REMOTE_NOT_FOUND))
        return {u"missing"_s, text};
    // Wrong clock or hotel Wi-Fi login page; waiting for internet would not help
    if (text.contains("certificate"_L1, Qt::CaseInsensitive))
        return {u"trust"_s, text};
    static const QStringList network = {u"resolve"_s, u"connect"_s, u"timed out"_s, u"timeout"_s, u"network"_s, u"transfer closed"_s, u"Recv failure"_s, u"ssl"_s, u"HTTP/2"_s};
    if (e->domain == G_RESOLVER_ERROR || g_error_matches(e, G_IO_ERROR, G_IO_ERROR_TIMED_OUT) || g_error_matches(e, G_IO_ERROR, G_IO_ERROR_HOST_NOT_FOUND)
        || g_error_matches(e, G_IO_ERROR, G_IO_ERROR_NETWORK_UNREACHABLE) || g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CONNECTION_REFUSED)
        || std::any_of(network.cbegin(), network.cend(), [&text](const QString &s) { return text.contains(s, Qt::CaseInsensitive); }))
        return {u"network"_s, text};
    return {u"otherFailure"_s, text};
}

// User installation with Flathub; restores the remote if missing or disabled
Obj<FlatpakInstallation> installation(GError **e)
{
    Obj<FlatpakInstallation> i(flatpak_installation_new_user(nullptr, e));
    if (!i)
        return i;
    Obj<FlatpakRemote> r(flatpak_installation_get_remote_by_name(i.get(), ORIGIN_SOURCE, nullptr, nullptr));
    if (r && !flatpak_remote_get_disabled(r.get()))
        return i;
    if (r) {
        flatpak_remote_set_disabled(r.get(), FALSE);
        if (!flatpak_installation_modify_remote(i.get(), r.get(), nullptr, e))
            i.reset();
        return i;
    }
    QFile f(qEnvironmentVariable("LEVEN_TRIAL_ORIGIN_SOURCE", u":/store/flathub.flatpakrepo"_s));
    if (!f.open(QIODevice::ReadOnly)) {
        g_set_error(e, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "missing source description");
        i.reset();
        return i;
    }
    const QByteArray d = f.readAll();
    GBytes *b = g_bytes_new(d.constData(), gsize(d.size()));
    r.reset(flatpak_remote_new_from_file(ORIGIN_SOURCE, b, e));
    g_bytes_unref(b);
    if (!r || !flatpak_installation_add_remote(i.get(), r.get(), TRUE, nullptr, e))
        i.reset();
    return i;
}

// System apps: any logged-in user may update them, only admin may remove
struct Cast
{
    Obj<FlatpakInstallation> kde;
    QStringList refs;
    bool system = false;
};
bool isPresent(FlatpakInstallation *i, const QString &ref)
{
    const QStringList d = ref.split(u'/');
    if (d.size() != 4)
        return false;
    const auto kind = d[0] == "app"_L1 ? FLATPAK_REF_KIND_APP : FLATPAK_REF_KIND_RUNTIME;
    return bool(Obj<FlatpakInstalledRef>(flatpak_installation_get_installed_ref(i, kind, d[1].toUtf8().constData(), d[2].toUtf8().constData(), d[3].toUtf8().constData(), nullptr, nullptr)));
}
// Splits work by installation; the same runtime may be in both
std::vector<Cast> split(const QStringList &refs, bool onlyOne, GError **e)
{
    std::vector<Cast> v;
    Cast mine{installation(e), {}, false}, allUsers{Obj<FlatpakInstallation>(flatpak_installation_new_system(nullptr, nullptr)), {}, true};
    if (!mine.kde)
        return v;
    for (const QString &r : refs) {
        const bool m = isPresent(mine.kde.get(), r), s = allUsers.kde && isPresent(allUsers.kde.get(), r);
        if (m || !s)
            mine.refs << r;
        if (s && !(m && onlyOne))
            allUsers.refs << r;
    }
    if (!mine.refs.isEmpty())
        v.push_back(std::move(mine));
    if (!allUsers.refs.isEmpty())
        v.push_back(std::move(allUsers));
    return v;
}

// Offline Flatpak says the app does not exist; querying the whole remote tells the truth
Work::Outcome proc(FlatpakInstallation *i, const GError *e)
{
    const auto v = result(e);
    if (v.error != "missing"_L1)
        return v;
    Failure s;
    GPtrArray *a = flatpak_installation_list_remote_refs_sync(i, ORIGIN_SOURCE, nullptr, &s);
    if (a) {
        g_ptr_array_unref(a);
        return v;
    }
    return result(s.e);
}

QString text(const char *t) { return QString::fromUtf8(t ? t : ""); }
QString idFrom(const QString &ref) { return ref.section(u'/', 1, 1); }

struct Transaction
{
    const std::function<void(const Work::Progress &)> *announce = nullptr;
    QHash<FlatpakTransactionOperation *, qint64> weights;
    double total = 0, done = 0, ted = 0;
    qint64 toDownload = 0, downloaded = 0;
    Work::Progress p;
    bool onlyDetect = false, lowSpace = false;
    qint64 willGrow = 0, isMissing = 0;
    QJsonObject detected;
    QString wanted;
    // Watching new permissions on update; renamed: new ref -> original
    bool watchPermissions = false;
    QStringList allowedPermissions;
    QHash<QString, QString> renamed;
    QJsonObject newPermissions;

    void report(double ratio, qint64 bytes, bool isInstalling)
    {
        // Progress never goes back, Flatpak restarts from zero for each part
        p.ratio = qBound(p.ratio, total > 0 ? (done + ted * ratio) / total : 0, 1.0);
        p.done = qBound(p.done, downloaded + bytes, toDownload);
        p.total = toDownload;
        p.isInstalling = isInstalling;
        if (announce && *announce)
            (*announce)(p);
    }
};

QStringList permissionsFrom(GKeyFile *m)
{
    if (!m)
        return {};
    gsize v = 0;
    char *d = g_key_file_to_data(m, &v, nullptr);
    const QStringList r = Work::permissions(QByteArray(d, qsizetype(v)));
    g_free(d);
    return r;
}
QStringList installedPermissions(FlatpakInstallation *i, const QString &ref)
{
    const QStringList d = ref.split(u'/');
    if (d.size() != 4)
        return {};
    Obj<FlatpakInstalledRef> r(flatpak_installation_get_installed_ref(i, FLATPAK_REF_KIND_APP, d[1].toUtf8().constData(), d[2].toUtf8().constData(), d[3].toUtf8().constData(), nullptr, nullptr));
    GBytes *b = r ? flatpak_installed_ref_load_metadata(r.get(), nullptr, nullptr) : nullptr;
    if (!b)
        return {};
    gsize n = 0;
    const auto *p = static_cast<const char *>(g_bytes_get_data(b, &n));
    const QStringList v = Work::permissions(QByteArray(p, qsizetype(n)));
    g_bytes_unref(b);
    return v;
}

// New permissions after this step, compared from the data actually being installed
void comparePermissions(FlatpakTransaction *t, FlatpakTransactionOperation *o, Transaction *s)
{
    const QString ref = text(flatpak_transaction_operation_get_ref(o));
    if (!ref.startsWith("app/"_L1) || flatpak_transaction_operation_get_operation_type(o) == FLATPAK_TRANSACTION_OPERATION_UNINSTALL)
        return;
    const QString original = s->renamed.value(ref, ref);
    Obj<FlatpakInstallation> i(flatpak_transaction_get_installation(t));
    const QStringList hadPermissions = installedPermissions(i.get(), original);
    if (hadPermissions.contains("system"_L1))
        return;
    QStringList extra;
    for (const QString &p : permissionsFrom(flatpak_transaction_operation_get_metadata(o)))
        if (!hadPermissions.contains(p) && !s->allowedPermissions.contains(p))
            extra << p;
    if (!extra.isEmpty())
        s->newPermissions[idFrom(original)] = QJsonArray::fromStringList(extra);
}

gboolean ready(FlatpakTransaction *t, gpointer u)
{
    auto *s = static_cast<Transaction *>(u);
    GList *steps = flatpak_transaction_get_operations(t);
    for (GList *k = steps; k; k = k->next) {
        auto *o = static_cast<FlatpakTransactionOperation *>(k->data);
        if (s->watchPermissions)
            comparePermissions(t, o, s);
        const bool gone = flatpak_transaction_operation_get_operation_type(o) == FLATPAK_TRANSACTION_OPERATION_UNINSTALL;
        // Translations: Flatpak reports all languages, downloads only ours
        const char *const *parts = flatpak_transaction_operation_get_subpaths(o);
        const double band = parts && *parts ? qMin(1.0, g_strv_length(const_cast<char **>(parts)) * 0.05) : 1.0;
        const auto how_many = gone ? 0 : qint64(flatpak_transaction_operation_get_download_size(o) * band);
        const auto takesSpace = gone ? 0 : qint64(flatpak_transaction_operation_get_installed_size(o) * band);
        s->toDownload += how_many;
        s->willGrow += takesSpace;
        // Even a tiny step has weight, or removal would have no progress
        s->total += qMax<qint64>(how_many, 100'000);
        if (s->onlyDetect && text(flatpak_transaction_operation_get_ref(o)) == s->wanted) {
            if (GKeyFile *m = flatpak_transaction_operation_get_metadata(o))
                s->detected["smi"_L1] = QJsonArray::fromStringList(permissionsFrom(m));
            s->detected["app"_L1] = takesSpace;
        }
    }
    g_list_free_full(steps, g_object_unref);
    if (!s->onlyDetect && !s->newPermissions.isEmpty())
        return FALSE;
    // Flatpak downloads aside and renames, so space for one copy is enough
    if (s->willGrow > 0) {
        FlatpakInstallation *i = flatpak_transaction_get_installation(t);
        Obj<GFile> path(flatpak_installation_get_path(i));
        char *c = g_file_get_path(path.get());
        const QStorageInfo disk(QString::fromUtf8(c));
        g_free(c);
        g_object_unref(i);
        s->isMissing = disk.isValid() ? qMax<qint64>(0, s->willGrow + RESERVE - disk.bytesAvailable()) : 0;
        s->lowSpace = s->isMissing > 0;
    }
    if (s->onlyDetect) {
        s->detected["downloadSize"_L1] = s->toDownload;
        s->detected["takesSpace"_L1] = s->willGrow;
        s->detected["isMissing"_L1] = s->isMissing;
        return FALSE;
    }
    return !s->lowSpace;
}

void change(FlatpakTransactionProgress *p, gpointer u)
{
    auto *s = static_cast<Transaction *>(u);
    const bool estimating = flatpak_transaction_progress_get_is_estimating(p);
    const double ratio = estimating ? 0 : flatpak_transaction_progress_get_progress(p) / 100.0;
    s->report(ratio, qint64(flatpak_transaction_progress_get_bytes_transferred(p)), ratio >= 0.99);
}
void newStep(FlatpakTransaction *, FlatpakTransactionOperation *o, FlatpakTransactionProgress *p, gpointer u)
{
    auto *s = static_cast<Transaction *>(u);
    s->ted = double(qMax<qint64>(qint64(flatpak_transaction_operation_get_download_size(o)), 100'000));
    flatpak_transaction_progress_set_update_frequency(p, 250);
    g_signal_connect(p, "changed", G_CALLBACK(change), s);
}
void stepDone(FlatpakTransaction *, FlatpakTransactionOperation *o, const char *, int, gpointer u)
{
    auto *s = static_cast<Transaction *>(u);
    s->done += s->ted;
    s->downloaded += qint64(flatpak_transaction_operation_get_download_size(o));
    s->ted = 0;
    s->report(0, 0, false);
}
gboolean stepFailed(FlatpakTransaction *, FlatpakTransactionOperation *o, const GError *e, FlatpakTransactionErrorDetails d, gpointer u)
{
    auto *s = static_cast<Transaction *>(u);
    // Missing translations are harmless, a missing runtime is not
    if (!(d & FLATPAK_TRANSACTION_ERROR_DETAILS_NON_FATAL) || g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED))
        return FALSE;
    qInfo("Secondary part %s failed: %s", flatpak_transaction_operation_get_ref(o), e->message);
    s->done += s->ted;
    s->ted = 0;
    return TRUE;
}
// A renamed app gets the new name and the old one is removed, or it gets no fixes
gboolean onRenamed(FlatpakTransaction *t, const char *sourceRef, const char *ref, const char *, const char *freshOne, const char **earlierNames, gpointer u)
{
    if (!freshOne)
        return FALSE;
    Failure e;
    if (!flatpak_transaction_add_rebase_and_uninstall(t, sourceRef, freshOne, ref, nullptr, earlierNames, &e)) {
        qInfo("Renaming %s: %s", ref, e.e ? e.e->message : "");
        return FALSE;
    }
    // A new name must not be a way to get permissions without asking
    static_cast<Transaction *>(u)->renamed[text(freshOne)] = text(ref);
    return TRUE;
}

Obj<FlatpakTransaction> transaction(FlatpakInstallation *i, GCancellable *c, Transaction &s, GError **e)
{
    Obj<FlatpakTransaction> t(flatpak_transaction_new_for_installation(i, c, e));
    if (!t)
        return t;
    flatpak_transaction_add_default_dependency_sources(t.get());
    flatpak_transaction_set_no_interaction(t.get(), TRUE);
    g_signal_connect(t.get(), "ready", G_CALLBACK(ready), &s);
    g_signal_connect(t.get(), "new-operation", G_CALLBACK(newStep), &s);
    g_signal_connect(t.get(), "operation-done", G_CALLBACK(stepDone), &s);
    g_signal_connect(t.get(), "operation-error", G_CALLBACK(stepFailed), &s);
    g_signal_connect(t.get(), "end-of-lifed-with-rebase", G_CALLBACK(onRenamed), &s);
    return t;
}

bool isRunningNow(const QString &id)
{
    GPtrArray *a = flatpak_instance_get_all();
    bool v = false;
    for (guint i = 0; i < a->len; ++i) {
        auto *b = static_cast<FlatpakInstance *>(a->pdata[i]);
        v |= flatpak_instance_is_running(b) && text(flatpak_instance_get_app(b)) == id;
    }
    g_ptr_array_unref(a);
    return v;
}

bool singlePerson()
{
#ifdef TEST_WINDOW
    if (const QByteArray z = qgetenv("LEVEN_TRIAL_PEOPLE"); !z.isEmpty())
        return z == "1";
#endif
    int people = 0;
    setpwent();
    while (const passwd *p = getpwent())
        people += p->pw_uid >= 1000 && p->pw_uid < 60000;
    endpwent();
    return people == 1;
}

// Removes unused runtimes; failure is ignored
void cleanupUnused(FlatpakInstallation *i)
{
    GPtrArray *a = flatpak_installation_list_unused_refs(i, nullptr, nullptr, nullptr);
    if (!a)
        return;
    if (a->len > 0) {
        Transaction s;
        if (auto t = transaction(i, nullptr, s, nullptr)) {
            for (guint k = 0; k < a->len; ++k) {
                char *r = flatpak_ref_format_ref(FLATPAK_REF(a->pdata[k]));
                flatpak_transaction_add_uninstall(t.get(), r, nullptr);
                g_free(r);
            }
            flatpak_transaction_run(t.get(), nullptr, nullptr);
        }
    }
    g_ptr_array_unref(a);
}
}

namespace Work
{
Cancellation::Cancellation() : m(g_cancellable_new()) {}
Cancellation::~Cancellation() { g_object_unref(m); }
void Cancellation::cancel() { g_cancellable_cancel(static_cast<GCancellable *>(m)); }

static Outcome executeOnce(FlatpakInstallation *i, bool system, const Assignment &assignment, const Cancellation &cancellation, const std::function<void(const Progress &)> &progress);

static Outcome executePart(FlatpakInstallation *i, bool system, const Assignment &assignment, const Cancellation &cancellation, const std::function<void(const Progress &)> &progress)
{
    Assignment z = assignment;
    QJsonObject skipped;
    // An app wanting more permissions is skipped so others still get fixes
    while (true) {
        Outcome v = executeOnce(i, system, z, cancellation, progress);
        if (v.error != "permissions"_L1)
            return v.newPermissions = skipped, v;
        for (auto k = v.newPermissions.begin(); k != v.newPermissions.end(); ++k)
            skipped[k.key()] = k.value();
        const auto pred = z.refs.size();
        z.refs.removeIf([&v](const QString &r) { return v.newPermissions.contains(idFrom(r)); });
        if (z.refs.isEmpty() || z.refs.size() == pred)
            return {assignment.refs.size() > 1 ? QString() : u"permissions"_s, {}, skipped};
    }
}

Outcome proved(const Assignment &assignment, const Cancellation &cancellation, const std::function<void(const Progress &)> &progress)
{
    Failure e;
    if (assignment.kind == Kind::Installation) {
        const auto i = installation(&e);
        return i ? executePart(i.get(), false, assignment, cancellation, progress) : result(e.e);
    }
    const auto parts = split(assignment.refs, assignment.kind == Kind::Removal, &e);
    if (parts.empty())
        return assignment.refs.isEmpty() ? Outcome{} : result(e.e);
    Outcome v;
    Progress pred;
    for (size_t k = 0; k < parts.size(); ++k) {
        Assignment z = assignment;
        z.refs = parts[k].refs;
        Progress latest;
        const auto cast = executePart(parts[k].kde.get(), parts[k].system, z, cancellation, [&](const Progress &p) {
            latest = p;
            Progress q = p;
            q.ratio = (double(k) + p.ratio) / double(parts.size());
            q.done += pred.total;
            q.total += pred.total;
            progress(q);
        });
        pred.total += latest.total;
        for (auto n = cast.newPermissions.begin(); n != cast.newPermissions.end(); ++n)
            v.newPermissions[n.key()] = n.value();
        if (!cast.ok() && (v.ok() || v.error == "permissions"_L1)) {
            v.error = cast.error;
            v.detail = cast.detail;
            v.isMissing = cast.isMissing;
        }
        if (cast.error == "cancelled"_L1)
            break;
    }
    // One held back of many is not an error
    if (v.error == "permissions"_L1 && assignment.refs.size() > 1)
        v.error.clear();
    return v;
}

static Outcome executeOnce(FlatpakInstallation *i, bool system, const Assignment &assignment, const Cancellation &cancellation, const std::function<void(const Progress &)> &progress)
{
    Failure e;
    auto *c = static_cast<GCancellable *>(cancellation.cancellable());
    if (assignment.kind == Kind::Removal)
        for (const QString &r : assignment.refs)
            if (isRunningNow(idFrom(r)))
                return {u"is_running"_s, {}};
    Transaction s;
    s.announce = &progress;
    // A revert gets only what it already had
    s.watchPermissions = assignment.kind == Kind::Updates && assignment.fingerprint.isEmpty();
    s.allowedPermissions = assignment.allowedPermissions;
    const auto t = transaction(i, c, s, &e);
    if (!t)
        return result(e.e);
    // Asks for admin password if removal is not allowed; never in background
    if (system && assignment.kind == Kind::Removal)
        flatpak_transaction_set_no_interaction(t.get(), FALSE);
    int stepTotal = 0;
    for (const QString &r : assignment.refs) {
        const QByteArray b = r.toUtf8();
        const bool ok = assignment.kind == Kind::Installation ? flatpak_transaction_add_install(t.get(), ORIGIN_SOURCE, b.constData(), nullptr, &e)
            : assignment.kind == Kind::Removal            ? flatpak_transaction_add_uninstall(t.get(), b.constData(), &e)
                                                       : flatpak_transaction_add_update(t.get(), b.constData(), nullptr, assignment.fingerprint.isEmpty() ? nullptr : assignment.fingerprint.toLatin1().constData(), &e);
        if (ok) {
            ++stepTotal;
            continue;
        }
        // Someone else did it meanwhile (Bazaar, command line): goal reached
        const bool alreadySatisfied = assignment.kind == Kind::Installation ? g_error_matches(e.e, FLATPAK_ERROR, FLATPAK_ERROR_ALREADY_INSTALLED) : g_error_matches(e.e, FLATPAK_ERROR, FLATPAK_ERROR_NOT_INSTALLED);
        if (!alreadySatisfied)
            return proc(i, e.e);
    }
    if (stepTotal == 0)
        return {};
    if (!flatpak_transaction_run(t.get(), c, &e)) {
        if (!s.newPermissions.isEmpty())
            return {u"permissions"_s, {}, s.newPermissions};
        if (s.lowSpace)
            return {u"spot"_s, {}, {}, s.isMissing};
        if (g_error_matches(e.e, FLATPAK_ERROR, FLATPAK_ERROR_ALREADY_INSTALLED))
            return {};
        return proc(i, e.e);
    }
    // Removes unused runtimes; shared ones only if there is a single user on the computer
    if (assignment.kind != Kind::Installation && (!system || singlePerson()))
        cleanupUnused(i);
    return {};
}

QJsonObject specifics(const QString &ref)
{
    Failure e;
    Transaction s;
    s.onlyDetect = true;
    s.wanted = ref;
    const auto i = installation(&e);
    for (const auto &c : split({ref}, true, &e))
        if (isPresent(c.kde.get(), ref))
            return {{u"smi"_s, QJsonArray::fromStringList(installedPermissions(c.kde.get(), ref))}};
    const auto t = i ? transaction(i.get(), nullptr, s, &e) : nullptr;
    if (t && flatpak_transaction_add_install(t.get(), ORIGIN_SOURCE, ref.toUtf8().constData(), nullptr, &e))
        flatpak_transaction_run(t.get(), nullptr, &e);
    if (s.detected.contains("downloadSize"_L1))
        return s.detected;
    return {{u"error"_s, (i ? proc(i.get(), e.e) : result(e.e)).error}};
}

QJsonObject newPermissions(const QStringList &refs)
{
    Failure e;
    QJsonObject v;
    for (const auto &cast : split(refs, false, &e)) {
        Transaction s;
        s.onlyDetect = s.watchPermissions = true;
        const auto t = transaction(cast.kde.get(), nullptr, s, &e);
        if (!t)
            continue;
        for (const QString &r : cast.refs)
            if (r.startsWith("app/"_L1))
                flatpak_transaction_add_update(t.get(), r.toUtf8().constData(), nullptr, nullptr, nullptr);
        flatpak_transaction_run(t.get(), nullptr, nullptr);
        for (auto n = s.newPermissions.begin(); n != s.newPermissions.end(); ++n)
            v[n.key()] = n.value();
    }
    return v;
}

QJsonObject overview(bool fromNetwork)
{
    QJsonObject installed;
    QJsonArray newer;
    QJsonObject newFingerprints;
    const auto add = [&installed](FlatpakInstallation *i, bool system) {
        GPtrArray *a = flatpak_installation_list_installed_refs_by_kind(i, FLATPAK_REF_KIND_APP, nullptr, nullptr);
        for (guint k = 0; a && k < a->len; ++k) {
            auto *r = static_cast<FlatpakInstalledRef *>(a->pdata[k]);
            char *whole = flatpak_ref_format_ref(FLATPAK_REF(r));
            installed[text(flatpak_ref_get_name(FLATPAK_REF(r)))] = QJsonObject{
                {u"ref"_s, text(whole)}, {u"label"_s, text(flatpak_installed_ref_get_appdata_name(r))}, {u"summary"_s, text(flatpak_installed_ref_get_appdata_summary(r))},
                {u"version"_s, text(flatpak_installed_ref_get_appdata_version(r))}, {u"takesSpace"_s, qint64(flatpak_installed_ref_get_installed_size(r))},
                {u"fingerprint"_s, text(flatpak_ref_get_commit(FLATPAK_REF(r)))}, {u"system"_s, system}, {u"end"_s, flatpak_installed_ref_get_eol(r) != nullptr}};
            g_free(whole);
        }
        if (a)
            g_ptr_array_unref(a);
    };
    if (GPtrArray *s = flatpak_get_system_installations(nullptr, nullptr)) {
        for (guint k = 0; k < s->len; ++k)
            add(static_cast<FlatpakInstallation *>(s->pdata[k]), true);
        g_ptr_array_unref(s);
    }
    Failure e;
    const auto i = installation(&e);
    if (!i)
        return {{u"installed"_s, installed}, {u"error"_s, result(e.e).error}};
    add(i.get(), false);
    QJsonObject v{{u"installed"_s, installed}};
    if (fromNetwork) {
        const auto detect = [&](FlatpakInstallation *kde, bool system) {
            GPtrArray *a = flatpak_installation_list_installed_refs_for_update(kde, nullptr, &e);
            if (!a)
                return false;
            for (guint k = 0; k < a->len; ++k) {
                char *whole = flatpak_ref_format_ref(FLATPAK_REF(a->pdata[k]));
                const QString ref = text(whole);
                g_free(whole);
                if (!newer.contains(ref))
                    newer << ref;
                auto *r = FLATPAK_REF(a->pdata[k]);
                // Only the user's own apps can be reverted and held
                if (system || flatpak_ref_get_kind(r) != FLATPAK_REF_KIND_APP)
                    continue;
                if (Obj<FlatpakRemoteRef> n(flatpak_installation_fetch_remote_ref_sync(kde, ORIGIN_SOURCE, FLATPAK_REF_KIND_APP, flatpak_ref_get_name(r), flatpak_ref_get_arch(r), flatpak_ref_get_branch(r), nullptr, nullptr)); n)
                    newFingerprints[text(flatpak_ref_get_name(r))] = text(flatpak_ref_get_commit(FLATPAK_REF(n.get())));
            }
            g_ptr_array_unref(a);
            return true;
        };
        if (!detect(i.get(), false)) {
            v["error"_L1] = result(e.e).error;
            return v;
        }
        if (Obj<FlatpakInstallation> s(flatpak_installation_new_system(nullptr, nullptr)); s && !detect(s.get(), true))
            qWarning("Cannot check apps for the whole computer: %s", e.e ? e.e->message : "");
        v["updates"_L1] = newer;
        v["newFingerprints"_L1] = newFingerprints;
    }
    return v;
}

Outcome refreshList()
{
    Failure e;
    const auto i = installation(&e);
    gboolean changed = FALSE;
    if (!i || !flatpak_installation_update_appstream_full_sync(i.get(), ORIGIN_SOURCE, nullptr, nullptr, nullptr, &changed, nullptr, &e))
        return result(e.e);
    return {};
}

QStringList permissions(const QByteArray &metadata)
{
    QStringList v;
    GKeyFile *k = g_key_file_new();
    if (g_key_file_load_from_data(k, metadata.constData(), gsize(metadata.size()), G_KEY_FILE_NONE, nullptr)) {
        const auto list = [k](const char *key) {
            QStringList r;
            gsize n = 0;
            char **a = g_key_file_get_string_list(k, "Context", key, &n, nullptr);
            for (gsize i = 0; i < n; ++i)
                r << text(a[i]);
            g_strfreev(a);
            return r;
        };
        const QStringList files = list("filesystems"), sockets = list("sockets"), devices = list("devices");
        const auto ma = [&files](const QString &s) { return std::any_of(files.cbegin(), files.cend(), [&s](const QString &f) { return f == s || f.startsWith(s + u':') || f.startsWith(s + u'/'); }); };
        // Running commands outside the sandbox means full access: Flatpak, systemd or whole bus
        const auto talksTo = [k](const char *s) {
            char *p = g_key_file_get_string(k, "Session Bus Policy", s, nullptr);
            const QString how = text(p);
            g_free(p);
            return how == "talk"_L1 || how == "own"_L1;
        };
        if (talksTo("org.freedesktop.Flatpak") || talksTo("org.freedesktop.systemd1") || talksTo("org.freedesktop.*") || talksTo("org.*") || talksTo("*") || sockets.contains(u"session-bus"_s))
            v << u"system"_s;
        if (ma(u"host"_s) || files.contains(u"home"_s) || files.contains(u"home:rw"_s) || files.contains(u"home:ro"_s) || files.contains(u"~"_s))
            v << u"files"_s;
        else
            for (const auto &[folder, word] : {std::pair{"xdg-documents", "docs"}, {"xdg-pictures", "pictures"}, {"xdg-music", "music"}, {"xdg-videos", "videos"}, {"xdg-download", "downloads"}, {"xdg-desktop", "area"}})
                if (ma(QString::fromLatin1(folder)))
                    v << QString::fromLatin1(word);
        // Settings and data of other programs, if writable
        if (!v.contains(u"files"_s) && std::any_of(files.cbegin(), files.cend(), [](const QString &f) {
                return (f.startsWith(u"~/"_s) || f.startsWith(u"home/"_s) || f.startsWith(u"xdg-config"_s) || f.startsWith(u"xdg-data"_s)) && !f.endsWith(u":ro"_s); }))
            v << u"other"_s;
        if (list("shared").contains(u"network"_s))
            v << u"internet"_s;
        if (sockets.contains(u"pulseaudio"_s))
            v << u"sound"_s;
        if (devices.contains(u"all"_s))
            v << u"devices"_s;
        if (sockets.contains(u"cups"_s))
            v << u"printing"_s;
    }
    g_key_file_unref(k);
    return v;
}

QStringList folders()
{
    QStringList v;
    const auto add = [&v](FlatpakInstallation *i) {
        Obj<GFile> f(flatpak_installation_get_path(i));
        char *c = g_file_get_path(f.get());
        if (QDir(text(c)).exists())
            v << text(c);
        g_free(c);
    };
    if (Obj<FlatpakInstallation> i(flatpak_installation_new_user(nullptr, nullptr)); i)
        add(i.get());
    if (GPtrArray *s = flatpak_get_system_installations(nullptr, nullptr)) {
        for (guint k = 0; k < s->len; ++k)
            add(static_cast<FlatpakInstallation *>(s->pdata[k]));
        g_ptr_array_unref(s);
    }
    // Flatpak does not restore an empty system folder, the first app there would not show
    if (const QString s = qEnvironmentVariable("FLATPAK_SYSTEM_DIR", u"/var/lib/flatpak"_s); !v.contains(s) && QDir(s).exists())
        v << s;
    return v;
}
}
