# The C++ KWin plugin (kwin-plugin/) is built separately with CMake, see README.md.
PREFIX ?= /usr
DESTDIR ?=
LIBDIR = $(DESTDIR)$(PREFIX)/lib/plasma-mobile-back-gesture
UNITDIR = $(DESTDIR)$(PREFIX)/lib/systemd/user
UDEVDIR = $(DESTDIR)$(PREFIX)/lib/udev/rules.d
SCRIPTDIR = $(DESTDIR)$(PREFIX)/share/kwin/scripts/backgesture

install:
	install -Dm755 src/back-gesture $(LIBDIR)/back-gesture
	install -Dm644 systemd/plasma-mobile-back-gesture.service $(UNITDIR)/plasma-mobile-back-gesture.service
	sed -i 's|/usr/lib/plasma-mobile-back-gesture/|$(PREFIX)/lib/plasma-mobile-back-gesture/|' \
		$(UNITDIR)/plasma-mobile-back-gesture.service
	install -d $(UNITDIR)/graphical-session.target.wants
	ln -sf ../plasma-mobile-back-gesture.service $(UNITDIR)/graphical-session.target.wants/plasma-mobile-back-gesture.service
	install -Dm644 udev/72-plasma-mobile-back-gesture.rules $(UDEVDIR)/72-plasma-mobile-back-gesture.rules
	install -Dm644 kwin-script/metadata.json $(SCRIPTDIR)/metadata.json
	install -Dm644 kwin-script/contents/code/main.js $(SCRIPTDIR)/contents/code/main.js

check:
	python3 -m py_compile src/back-gesture
	sh -n tests/edge-test.sh
	python3 -c 'import json,sys; [json.load(open(f)) for f in ("kwin-script/metadata.json", "kwin-plugin/metadata.json")]'
	python3 -B tests/test_back_gesture.py

.PHONY: install check
