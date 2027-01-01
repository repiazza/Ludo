#!/usr/bin/env bash
set -euo pipefail
pkg=com.repiazza.ludo
trap 'adb logcat -d > logcat.txt' EXIT
adb logcat -c
adb install -r app-debug.apk
adb shell am start -W -n "$pkg/.MainActivity"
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
adb push trajectory /data/local/tmp/trajectory
adb shell chmod 755 /data/local/tmp/trajectory
adb exec-out /data/local/tmp/trajectory > events
echo 'bf71e95d4719e21a8cc101a3c7f84cfcbd1b2a96610801b67193200157b7d9aa  events' | sha256sum -c -
adb logcat -b crash -d > crash.txt
if grep -q "$pkg" crash.txt; then exit 1; fi
