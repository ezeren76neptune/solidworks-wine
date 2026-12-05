#!/bin/bash
# taskbar-harness.sh: test tools/build/swtaskbar.dll + the winex11 patch without touching the desktop.
# Starts a headless KWin (own D-Bus session, own rootless Xwayland), runs tabtest.exe (tabtest.c,
# built next to this script) in a scratch prefix there, activates the minimized
# document proxies the way the taskbar does (KWin activateWindow on the window), and checks what
# KWin and the program saw: each pick switches the document once (no restore loop), the frame's X11
# title starts with the active document, the active
# document has no entry of its own (the frame stands for it), every other document is a minimized
# entry that is in the taskbar but skips Alt+Tab and the pager, and the frame is active and keeps
# its taskbar and Alt+Tab entry.
# Needs tools/build/swtaskbar.dll (tools/build-pe.sh), kwin_wayland, xprop, qdbus-qt6, and
#   x86_64-w64-mingw32-gcc -O2 -o tabtest.exe tabtest.c -lole32 -luuid -luser32
# usage: taskbar-harness.sh SCRATCHDIR      (scratch prefix SCRATCHDIR/pfx is made on first use)
# Exit code = number of failures.
# The headless KWin quits by itself when the inner part exits (--exit-with-session). Never kill $PPID
# in the inner part: KWin starts it detached, so its parent is the desktop's systemd --user manager,
# and SIGTERM to that logs the whole desktop session out (it did, 2026-12-04).
HERE="$(cd "$(dirname "$0")" && pwd)"
SW_WINE="$HERE/../../bin/sw-wine"
if [ -z "${TB_INNER:-}" ]; then
    DIR=$(readlink -f "${1:?usage: taskbar-harness.sh SCRATCHDIR}"); mkdir -p "$DIR"
    export WINEPREFIX="$DIR/pfx" TB_DIR="$DIR" TB_INNER=1
    if [ ! -e "$WINEPREFIX/system.reg" ]; then
        "$SW_WINE" wineboot -i >/dev/null 2>&1; "$SW_WINE" wineserver -w
    fi
    "$SW_WINE" wine cmd /c exit >/dev/null 2>&1     # registers swtaskbar.dll in the prefix
    "$SW_WINE" wineserver -w
    : >"$DIR/harness.log"
    timeout 120 dbus-run-session -- env -u DISPLAY -u WAYLAND_DISPLAY kwin_wayland --virtual --xwayland \
        --socket "swtb-$$" --width 1280 --height 800 --exit-with-session "$(readlink -f "$0")" >"$DIR/kwin.log" 2>&1
    cat "$DIR/harness.log"
    exit "$(grep -c '^FAIL' "$DIR/harness.log")"
fi

DIR=$TB_DIR; export WINEPREFIX="$DIR/pfx"
exec >"$DIR/harness.log" 2>&1
fails=0
check() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; fails=$((fails + 1)); fi; }
win() { # window id of the client whose WM_NAME is $1
    for w in $(xprop -root _NET_CLIENT_LIST | grep -o '0x[0-9a-f]*'); do
        [ "$(xprop -id "$w" WM_NAME | cut -d'"' -f2)" = "$1" ] && { echo "$w"; return; }
    done; }
wmstate() { xprop -id "$1" WM_STATE | grep -o 'window state: [A-Za-z]*' | cut -d' ' -f3; }
netstate() { xprop -id "$1" _NET_WM_STATE | sed 's/.*= //'; }
active() { [ $(($(xprop -root _NET_ACTIVE_WINDOW | grep -o '0x[0-9a-f]*'))) = $(($1)) ]; }
frame() { for w in $(xprop -root _NET_CLIENT_LIST | grep -o '0x[0-9a-f]*'); do
    case "$(xprop -id "$w" WM_NAME | cut -d'"' -f2)" in *" - tabtest"|"tabtest - "*) echo "$w"; return;; esac; done; }
dump() { echo "== $1"
    for w in $(xprop -root _NET_CLIENT_LIST | grep -o '0x[0-9a-f]*'); do
        echo "  $(xprop -id "$w" WM_NAME | cut -d'"' -f2): $(wmstate "$w") [$(netstate "$w")]$(active "$w" && echo ' ACTIVE')"
    done; }
pick() { # what the taskbar does when a window's entry is picked
    f=$(mktemp --suffix=.js)
    echo "for (const w of workspace.windowList()) if (w.caption == \"$1\") workspace.activeWindow = w;" >"$f"
    id=$(qdbus-qt6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$f" "pick$RANDOM")
    qdbus-qt6 org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null; rm -f "$f"; }
count() { grep -c "^activated $1" "$DIR/tabtest.log"; }

cd ~ && WINEDEBUG=-all "$SW_WINE" wine "Z:${HERE//\//\\}\\tabtest.exe" 40 >"$DIR/tabtest.log" 2>&1 &
sleep 10
state() { # $1 = the active document, $2 = when
    local d w
    dump "$2"
    for d in Doc1 Doc2 Doc3; do
        w=$(win "$d.sldprt")
        if [ "$d" = "$1" ]; then
            check "$2: $d (active) has no entry of its own" "[ -z '$w' ] || [ \"\$(wmstate $w)\" = Withdrawn ]"
        else
            check "$2: $d is a minimized entry, out of Alt+Tab and the pager" \
                "[ -n '$w' ] && [ \"\$(wmstate $w)\" = Iconic ] && n=\$(netstate $w) && [[ \$n == *SKIP_SWITCHER* && \$n == *SKIP_PAGER* && \$n != *SKIP_TASKBAR* ]]"
        fi
    done
    check "$2: frame shows $1, keeps taskbar and Alt+Tab" \
        "f=\$(frame); [ \"\$(xprop -id \$f WM_NAME | cut -d'\"' -f2)\" = '$1.sldprt - tabtest' ] && [[ \$(netstate \$f) != *SKIP* ]]"
}
state Doc2 "start"      # tabtest's own SC_RESTORE check leaves Doc2 active
for d in Doc3 Doc1; do
    before=$(count "$d")
    pick "$d.sldprt"; sleep 3
    n1=$(( $(count "$d") - before ))
    state "$d" "after picking $d"
    check "picking $d: frame is the active window" "active \$(frame)"
    sleep 5; n2=$(( $(count "$d") - before ))
    check "picking $d switches the document once ($n1, after 5 s $n2)" "[ $n1 -ge 1 ] && [ $n1 -le 3 ] && [ $n2 = $n1 ]"
done
wait
grep -E '^(PASS|FAIL)' "$DIR/tabtest.log" | sed 's/^/tabtest: /'
grep -q '^0 failures' "$DIR/tabtest.log" || { echo "FAIL tabtest's own checks"; fails=$((fails + 1)); }
echo "$fails failures"
"$SW_WINE" wineserver -k 2>/dev/null     # the scratch prefix's only
