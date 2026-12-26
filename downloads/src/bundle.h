// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QString>

namespace Bundle {
struct Description {
    // deb, rpm, snap, telefon, mac, windows, flatpak, flatpakref, flatpakrepo; empty = none
    QString kind;
    // Package name from the file itself; app name for flatpakref
    QString name;
    QString origin;
};
Description read(const QString &file);
}
