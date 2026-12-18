#!/bin/sh
# Tests the KWin plugin backgesture-edge in a separate, invisible KWin (on the phone or on a desktop) without touching the
# running session. Usage: edge-test.sh [PLUGIN_PATH] - PLUGIN_PATH contains kwin/plugins/backgesture-edge.so
# (default: the installed one). Output: what the app and what the service receive for each finger movement.
# Needs kwin_wayland, dbus-run-session, python3 with PyGObject/GTK4, busctl.
if [ -z "$EDGE_TEST_INNER" ]; then
	T=$(mktemp -d) && cp "$0" "$T/test.sh" && mkdir -m700 "$T/run" "$T/home"
	env -i EDGE_TEST_INNER="$T" PATH="$PATH" LANG=C.UTF-8 HOME="$T/home" XDG_RUNTIME_DIR="$T/run" QT_PLUGIN_PATH="$1" \
		timeout 60 dbus-run-session -- sh "$T/test.sh" 2>/dev/null | grep -E '^(==|  App|  Service|KWin|loaded)'
	rm -rf "$T"
	exit
fi
cd "$EDGE_TEST_INNER" || exit 1
export KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 GTK_A11Y=none GSK_RENDERER=cairo WAYLAND_DISPLAY=wayland-rand GDK_BACKEND=wayland
cat > finger.py <<'PY'
# talks to org_kde_kwin_fake_input directly over the Wayland socket
import os, socket, struct, sys, time
s = socket.socket(socket.AF_UNIX); s.connect(os.path.join(os.environ['XDG_RUNTIME_DIR'], os.environ['WAYLAND_DISPLAY']))
def call(obj, op, data=b''): s.sendall(struct.pack('=IHH', obj, op, 8 + len(data)) + data)
def text(t):
	b = t.encode() + b'\0'
	return struct.pack('=I', len(b)) + b + b'\0' * (-len(b) % 4)
fix = lambda v: int(v * 256)
call(1, 1, struct.pack('=I', 2)); call(1, 0, struct.pack('=I', 3))	# get_registry, sync
buf, name = b'', None
while name is None or buf:
	buf += s.recv(65536)
	while len(buf) >= 8:
		obj, op, n = struct.unpack('=IHH', buf[:8])
		if len(buf) < n: break
		if obj == 2 and op == 0:
			nr, l = struct.unpack('=II', buf[8:16])
			if buf[16:16 + l - 1] == b'org_kde_kwin_fake_input': name = nr
		buf = buf[n:]
call(2, 0, struct.pack('=I', name) + text('org_kde_kwin_fake_input') + struct.pack('=II', 4, 4))
call(4, 0, text('edge-test') + text('test')); time.sleep(.4)	# the touch device only appears now
for word in sys.argv[1:]:
	w = word.split(',')
	if w[0] == 's': time.sleep(int(w[1]) / 1000); continue
	if w[0] == 'u': call(4, 6, struct.pack('=I', int(w[1])))
	else: call(4, 4 if w[0] == 'd' else 5, struct.pack('=Iii', int(w[1]), fix(float(w[2])), fix(float(w[3]))))
	call(4, 8)
time.sleep(.2)
PY
cat > window.py <<'PY'
import gi
gi.require_version('Gtk', '4.0')
from gi.repository import Gtk
def start(app):
	w = Gtk.ApplicationWindow(application=app, decorated=False)
	k = Gtk.Button(label='x'); k.connect('clicked', lambda *_: print('CLICK', flush=True)); w.set_child(k)
	w.fullscreen(); w.present()
a = Gtk.Application(application_id='org.oriole.BackGestureTestWindow'); a.connect('activate', start); a.run(None)
PY
cat > filter.py <<'PY'
import re, sys
for z in sys.stdin:
	m = re.search(r'wl_touch\S*\d\.((down|motion|up|cancel)\(.*)', z)
	if m or z.startswith('CLICK'): print('  App:', m[1] if m else 'CLICK')
PY
cat > service.py <<'PY'
from gi.repository import Gio, GLib
bus = Gio.bus_get_sync(Gio.BusType.SESSION)
bus.signal_subscribe('org.kde.KWin', 'org.oriole.BackGestureEdge', None, '/org/oriole/BackGestureEdge', None, Gio.DBusSignalFlags.NONE, lambda b, s, p, i, n, w: print(
	'  Service:', n, *(round(v) if isinstance(v, float) else v for v in w.unpack()), flush=True))
Gio.bus_own_name_on_connection(bus, 'org.oriole.BackGesture', Gio.BusNameOwnerFlags.NONE, None, None)
GLib.MainLoop().run()
PY
kwin_wayland --virtual --width 1080 --height 2400 --no-lockscreen --no-global-shortcuts --socket wayland-rand >kwin.log 2>&1 &
KWIN=$!
sleep 4
busctl --user get-property org.kde.KWin /Plugins org.kde.KWin.Plugins LoadedPlugins | grep -q '"backgesture-edge"' && echo "loaded: yes" || echo "loaded: NO"
WAYLAND_DEBUG=1 python3 window.py 2>&1 | python3 -u filter.py &
sleep 4
t() { echo "== $1"; shift; python3 finger.py "$@"; sleep .3; }
swipe() { for i in 1 2 3 4; do printf 's,15 m,0,%s,%s ' $(($1 + $3 * i)) $(($2 + $4 * i)); done; }
# Scale 1: 1 logical pixel = 1 panel pixel, edge zone 79 px
t "without service: the swipe belongs to the app" d,0,5,1000 $(swipe 5 1000 40 2) u,0
python3 service.py & sleep 2
t "tap at the far left (click)" d,0,3,1000 s,60 u,0
t "tap at the far right (click)" d,0,1077,1000 s,60 u,0
t "swipe from the left (app: cancel, service: progress)" d,0,5,1000 $(swipe 5 1000 40 2) u,0
t "swipe from the right (same)" d,0,1075,1000 $(swipe 1075 1000 -40 2) u,0
t "scroll at the edge (app)" d,0,20,1000 $(swipe 20 1000 2 40) u,0
t "long press, then drag (app)" d,0,5,1000 s,300 m,0,200,1000 u,0
t "second finger before (app)" d,0,5,1000 d,1,500,1200 m,0,200,1000 u,0 u,1
t "second finger after (service only)" d,0,5,1000 m,0,100,1000 d,1,500,1200 m,1,520,1200 m,0,200,1000 u,0 u,1
t "bottom 48 dp (app)" d,0,5,2350 $(swipe 5 2350 40 2) u,0
t "then tap in the middle (click)" d,0,500,1000 s,60 u,0
kill -0 $KWIN && echo "KWin still running" || echo "KWin CRASHED"
kill $KWIN $(jobs -p) 2>/dev/null; sleep 1; kill -9 $KWIN 2>/dev/null
