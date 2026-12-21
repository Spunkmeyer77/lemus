#!/bin/bash
# Matrix Editor (Transistor Labs fork): dist/Matrix-Editor-<version>-macOS.pkg from a Release build in
# build/, unsigned (ad-hoc signed bundles: recipients see the Gatekeeper warning the manual explains).
set -euo pipefail
cd "$(dirname "$0")/../../.."
VERSION="$1"
ART="build/plugin_matrix1000_artefacts/Release"
NAME="Matrix Editor"
OUT="dist"
WORK="$OUT/work"
ID="com.transistorlabs.matrixeditor"
for f in "$ART/AU/$NAME.component" "$ART/VST3/$NAME.vst3" "$ART/Standalone/$NAME.app"; do
	[ -e "$f" ] || { echo "Missing $f"; exit 1; }
	codesign --force --deep --sign - "$f"
	codesign --verify --deep --strict "$f"
done
mkdir -p "$WORK/resources"
stage() {
	local name="$1" src="$2" dest="$3" root="$WORK/$1/root"
	mkdir -p "$root$dest"
	ditto "$src" "$root$dest/$(basename "$src")"
	pkgbuild --analyze --root "$root" "$WORK/$name.plist" >/dev/null
	plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$name.plist"
	pkgbuild --root "$root" --component-plist "$WORK/$name.plist" --identifier "$ID.$name" --version "$VERSION" \
		--install-location / "$WORK/$name.pkg" >/dev/null
}
stage au "$ART/AU/$NAME.component" "/Library/Audio/Plug-Ins/Components"
stage vst3 "$ART/VST3/$NAME.vst3" "/Library/Audio/Plug-Ins/VST3"
stage app "$ART/Standalone/$NAME.app" "/Applications"
cat > "$WORK/resources/welcome.html" <<HTML
<html><body style="font-family:-apple-system,Helvetica;font-size:13px">
<h2>Matrix Editor $VERSION</h2>
<p>Oberheim Matrix-1000 emulation with a full parameter editor &middot; Transistor Labs</p>
<p>Sound engine: Lemus ob-poly-1000 (AGPL-3.0). It uses the same ROM files as ob-poly-1000.</p>
<p>This installs the Audio Unit, the VST3 plug-in and the standalone app. After installing, rescan
plug-ins in your DAW (Ableton Live: Settings &rarr; Plug-Ins, hold Option and click Rescan).</p>
</body></html>
HTML
cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Matrix Editor $VERSION</title>
  <organization>com.transistorlabs</organization>
  <welcome file="welcome.html" mime-type="text/html"/>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
  <choices-outline><line choice="au"/><line choice="vst3"/><line choice="app"/></choices-outline>
  <choice id="au" title="Audio Unit"><pkg-ref id="$ID.au"/></choice>
  <choice id="vst3" title="VST3"><pkg-ref id="$ID.vst3"/></choice>
  <choice id="app" title="Standalone app"><pkg-ref id="$ID.app"/></choice>
  <pkg-ref id="$ID.au" version="$VERSION" onConclusion="none">au.pkg</pkg-ref>
  <pkg-ref id="$ID.vst3" version="$VERSION" onConclusion="none">vst3.pkg</pkg-ref>
  <pkg-ref id="$ID.app" version="$VERSION" onConclusion="none">app.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/resources" --package-path "$WORK" \
	"$OUT/Matrix-Editor-$VERSION-macOS.pkg"
rm -rf "$WORK"
