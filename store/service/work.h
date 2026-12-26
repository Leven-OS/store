// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <functional>
#include <memory>

// All Flatpak calls; blocking, use a worker thread; per-user installs from Flathub only
namespace Work
{
enum class Kind { Installation, Removal, Updates };
// allowedPermissions: newly approved; fingerprint: revert to this version, one app only
struct Assignment { Kind kind = Kind::Installation; QStringList refs, allowedPermissions; QString fingerprint = {}; };

// error: network, trust, spot, missing, is_running, cancelled, permissions, otherFailure; isMissing: bytes, 0 = unknown
struct Outcome { QString error, detail; QJsonObject newPermissions = {}; qint64 isMissing = 0; bool ok() const { return error.isEmpty(); } };

struct Progress { double ratio = 0; qint64 done = 0, total = 0; bool isInstalling = false; };

class Cancellation
{
public:
    Cancellation();
    ~Cancellation();
    void cancel();
    void *cancellable() const { return m; }
private:
    void *m;
};

Outcome proved(const Assignment &assignment, const Cancellation &cancellation, const std::function<void(const Progress &)> &progress);
// Download size, disk size and permissions; queries the network only
QJsonObject specifics(const QString &ref);
QJsonObject overview(bool fromNetwork);
// Permissions apps would gain by updating {id: [words]}; queries the network only
QJsonObject newPermissions(const QStringList &refs);
Outcome refreshList();
QStringList permissions(const QByteArray &metadata);
QStringList folders();
}
