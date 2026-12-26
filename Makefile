export MACOSX_DEPLOYMENT_TARGET = 13.0
APP = build/SwipeToControl.app
BIN = $(APP)/Contents/MacOS/SwipeToControl
.PHONY: app test install
app: test build/AppIcon.icns

build/AppIcon.icns: Icons.swift
	mkdir -p build/AppIcon.iconset
	swift -module-cache-path build/ModuleCache Icons.swift
	iconutil -c icns build/AppIcon.iconset -o $@
app:
	mkdir -p $(APP)/Contents/MacOS
	mkdir -p $(APP)/Contents/Resources
	cp build/AppIcon.icns build/MenuTemplate*.png $(APP)/Contents/Resources/
	cp -R en.lproj ru.lproj $(APP)/Contents/Resources/
	cp Info.plist $(APP)/Contents/
	clang -Wall -O2 -fblocks -c bridge.c -o build/bridge.o
	swiftc -module-cache-path build/ModuleCache -target $(shell uname -m)-apple-macosx13.0 -swift-version 5 -O -import-objc-header bridge.h main.swift Settings.swift build/bridge.o -o $(BIN)
	codesign --force --sign - $(APP)
	codesign --verify --strict $(APP)
test:
	mkdir -p build
	cc -std=c11 -Wall -Wextra test.c -o build/test
	./build/test
ifeq ($(shell uname),Darwin)
	clang -Wall -fblocks scroll_test.c -framework CoreGraphics -framework CoreFoundation -o build/scroll_test
	./build/scroll_test
	clang -Wall -fblocks Diagnostics/sequence_test.c -framework CoreGraphics -framework CoreFoundation -o build/sequence_test
	./build/sequence_test
endif
install: app
	mkdir -p "$(HOME)/Applications"
	ditto $(APP) "$(HOME)/Applications/SwipeToControl.app"
	open "$(HOME)/Applications/SwipeToControl.app"
