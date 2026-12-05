#!/bin/zsh
# Package the iPad build for sideloading.
#
#   ./tools/package_ipad.sh
#
# Produces, in dist/:
#   StringTheory-iPad-<ver>.ipa          Payload/String Theory.app  (AltStore, Sideloadly, TrollStore …)
#   StringTheory-iPad-<ver>-app.zip      the bare .app               (Xcode / Apple Configurator)
#
# The binary is intentionally unsigned: the sideloading tool signs it with the
# user's own certificate on install. The Info.plist is edited here because
# JUCE's CMake path ignores JUCE_XCODE_EXTRA_PLIST_ENTRIES, and this layout is
# portrait-only.
set -e

cd "$(dirname "$0")/.."

VER=$(sed -n 's/^project(StringTheory VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
APP="build-ios/StringTheory_artefacts/Release/Standalone/String Theory.app"

if [[ ! -d "$APP" ]]; then
    echo "missing $APP — build first: xcodebuild -project build-ios/StringTheory.xcodeproj -target StringTheory_Standalone -configuration Release -sdk iphoneos build"
    exit 1
fi

# Keep the layout previews and simulator screenshots in dist/; only the old
# packages and the staging folder are replaced.
rm -rf dist/Payload
rm -f dist/StringTheory-iPad-*.ipa dist/StringTheory-iPad-*-app.zip
mkdir -p dist/Payload
cp -R "$APP" "dist/Payload/"

PL="dist/Payload/String Theory.app/Info.plist"
PB=/usr/libexec/PlistBuddy

$PB -c "Delete :UISupportedInterfaceOrientations" "$PL" 2>/dev/null || true
$PB -c "Add :UISupportedInterfaceOrientations array" "$PL"
$PB -c "Add :UISupportedInterfaceOrientations:0 string UIInterfaceOrientationPortrait" "$PL"

$PB -c "Delete :UISupportedInterfaceOrientations~ipad" "$PL" 2>/dev/null || true
$PB -c "Add :UISupportedInterfaceOrientations~ipad array" "$PL"
$PB -c "Add :UISupportedInterfaceOrientations~ipad:0 string UIInterfaceOrientationPortrait" "$PL"

$PB -c "Set :UIRequiresFullScreen true" "$PL" 2>/dev/null || \
$PB -c "Add :UIRequiresFullScreen bool true" "$PL"

cat > "dist/Payload/String Theory.app/README.txt" <<'EOF'
String Theory — iPad edition ${VER}

A strummed-string instrument. A ball travels the plate; every string it
crosses sounds a note. Voice 1 is the fixed chord voice and walks the
progression; the other voices are balls.

TOUCH — one finger at a time
  tap a string        pluck it (sounds immediately, transport or not)
  drag a string       glissando
  drag a ball         move it; release to throw it
  PLAY                start the balls and the chord voice

No haptic vibration and no two-finger gestures are used.

The app is portrait-only and full-screen. It is unsigned: install it with
AltStore / Sideloadly / your usual method, which signs it on the device with
your own Apple ID.
EOF

( cd dist && zip -qry "StringTheory-iPad-${VER}.ipa" Payload )
( cd dist/Payload && zip -qry "../StringTheory-iPad-${VER}-app.zip" "String Theory.app" )

rm -rf dist/Payload

echo "--- dist ---"
ls -lh dist
echo
echo "ipa entries:"
unzip -l "dist/StringTheory-iPad-${VER}.ipa" | head -12
