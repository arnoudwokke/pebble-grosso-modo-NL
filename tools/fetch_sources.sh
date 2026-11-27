#!/bin/sh
# SPDX-FileCopyrightText: 2026 Quartz Calibrator
# SPDX-License-Identifier: AGPL-3.0-or-later
#
# Fetches the pinned upstream sources that tools/gen_lang.py reads, as
# blobless sparse clones outside the project. Only the listed paths are
# checked out; nothing is vendored into this repository.
#
#   tools/fetch_sources.sh [DIR]   (default: $RELAXED_TIME_SOURCES or
#                                   ~/.cache/pebble-relaxed-time)
set -eu

DIR=${1:-${RELAXED_TIME_SOURCES:-$HOME/.cache/pebble-relaxed-time}}

KDE_URL=https://invent.kde.org/plasma/kdeplasma-addons.git
KDE_REV=d3f813209b017cd6d107bbaf97765bab523e3a28
PBOS_URL=https://github.com/coredevices/pebbleos.git
PBOS_REV=79b02bb46e59c5732569d64999879747ac63c04a

fetch() { # dir url rev paths...
	d=$1 url=$2 rev=$3
	shift 3
	if [ ! -d "$d/.git" ]; then
		git init -q "$d"
		git -C "$d" remote add origin "$url"
	fi
	git -C "$d" config extensions.partialClone origin
	git -C "$d" sparse-checkout set --no-cone "$@"
	git -C "$d" fetch -q --depth 1 --filter=blob:none origin "$rev"
	git -C "$d" -c advice.detachedHead=false checkout -q FETCH_HEAD
	echo "$d @ $(git -C "$d" rev-parse HEAD)"
}

mkdir -p "$DIR"
fetch "$DIR/kdeplasma-addons" "$KDE_URL" "$KDE_REV" \
	/applets/fuzzy-clock/ \
	/po/fr/plasma_applet_org.kde.plasma.fuzzyclock.po \
	/po/de/plasma_applet_org.kde.plasma.fuzzyclock.po \
	/po/es/plasma_applet_org.kde.plasma.fuzzyclock.po \
	/po/it/plasma_applet_org.kde.plasma.fuzzyclock.po \
	/po/pt/plasma_applet_org.kde.plasma.fuzzyclock.po
fetch "$DIR/pebbleos" "$PBOS_URL" "$PBOS_REV" \
	'/resources/*/base/resource_map.json' \
	'/resources/*/base/pbf/' \
	'/resources/normal/base/ttf/*.json' \
	/docs/reference/formats/font.md \
	/tools/generate_native_sdk/exported_symbols.json
