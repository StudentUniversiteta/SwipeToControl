#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
app=build/SwipeProbe.app
mkdir -p "$app/Contents/MacOS"
cp Diagnostics/Info.plist "$app/Contents/"
clang -Wall -fobjc-arc -fblocks -O2 Diagnostics/Probe.m -framework Cocoa -o "$app/Contents/MacOS/SwipeProbe"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
