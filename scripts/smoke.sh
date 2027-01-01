#!/usr/bin/env bash
set -euo pipefail
pkg=com.repiazza.ludo
trap 'adb logcat -d > logcat.txt' EXIT
adb logcat -c
adb install -r app-debug.apk
play() {
adb shell am start -W -n "$1/$pkg.MainActivity"
sleep 2
adb shell uiautomator dump /sdcard/layout.xml
adb pull /sdcard/layout.xml .
read -r x y < <(python3 - <<'PY'
import xml.etree.ElementTree as ET, re
b = ET.parse("layout.xml").find(".//node[@text='Jogar']")
x,y,r,t = map(int,re.findall(r'\d+',b.attrib['bounds']))
print((x+r)//2,(y+t)//2)
PY
)
adb shell input tap "$x" "$y"
}
tap_hud() {
  read -r tx ty < <(python3 - "$1" "$2" <<'PY'
import sys, struct
w,h = struct.unpack(">II",open(sys.argv[1],"rb").read(24)[16:24])
z = min(w/980,h/750)
print(round(w/2+375*z),round(h/2+(int(sys.argv[2])-375)*z))
PY
)
  adb shell input tap "$tx" "$ty"
}
play "$pkg"
sleep 5
adb shell dumpsys activity activities > activities.txt
grep -E '(ResumedActivity|topResumedActivity).*GameActivity' activities.txt
adb exec-out screencap -p > board.png
adb shell run-as "$pkg" ls files/reports | grep '.ai.log'
adb shell input keyevent HOME
sleep 32
adb shell am start -W -n "$pkg/.MainActivity" -f 0x10200000
sleep 3
adb exec-out screencap -p > resume.png
adb shell pidof "$pkg"
tap_hud resume.png 280
sleep 2
adb exec-out screencap -p > dice.png
adb shell input keyevent BACK
sleep 2
normal=$(adb shell run-as "$pkg" ls files/reports | tr -d "\r" | grep -E "_[0-9]{4}\.log$" | tail -1)
adb exec-out run-as "$pkg" cat "files/reports/$normal" > closed.txt
grep -E '^0001\. B[1-4]?\[[1-6]\]' closed.txt
grep 'RESULT=ABORTED' closed.txt
adb push trajectory /data/local/tmp/trajectory
adb shell chmod 755 /data/local/tmp/trajectory
adb exec-out /data/local/tmp/trajectory > events
echo 'bf71e95d4719e21a8cc101a3c7f84cfcbd1b2a96610801b67193200157b7d9aa  events' | sha256sum -c -
# Exercise a second aspect ratio and real report storage in a test-only APK.
adb shell am force-stop "$pkg"
adb shell wm size 800x1280
adb install -r app-simulation.apk
sim=$pkg.simulation
play "$sim"
sleep 4
adb exec-out screencap -p > tablet.png
mkdir -p reports
lan=$(adb shell run-as "$sim" ls files/reports | tr -d '\r' | grep -E '_[0-9]{4}\.log$' | tail -1)
for attempt in {1..120}; do
  adb exec-out run-as "$sim" cat "files/reports/$lan" > "reports/$lan"
  if grep -q 'RESULT=FINISHED' "reports/$lan"; then break; fi
  sleep 3
done
ai=${lan%.log}.ai.log
adb exec-out run-as "$sim" cat "files/reports/$ai" > "reports/$ai"
adb exec-out screencap -p > winner.png
python3 tests/replay_check.py "reports/$lan"
tap_hud winner.png 410
sleep 2
test "$(adb shell run-as "$sim" ls files/reports | grep -c '.ai.log')" -eq 2
adb shell wm size reset
adb logcat -b crash -d > crash.txt
if grep -q "$pkg" crash.txt; then exit 1; fi
