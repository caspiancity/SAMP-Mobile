#!/usr/bin/env bash
# İstifadə: ./collect.sh [layihə_qovluğu] [çıxış_faylı]
# Nümunə:  ./collect.sh . collected.txt

ROOT="${1:-.}"
OUT="${2:-collected.txt}"

# Yoxlanacaq fayl tipləri (lazım olsa əlavə et)
EXT='lua|luau|js|ts|jsx|tsx|cs|cpp|h|hpp|py|java|kt|gd|xml|json|cfg|html|css'

# Kamera / giriş / menyu ilə bağlı açar sözlər (böyük-kiçik hərf fərq etmir)
KEYS='camera|setcamera|getcamera|\bcam[A-Z_ ]|fov|fieldofview|zoom|firstperson|first_person|thirdperson|third_person|drone|dron|orbit|freecam|mouse|cursor|wheel|scroll|onclientcursormove|/mm|"mm"|command.*mm|menu'

MAXFULL=300   # bu qədər sətirdən kiçik fayllar tam yazılır
CTX=15        # böyük fayllarda uyğun sətrin ətrafındakı sətir sayı

EXCLUDE='*/.git/*|*/node_modules/*|*/dist/*|*/build/*|*/bin/*|*/obj/*|*/.vscode/*|*/.idea/*|*/Library/*|*/Temp/*|*/vendor/*|*.min.js|*.min.css'

: > "$OUT"

# 1) Layihə strukturu (qısa)
{
  echo "===== LAYİHƏ STRUKTURU ====="
  find "$ROOT" -type f \
    -regextype posix-extended -regex ".*\.($EXT)$" \
    $(for p in $(echo "$EXCLUDE" | tr '|' ' '); do printf -- "-not -path %q " "$p"; done) \
    -not -name "$(basename "$OUT")" 2>/dev/null | sort
  echo
} >> "$OUT"

# 2) Uyğun faylları tap
mapfile -t FILES < <(
  find "$ROOT" -type f \
    -regextype posix-extended -regex ".*\.($EXT)$" \
    $(for p in $(echo "$EXCLUDE" | tr '|' ' '); do printf -- "-not -path %q " "$p"; done) \
    -not -name "$(basename "$OUT")" 2>/dev/null \
  | xargs -d '\n' grep -I -l -i -E "$KEYS" 2>/dev/null | sort
)

# 3) Yaz
for f in "${FILES[@]}"; do
  lines=$(wc -l < "$f")
  hits=$(grep -c -i -E "$KEYS" "$f")
  {
    echo "=================================================="
    echo "FAYL: $f  (sətir: $lines, uyğunluq: $hits)"
    echo "=================================================="
    if [ "$lines" -le "$MAXFULL" ]; then
      cat -n "$f"
    else
      grep -n -i -E -C "$CTX" "$KEYS" "$f"
    fi
    echo
  } >> "$OUT"
done

# 4) Nəticə
size=$(du -h "$OUT" | cut -f1)
echo "Hazırdır: $OUT  (${#FILES[@]} fayl, $size)"
