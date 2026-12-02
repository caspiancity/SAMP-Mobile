#!/usr/bin/env bash
# İstifadə: ./collect.sh [layihə_qovluğu] [çıxış_faylı]
ROOT="${1:-.}"
OUT="${2:-collected.txt}"
TOP=12            # neçə fayl yığılsın
CTX=8             # uyğun sətrin ətrafı
MAXFILE=6000      # hər fayldan max bayt
MAXTOTAL=150000   # ümumi max bayt

EXT='c|cc|cpp|h|hpp|lua|java|kt'
SKIP='/(\.git|node_modules|build|dist|libs?|vendor|external|third_party|thirdparty|imgui|raknet|openssl|stb|json|fmt|spdlog|assets|res)/'
KEYS='CCamera|TheCamera|CamMode|SetCamMode|SetCameraMode|setCamera|FieldOfView|\bfov\b|SetFov|zoom|FirstPerson|ThirdPerson|drone|orbit|freecam|"/?mm"'

# Mərhələ 1: sıralama
find "$ROOT" -type f -size -500k -regextype posix-extended -regex ".*\.($EXT)$" \
  | grep -Ev "$SKIP" \
  | while read -r f; do
      n=$(grep -c -i -E "$KEYS" "$f")
      [ "$n" -gt 0 ] && echo "$n $f"
    done | sort -rn > ranking.txt

echo "== ranking.txt (ilk 25) =="
head -25 ranking.txt

# Mərhələ 2: yığma
: > "$OUT"
head -n "$TOP" ranking.txt | while read -r n f; do
  {
    echo "===== $f ($n uyğunluq) ====="
    grep -n -i -E -C "$CTX" "$KEYS" "$f" | head -c "$MAXFILE"
    echo
  } >> "$OUT"
  [ "$(stat -c %s "$OUT")" -gt "$MAXTOTAL" ] && break
done

echo "Hazırdır: $OUT ($(du -h "$OUT" | cut -f1))"
