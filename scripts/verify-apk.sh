#!/usr/bin/env bash
set -euo pipefail
apk=${1:-android/app/build/outputs/apk/debug/app-debug.apk}
export PATH="$ANDROID_HOME/build-tools/35.0.0:$PATH"
apksigner verify --verbose --print-certs "$apk"
zipalign -c -P 16 4 "$apk"
aapt dump badging "$apk" > "$apk.info"
cat "$apk.info"
grep -q "sdkVersion:'23'" "$apk.info"
grep -q "targetSdkVersion:'34'" "$apk.info"
grep -q 'com.repiazza.ludo.MainActivity' "$apk.info"
if grep -q '^uses-permission' "$apk.info"; then exit 1; fi
aapt dump xmltree "$apk" AndroidManifest.xml > "$apk.manifest"
grep 'android.app.lib_name' "$apk.manifest"
tmp=$(mktemp -d)
unzip -q "$apk" 'lib/*' -d "$tmp"
test "$(find "$tmp" -name '*.so' | wc -l)" -eq 2
for abi in arm64-v8a x86_64; do
  so=$tmp/lib/$abi/libludo.so
  readelf -Ws "$so" > "$tmp/symbols"
  grep 'GLOBAL.*DEFAULT.* ANativeActivity_onCreate$' "$tmp/symbols"
  readelf -lW "$so" | awk '/ LOAD / {print; found++; if ($NF !~ /^0x([4-9a-f]...|.....+)$/) bad=1} END {exit (!found || bad)}'
done
sha256sum "$apk"
