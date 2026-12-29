#!/bin/bash
# Builds one plugin for the Mac, tries it, then lets it be replaced by a new version for real. Usage: plugin.sh <step> <kbb|singular|vortex>
set -eo pipefail; W="$GITHUB_WORKSPACE"; step=$1; which=$2; B="$W/b/$which"; O="$W/out/$which"
case $which in
  kbb) SRC=kick-bass-booster/plugin; NAME="KICK BASS BOOSTER"; ZIP=KICK-BASS-BOOSTER-macOS.zip; TARGET=KickBassBooster_VST3; TESTS="host store update install"; ARGS="-DKBB_UI=$W/pages/kbb/plugin.html"; DOC=kick-bass-booster/docs; API=releases/tags/latest-kick-bass-booster; LEVEL=8;;
  singular) SRC=plugin; NAME=SINGULAR; ZIP=SINGULAR-macOS.zip; TARGET=Singular_VST3; TESTS="host update upgrade install"; ARGS=; DOC=docs; API=releases/latest; LEVEL=6;;
  vortex) SRC=vortex/plugin; NAME=VORTEX; ZIP=VORTEX-macOS.zip; TARGET=Vortex_VST3; TESTS="host store update install"; ARGS="-DVORTEX_UI=$W/pages/vortex/plugin.html"; DOC=vortex/docs; API=releases/tags/latest-vortex; LEVEL=8;;
esac
V=$(find "$B" -maxdepth 6 -name "$NAME.vst3" 2>/dev/null | head -1 || true); t() { find "$B" -name "${which}_$1_test" -type f -perm -u+x | head -1; }
version() { /usr/libexec/PlistBuddy -c "Print :CFBundleShortVersionString" "$1/Contents/Info.plist"; }
case $step in
  build)
    T=$TARGET; for x in $TESTS; do T="$T ${which}_${x}_test"; done
    cmake -B "$B" -S "$W/$SRC" -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR="$W/juce" $ARGS '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
    cmake --build "$B" --config Release --parallel 4 --target $T ;;
  try)
    "$(t update)"; if [ $which = vortex ]; then "$(t store)" "$W/vortex/plugin/tests/tone.mp3"; elif [ $which = kbb ]; then "$(t store)"; else "$(t upgrade)" "$V" check "$W/plugin/tests/projects-2.1.0"; fi
    "$(t host)" "$V"
    mkdir -p "$O/in"; cp -R "$V" "$O/in/"; cp "$W/$DOC/INSTALLATION.md" "$O/in/"; codesign --force --deep -s - "$O/in/$NAME.vst3"; lipo -archs "$O/in/$NAME.vst3/Contents/MacOS/$NAME"; (cd "$O/in" && ditto -c -k . "$O/$ZIP") ;;
  window)
    "$(t host)" "$V" 24 & test=$!; sleep 19; screencapture -x "$O/window.png"; sips -s format jpeg -s formatOptions 50 -Z 900 "$O/window.png" --out small.jpg >/dev/null; echo "PICTURE $which $(base64 -i small.jpg | tr -d "\n")"; wait $test ;;
  pluginval) "$W/pluginval.app/Contents/MacOS/pluginval" --strictness-level $LEVEL --validate-in-process --validate "$V" ;;
  replace)
    # what a browser would leave on the file must not stop the plugin from opening
    cp "$O/$ZIP" "$O/new.zip"; xattr -w com.apple.quarantine "0081;00000000;Safari;" "$O/new.zip"
    old="$O/old.vst3"; ditto "$O/in/$NAME.vst3" "$old"; /usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString 0.0.1" "$old/Contents/Info.plist"; codesign --force --deep -s - "$old"
    clean() { if xattr -r "$1" | grep quarantine; then echo "FAIL quarantine left"; exit 1; fi; codesign --verify --deep --strict "$1"; echo "ok   signed as a whole, no quarantine"; }
    echo "== in the folder of the person, while a host has the plugin open and plays"
    P="$HOME/Library/Audio/Plug-Ins/VST3/$NAME.vst3"; mkdir -p "${P%/*}"; ditto "$old" "$P"; "$(t host)" "$P" 30 >host.txt & test=$!; sleep 14; kill -0 $test
    "$(t install)" "$O/new.zip" "$P"; kill -0 $test; echo "ok   the host is still open"; wait $test || { cat host.txt; exit 1; }; tail -1 host.txt; clean "$P"; "$(t host)" "$P" | tail -1
    echo "== in the folder of the Mac, which needs an administrator"
    P="/Library/Audio/Plug-Ins/VST3/$NAME.vst3"; sudo mkdir -p "${P%/*}"; sudo ditto "$old" "$P"; sudo chown root:wheel "${P%/*}"; sudo chmod 755 "${P%/*}"; sudo chown -R root:wheel "$P"
    "$(t install)" "$O/new.zip" "$P" "$PASSWORD"; [ "$(stat -f %Su:%Sg "$P")" = root:wheel ]; clean "$P"; "$(t host)" "$P" | tail -1
    echo "== the published version, by the plugin's own code"
    memo="$HOME/Library/Application Support/$NAME/last-update-check"; mkdir -p "${memo%/*}"; gh api "repos/$GITHUB_REPOSITORY/$API" > "$memo"
    if grep -q "\"$ZIP\"" "$memo"; then mkdir -p "$O/live"; P="$O/live/$NAME.vst3"; ditto "$old" "$P"; "$(t install)" live "$P"; clean "$P"; "$(t host)" "$P" | tail -1; else echo "no Mac version published yet: nothing to download"; fi ;;
esac
