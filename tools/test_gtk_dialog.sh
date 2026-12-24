#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Starts DeSmuME for GTK 3, opens HD Texture Packs... and saves screenshots. Needs no game.
# Run it in a virtual display: xvfb-run -a dbus-run-session -- tools/test_gtk_dialog.sh path/to/desmume
set -eu
actions() {
	method=$1; shift
	gdbus call --session --dest org.desmume.DeSmuME --object-path /org/desmume/DeSmuME --method "org.gtk.Actions.$method" "$@"
}
export XDG_CONFIG_HOME="$(mktemp -d)" GDK_BACKEND=x11 SDL_AUDIODRIVER=dummy NO_AT_BRIDGE=1
"$1" & pid=$!
trap 'kill $pid 2>/dev/null || true' EXIT
find_window() {
	for _ in $(seq 50); do
		xdotool search --onlyvisible --name "$1" 2>/dev/null | head -n 1 | grep . && return
		kill -0 $pid
		sleep 0.2
	done
	echo "FAILED: no window named $1" >&2
	return 1
}
main=$(find_window DeSmuME)
actions List | grep -q "'texture-packs'" || { echo 'FAILED: no texture-packs action' >&2; exit 1; }
xdotool windowfocus --sync "$main" key alt+c
sleep 1
import -window root texture-menu-gtk.png
xdotool key Escape Escape
# The call returns only after the window is closed.
actions Activate texture-packs '[]' '{}' >/dev/null &
dialog=$(find_window 'HD Texture Packs')
sleep 1
import -window root texture-dialog-gtk.png
xdotool windowfocus "$dialog" key Escape
sleep 1
if xdotool search --onlyvisible --name 'HD Texture Packs' >/dev/null 2>&1; then echo 'FAILED: Escape does not close it' >&2; exit 1; fi
kill -0 $pid
echo 'Texture pack window test passed'
