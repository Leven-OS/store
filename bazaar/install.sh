#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Installs the store front page into the test Linux, run as root after each change
set -e
here=$(dirname "$(readlink -f "$0")")
install -d /etc/bazaar/pictures
install -m 644 "$here"/*.yaml /etc/bazaar/
install -m 644 "$here"/pictures/* /etc/bazaar/pictures/
# Bazaar from Flathub cannot see /etc without this
flatpak override --system --filesystem=host-etc:ro io.github.kolunmi.Bazaar
