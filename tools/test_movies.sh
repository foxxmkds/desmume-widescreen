#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Plays and records movies with a tiny test game in both Linux programs. Needs no commercial game.
# Run it in a virtual display: xvfb-run -a dbus-run-session -- tools/test_movies.sh path/to/desmume path/to/desmume-cli
set -eu
gtk=$1 cli=$2 here=$(dirname "$0") root=$PWD
export XDG_CONFIG_HOME="$(mktemp -d)" GDK_BACKEND=x11 SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy SDL_RENDER_DRIVER=software NO_AT_BRIDGE=1
work=$(mktemp -d) pid= window=
python3 "$here/make_movie_test.py" "$work"
trap 'kill $pid 2>/dev/null || true' EXIT
fail() { echo "FAILED: $1" >&2; import -window root "$root/movie-failure.png" || true; exit 1; }
action() {
	method=$1; shift
	gdbus call --session --dest org.desmume.DeSmuME --object-path /org/desmume/DeSmuME --method "org.gtk.Actions.$method" "$@"
}
start() { # window name, program, arguments
	name=$1; shift
	"$@" & pid=$!
	for _ in $(seq 50); do
		window=$(xdotool search --onlyvisible --name "$name" 2>/dev/null | head -n 1)
		[ -z "$window" ] || return 0
		kill -0 $pid 2>/dev/null || fail "$1 stopped"
		sleep 0.2
	done
	fail "no window from $1"
}
stop() { kill -0 $pid 2>/dev/null || fail 'the program crashed'; "$@"; wait $pid || fail 'the program did not quit cleanly'; }
quit_gtk() { action Activate quit '[]' '{}' >/dev/null; }
quit_cli() { kill -TERM $pid; } # a background program ignores INT
colour() {
	import -window "$window" miff:- 2>/dev/null | convert miff:- -gravity center -crop 9x9+0+40 +repage -scale '1x1!' -depth 8 \
		-format '%[fx:round(255*r)] %[fx:round(255*g)] %[fx:round(255*b)]' info: 2>/dev/null |
		awk '{ print ($2 > 200 && $1 < 60 && $3 < 60 ? "green" : $3 > 200 && $1 < 60 && $2 < 60 ? "blue" : "other: " $0) }'
}
expect() { # colour, what it shows
	for _ in $(seq 50); do [ "$(colour)" != "$1" ] || { echo "ok: $2"; return 0; }; sleep 0.2; done
	fail "$2 (the screen is $(colour))"
}

# Every menu entry needs an action. The HUD depends on libagg. Movies need a game.
start DeSmuME "$gtk"
known=$(action List)
for name in $(sed -n -e '/<!--/,/-->/d' -e "s/.*'action'>app\.\([^<]*\)<.*/\1/p" "$here/../desmume/src/frontend/posix/gtk/menu.ui" | grep -v '^hud_' | sort -u); do
	echo "$known" | grep -q "'$name'" || fail "the menu entry $name has no action"
done
echo 'ok: every menu entry has an action'
for name in recordmovie playmovie stopmovie; do
	action Describe $name | grep -q '((false' || fail "$name is available without a game"
done
echo 'ok: movies are unavailable without a game'
stop quit_gtk

for program in gtk cli; do
	eval "path=\$$program"
	[ $program = gtk ] && title=DeSmuME || title=Desmume
	start "$title" "$path" "$work/test.nds"
	expect blue "$program: no key is held at first"
	[ $program = cli ] || action Describe playmovie | grep -q '((true' || fail 'playmovie is unavailable with a game'
	stop quit_$program

	start "$title" "$path" --disable-sound --num-cores 2 --play-movie "$work/test.dsm" "$work/test.nds"
	expect green "$program: the game gets the keys of the movie"
	stop quit_$program

	start "$title" "$path" --play-movie "$work/missing.dsm" "$work/test.nds"
	expect blue "$program: a missing movie does not stop the game"
	stop quit_$program

	start "$title" "$path" --record-movie "$work/$program.dsm" "$work/test.nds"
	expect blue "$program: recording starts"
	xdotool windowfocus --sync "$window" keydown x
	expect green "$program: the game gets the keys while recording"
	sleep 2 # long enough to see it on playback
	xdotool keyup x
	expect blue "$program: the key is released"
	stop quit_$program
	grep -q '^|0|\.\{13\}000' "$work/$program.dsm" && grep -q '^|0|\.\{7\}A\.\{5\}000' "$work/$program.dsm" || fail "$program: the recording lacks the keys"
	echo "ok: $program: the recording has the keys"

	start "$title" "$path" --play-movie "$work/$program.dsm" "$work/test.nds"
	expect green "$program: the recording plays back"
	stop quit_$program
done

# The options of the GTK program
cp "$work/test.nds" "$work/Test: Part 2.nds"
path=$(realpath "$gtk")
cd "$work"
start DeSmuME "$path" --disable-limiter 'Test: Part 2.nds'
expect blue 'gtk: a game with a colon in its name opens'
action Describe enablefpslimiter | grep -q '<false>' || fail '--disable-limiter has no effect'
stop quit_gtk
start DeSmuME "$path" --record-movie again.dsm test.nds
expect blue 'gtk: recording starts'
action Describe enablefpslimiter | grep -q '<true>' || fail '--disable-limiter is still on after a restart'
echo 'ok: gtk: --disable-limiter is only for one run'
xdotool windowfocus --sync "$window" keydown x
expect green 'gtk: the game gets the keys while recording'
xdotool keyup x
expect blue 'gtk: the key is released'
timeout 20 "$path" || fail 'starting the program a second time failed'
timeout 20 "$path" test.nds || fail 'starting the program a second time with a game failed'
sleep 1
expect blue 'gtk: starting the program a second time uses the same window'
xdotool windowfocus --sync "$window" keydown x
expect green 'gtk: the game runs in it'
xdotool keyup x
stop quit_gtk
grep -q '^|0|\.\{7\}A\.\{5\}000' again.dsm || fail 'starting the program a second time overwrote the recording'
echo 'ok: gtk: starting the program a second time keeps the recording'
echo 'Movie test passed'
