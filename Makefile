CXX ?= g++
MOC ?= $(shell pkg-config --variable=libexecdir Qt6Core)/moc
QT = Qt6Quick Qt6DBus Qt6Widgets libdrm epoxy
CPPFLAGS = -I/usr/include/kwin $(addprefix -I/usr/include/KF6/,KConfig KConfigCore KConfigGui KCoreAddons KWindowSystem KGlobalAccel) $(shell pkg-config --cflags $(QT)) -Isrc -Ibuild
KWIN_VERSION := $(shell awk '/^\#define KWIN_PLUGIN_VERSION_STRING / {gsub(/"/,"",$$3); print $$3}' /usr/include/kwin/config-kwin.h)
ifneq ($(filter 6.3.%,$(KWIN_VERSION)),)
CPPFLAGS += -DFRAMECUT_KWIN_6_3
else ifneq ($(filter 6.6.%,$(KWIN_VERSION)),)
CPPFLAGS += -DFRAMECUT_KWIN_6_6
endif
CXXFLAGS = -std=c++23 -fPIC -O1 -g1 -Wall -Wextra
LIBS = $(shell pkg-config --libs $(QT)) -lkwin -lKF6ConfigCore -lKF6CoreAddons -lKF6GlobalAccel
PLUGINS = build/kwin/effects/plugins
all: $(PLUGINS)/framecut.so build/framecut
build $(PLUGINS):
	mkdir -p $@
build/%.moc: src/%.cpp src/%.json | build
	$(MOC) $(CPPFLAGS) $< -o $@
build/driver.moc: tests/driver.cpp tests/driver.json | build
	$(MOC) $(CPPFLAGS) $< -o $@
VERSION = $(shell python3 -c 'import json;print(json.load(open("src/framecut.json"))["KPlugin"]["Version"])')
build/fixture/framecut.so: VERSION = fixture
$(PLUGINS)/framecut.so build/fixture/framecut.so: src/framecut.cpp src/frozen.cpp src/frozen.h src/overlay.cpp src/layout.cpp src/overlay.h src/clicks.h src/screeneffect.h src/painttypes.h build/framecut.moc Makefile /usr/include/kwin/config-kwin.h | $(PLUGINS)
	mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DFRAMECUT_VERSION='"$(VERSION)"' -fvisibility=hidden -fvisibility-inlines-hidden -shared -Wl,-z,defs $(filter %.cpp,$^) -o $@ $(LIBS)
	printf '%s %s\n' "$$(uname -m)" "$(KWIN_VERSION)" > $(@D)/target
build/test-plugins/kwin/effects/plugins/driver.so: tests/driver.cpp src/screeneffect.h src/painttypes.h build/driver.moc | $(PLUGINS)
	mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -shared -Wl,-z,defs $(filter %.cpp,$^) -o $@ $(LIBS)
build/pulse: tests/pulse.cpp | build
	$(CXX) $(CXXFLAGS) $< -o $@ $(shell pkg-config --cflags --libs Qt6Widgets)
test-build: all build/test-plugins/kwin/effects/plugins/driver.so build/pulse
PROTOCOL = protocol/zkde-screencast-unstable-v1.xml
build/cast.h: $(PROTOCOL) | build
	wayland-scanner client-header $< $@
build/cast.o: $(PROTOCOL) | build
	wayland-scanner private-code $< build/cast.c
	$(CC) -c -fPIC build/cast.c -o $@
CLIPBOARD = protocol/ext-data-control-v1.xml
build/clipboard.h: $(CLIPBOARD) | build
	wayland-scanner client-header $< $@
build/clipboard.o: $(CLIPBOARD) | build
	wayland-scanner private-code $< build/clipboard.c
	$(CC) -c -fPIC build/clipboard.c -o $@
APP = Qt6Widgets Qt6DBus libpipewire-0.3 wayland-client
build/framecut: src/companion.cpp src/files.cpp src/files.h src/editor.cpp src/shot.cpp src/shot.h src/record.cpp src/record.h src/clicks.h src/clipboard.cpp build/clipboard.o build/clipboard.h build/cast.o build/cast.h | build
	$(CXX) $(CXXFLAGS) -Ibuild -I/usr/include/KPipeWire $(filter %.cpp %.o,$^) -o $@ $(shell pkg-config --cflags --libs $(APP)) -lKPipeWire

.PHONY: all test-build test demo clean
test: test-build build/layout-test $(if $(wildcard build/previous/framecut.so),,build/fixture/framecut.so)
	build/layout-test
	tests/nested settings
	tests/nested conflict
	tests/nested shortcuts
	tests/nested cursor
	tests/nested cursor125 --width 1500 --height 1000
	tests/nested cursor165 --width 1980 --height 1320
	tests/nested freeze
	tests/nested interaction
	tests/nested options
	tests/nested clipboard
	tests/nested remember
	tests/nested suite
	tests/nested record
	tests/nested record-clicks
	tests/nested record-window
	tests/nested outputs --scale 1.65 --output-count 2
	tests/nested native --width 3072 --height 1920
	tests/nested window
	tests/nested markup
	tests/nested recovery
	tests/nested install
	tests/nested upgrade
	tests/nested startup

demo: test-build
	tests/nested demo

clean:
	rm -rf build

build/layout-test: tests/layout.cpp src/layout.cpp src/overlay.h src/clicks.h src/painttypes.h | build
	$(CXX) $(CXXFLAGS) -Isrc $(filter %.cpp,$^) -o $@ $(shell pkg-config --cflags --libs Qt6Gui)
