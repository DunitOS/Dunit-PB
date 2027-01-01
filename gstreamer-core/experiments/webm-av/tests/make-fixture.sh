#!/bin/bash
set -eu
: "${FIX:?verified libvpx fixture folder}" "${OUT:?}"
mkdir -p "$OUT"
python3 - "$OUT/signal.pcm" <<'PY'
import math, struct,sys
n=48000
with open(sys.argv[1],'wb') as f:
 for i in range(n):
    # Diagnostic non-musical sine burst with silence on both sides.
    v=round(8000*math.sin(2*math.pi*523*i/n)) if 4800<=i<38400 else 0
    f.write(struct.pack('<h',v))
PY
for c in vp8 vp9; do
  ffmpeg -v error -y -threads 1 -i "$FIX/$c.ivf" -f s16le -ar 48000 -ac 1 -i "$OUT/signal.pcm" -map 0:v:0 -map 1:a:0 -c:v copy -c:a libopus -application audio -frame_duration 20 -b:a 64k -threads 1 -bitexact -map_metadata -1 "$OUT/$c.webm"
  ffmpeg -v error -y -threads 1 -i "$OUT/$c.webm" -map 0:v:0 -c:v rawvideo -pix_fmt yuv420p -threads 1 -f rawvideo "$OUT/$c.yuv"
  cmp "$FIX/$c.yuv" "$OUT/$c.yuv"
  ffmpeg -v error -y -threads 1 -i "$OUT/$c.webm" -map 0:a:0 -c:a pcm_s16le -f s16le "$OUT/$c.pcm"
done
cmp "$OUT/vp8.pcm" "$OUT/vp9.pcm"; cp "$OUT/vp8.pcm" "$OUT/ref.pcm"
test "$(wc -c <"$OUT/ref.pcm")" -eq 96000
