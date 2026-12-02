#!/bin/sh
# SAMP-Mobile: draw distance / LOD / perf preset ucun - cox kicik (hedef < 25 KB)
# Layihenin kok qovlugunda:  sh collect_next.sh
OUT=ui_next.txt
SRC=app/src/main/cpp/samp
: > "$OUT"
sec() { echo "######## $1 ########" >> "$OUT"; }

sec "TimeCycle.h (statik uzvler + FarClip/Lod/Fog)"
for f in $(find $SRC -name 'TimeCycle.h' | head -1); do
  grep -n -E 'static|m_CurrentColours|FarClip|LodDist|Fog|class |struct |Update' "$f" | cut -c1-170 | head -60 >> "$OUT"
done

sec "TimeCycle.cpp: Update() sonu"
for f in $(find $SRC -name 'TimeCycle.cpp' | head -1); do
  grep -n -A40 'CTimeCycle::Update()' "$f" | head -c 4500 >> "$OUT"
done

sec "game.cpp: far clip + kadr yenilemesi"
sed -n '718,730p;898,950p' $SRC/game/game.cpp 2>/dev/null | cut -c1-170 >> "$OUT"

sec "TheCamera / Renderer statik adlari"
grep -rn -E 'extern .*TheCamera|CCamera +TheCamera|ms_fFarClip|ms_lowLodDist|LODDistMult|ms_fCameraHeading' $SRC/game --include=*.h --include=*.cpp 2>/dev/null | cut -c1-170 | head -15 >> "$OUT"
for f in $(find $SRC -iname '*Renderer.h' | head -1); do grep -n 'static' "$f" | cut -c1-150 | head -25 >> "$OUT"; done

sec "env-map (masin eksetmesi) boru xetti"
for f in $(find $SRC -name 'CustomCarEnvMapPipeline.h' | head -1); do grep -n -E 'static|Render|Enable' "$f" | cut -c1-150 | head -20 >> "$OUT"; done

echo "Hazir: $OUT ($(wc -c < "$OUT") bayt)"
