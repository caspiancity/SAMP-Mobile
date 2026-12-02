#!/bin/sh
# SAMP-Mobile: FPS + chat ucun YALNIZ lazim olan hisseler -> ui_next.txt (hedef: ~100 KB-dan az)
# Layihenin kok qovlugunda:  sh collect_next.sh
OUT=ui_next.txt
SRC=app/src/main/cpp/samp
: > "$OUT"

# blok FAYL REGEX ONCE SONRA  -> regex-e uygun yerleri kontekstle yaz (blok basina max 6 KB)
blk() {
  f="$1"; [ -f "$f" ] || return
  r=$(grep -n -E "$2" "$f" | head -3)
  [ -n "$r" ] || return
  echo "######## $f  /$2/ ########" >> "$OUT"
  grep -n -B "$3" -A "$4" -E "$2" "$f" | head -c 6000 >> "$OUT"; echo >> "$OUT"
}
# fayl adi ile tap, ilk 5 KB
head5() { for f in $(find $SRC -type f -iname "$1" | head -2); do
  echo "######## $f (ilk 5 KB) ########" >> "$OUT"; head -c 5000 "$f" >> "$OUT"; echo >> "$OUT"; done; }

# --- CHAT: olcu, setir hundurluyu, fon, cizim
blk $SRC/gui/settings.h  'chatMaxMessages|fontSize|outlineSize|keyboardRowHeight|chat' 2 6
for f in $(find $SRC/gui -type f \( -iname 'label.cpp' -o -iname 'listbox.cpp' \)); do
  echo "######## $f ########" >> "$OUT"; head -c 7000 "$f" >> "$OUT"; echo >> "$OUT"; done
blk $SRC/gui/gui.cpp 'new Chat|m_chat|chat\(\)->(set|add[A-Z]\w*Item)|setItemSize' 3 8

# --- FPS: kadr dongusu, ImGui render, limit/patch funksiyalari
blk $SRC/main.cpp 'ApplyUncappedFPS|LogMainLoopFPS\(\)|ApplyFPSPatch' 3 6
blk $SRC/game/patches.cpp 'ApplyFPSPatch' 2 40
blk $SRC/gui/imguiwrapper.cpp 'ImGuiWrapper::render\(|NewFrame|RenderDrawData|glViewport|glScissor|glEnable|glDisable|glBlendFunc' 1 3
blk $SRC/settings.cpp '"gui"' 0 1

# --- Grafika/keyfiyyet: mövcud hook/offsetler (sadece adlar, 120 setir)
echo "######## grafika/keyfiyyet axtarisi ########" >> "$OUT"
grep -rIn -i -E 'shadow|reflect|farclip|draw.?dist|postfx|mipmap|lod.?dist|renderscale|resolution|grass|heat.?haze|motion.?blur|envmap|water' $SRC/game --include=*.cpp --include=*.h 2>/dev/null \
  | grep -v -E '^\S+:\s*[0-9]+:\s*//' | cut -c1-170 | head -120 >> "$OUT"

# --- build
blk $SRC/CMakeLists.txt 'CMAKE_CXX_FLAGS|CMAKE_C_FLAGS|add_definitions' 0 1
echo "######## cihaz ########" >> "$OUT"
getprop ro.product.model 2>/dev/null >> "$OUT"
echo "Hazir: $OUT ($(wc -c < "$OUT") bayt)"
