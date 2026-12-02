#!/bin/sh
# SAMP-Mobile: FPS addim 2 - YALNIZ lazim kesimler -> ui_next.txt (hedef < 70 KB)
# Layihenin kok qovlugunda:  sh collect_next.sh
OUT=ui_next.txt
SRC=app/src/main/cpp/samp
: > "$OUT"
sec() { echo "######## $1 ########" >> "$OUT"; }

# 1) UISettings: chatItemSize / chatSize / fontSize nece hesablanir
sec "UISettings (chat olculeri)"
grep -rn -E 'chatItemSize|chatSize|chatPos|fontSize\(\)' $SRC/gui --include=*.h --include=*.cpp \
  | grep -E '(static|inline|ImVec2|float|int)[^;]*\(\)' | cut -c1-200 | head -12 >> "$OUT"
F=$(grep -rl 'chatItemSize()' $SRC/gui --include=*.h --include=*.cpp | head -3)
for f in $F; do grep -n -B1 -A6 'chatItemSize()' "$f" | head -c 1500 >> "$OUT"; done

# 2) drawText (kontur nece cizilir)
sec "ImGuiRenderer::drawText"
f=$(find $SRC/gui -name 'imguirenderer.cpp' | head -1)
[ -n "$f" ] && grep -n -A55 'ImGuiRenderer::drawText' "$f" | head -c 6000 >> "$OUT"

# 3) ImGui kadri + RenderDrawData
sec "ImGuiWrapper::render"
f=$SRC/gui/imguiwrapper.cpp
[ -f "$f" ] && grep -n -A100 'void ImGuiWrapper::render()' "$f" | head -c 8000 >> "$OUT"
sec "ImGui draw backend"
[ -f "$f" ] && grep -n -E 'RenderDrawData|RwIm2DRender|glDraw|DrawIdx|ImDrawData|SetRenderState' "$f" | head -20 >> "$OUT"

# 4) grafika: movcud hook/patch adlari (yalniz hooks/patches/game/Streaming)
sec "grafika hook adlari"
for f in $SRC/game/hooks.cpp $SRC/game/patches.cpp $SRC/game/game.cpp $SRC/game/Streaming.cpp; do
  [ -f "$f" ] && grep -n -E 'FarClip|TimeCycle|RealTimeShadow|CShadows|PostEffect|LODDist|DrawDist|CRenderer|CStreaming|MemoryAvailable|CVisibilityPlugins|CWaterLevel|CGrass|CMirrors|EnvMap|Heat|Mipmap|mipmap' "$f" | cut -c1-170 | head -40 | sed "s|^|$(basename $f):|"
done >> "$OUT"

head -c 70000 "$OUT" > "$OUT.tmp" && mv "$OUT.tmp" "$OUT"
echo "Hazir: $OUT ($(wc -c < "$OUT") bayt)"
