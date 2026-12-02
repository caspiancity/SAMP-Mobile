#!/bin/sh
# SAMP-Mobile: kamera + chat olcusu + emoji ucun lazim olan fayllari ui_next.txt-e yigir.
# Layihenin kok qovlugunda isle:  sh collect_next.sh
OUT=ui_next.txt
: > "$OUT"
add() { # fayl
  [ -f "$1" ] || return
  echo "######## $1 ($(wc -c < "$1") bayt) ########" >> "$OUT"
  head -c 60000 "$1" >> "$OUT"; echo >> "$OUT"
}
# 1) kamera: adinda cam/camera olan cpp/h + kamera kodunu cagiran yerler
for f in $(find app/src/main/cpp/samp -type f \( -name '*.cpp' -o -name '*.h' \) | grep -i -E 'cam|fov'); do add "$f"; done
for f in $(grep -rIl -E 'CamCtl|FirstPerson|iFirstPerson|SetFOV|m_fFOV|CCamera|TheCamera' app/src/main/cpp/samp --include=*.cpp --include=*.h | head -12); do add "$f"; done
# 2) chat olcusu/arxa fon: UISettings, ListBox, Label, chat yaradilan yer
for f in app/src/main/cpp/samp/gui/settings.h app/src/main/cpp/samp/gui/settings.cpp \
         app/src/main/cpp/samp/gui/samp_widgets/listbox.h app/src/main/cpp/samp/gui/samp_widgets/listbox.cpp \
         app/src/main/cpp/samp/gui/widgets/label.h app/src/main/cpp/samp/gui/widgets/label.cpp; do add "$f"; done
for f in $(find app/src/main/cpp/samp/gui -type f \( -name 'label.*' -o -name 'listbox.*' \)); do add "$f"; done
echo "######## gui.cpp: chat yaradilmasi ########" >> "$OUT"
grep -n -E 'new Chat|m_chat|chat\(\)->set|chatMaxMessages|chatItem|chatHeight' app/src/main/cpp/samp/gui/gui.cpp >> "$OUT"
# 3) emoji
for f in $(grep -rIl -E 'Emoji_Register' app/src/main/cpp/samp | head -5); do add "$f"; done
ls app/src/main/assets 2>/dev/null >> "$OUT"
echo "Hazir: $OUT ($(wc -c < "$OUT") bayt)"
