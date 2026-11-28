#!/usr/bin/env bash
set -euo pipefail

version=$1
app=Payload/MinkowskiKart.app
mkdir -p Payload
if [[ -d iphoneos-arm64/MinkowskiKart.app ]]; then
    cp -R iphoneos-arm64/MinkowskiKart.app "$app"
else
    mkdir -p "$app"
    install -m 755 iphoneos-arm64/MinkowskiKart "$app/MinkowskiKart"
fi
test -x "$app/MinkowskiKart"
lipo "$app/MinkowskiKart" -verify_arch arm64
min_os=$(vtool -show-build "$app/MinkowskiKart" | awk '$1 == "minos" || $1 == "version" { print $2; exit }')
test -n "$min_os"

mkdir -p "$app/data"
unzip -q stk-assets-full.zip -d "$app/data"
cp -R stk-assets/. "$app/data/"
cp -R data/. "$app/data/"
if [[ "$version" != git ]]; then
    cp "$app/data/supertuxkart.git" "$app/data/supertuxkart.$version"
fi
mkdir -p "$app/data/replay"
test -f "$app/data/tracks/spontaneous_breakdown_race/scene.xml"
test -f "$app/data/supertuxkart.$version"

python3 - "$app" "$version" "$min_os" "${GITHUB_RUN_NUMBER:-1}" <<'PY'
from pathlib import Path
import plistlib
import re
import sys

app = Path(sys.argv[1])
with Path("data/SuperTuxKart-Info-iOS.plist").open("rb") as source:
    info = plistlib.load(source)

version = re.match(r"(?:version_|v)?([0-9]+(?:\.[0-9]+){0,2})(?=$|[-._])", sys.argv[2])
info["CFBundleShortVersionString"] = version[1] if version else "0.0.0"
info["CFBundleVersion"] = sys.argv[4]
info["CFBundleSupportedPlatforms"] = ["iPhoneOS"]
info["MinimumOSVersion"] = sys.argv[3]
storyboard = info["UILaunchStoryboardName"]
if not (app / f"{storyboard}.storyboardc").exists() and not list(app.glob(f"*.lproj/{storyboard}.storyboardc")):
    del info["UILaunchStoryboardName"]
with (app / "Info.plist").open("wb") as output:
    plistlib.dump(info, output)
PY

plutil -lint "$app/Info.plist"
codesign --force --deep -s - "$app"
codesign --verify --deep --strict "$app"
archive="MinkowskiKart-$version-ios.ipa"
zip -qr "$archive" Payload/
unzip -tq "$archive"
