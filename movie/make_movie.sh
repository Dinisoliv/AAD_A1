#!/bin/bash
#
# AAD_A1 "awesome" item: a short movie whose PPM frames all have SHA1 hashes that end with 32 zero bits
#
# usage (from the AAD_A1 folder, after make): movie/make_movie.sh [FRAMES] [ENGINE] [WORKDIR]
#   defaults: 96 frames (4 s at 24 fps), engine metal (make METAL=1; use omp/avx2/cuda elsewhere), WORKDIR /tmp/aad_movie
#
#   1. frames: movie/cat_source.png animated (slow zoom, fire flicker, slight shake) -> WORKDIR/raw/frame_NNN.ppm
#      audio:  a fire roar made from filtered brown noise -> WORKDIR/audio.wav
#   2. sha1_search on every frame (PPM front-end: LSB of the last 40 colour bytes) -> WORKDIR/x/frame_NNN.ppm
#   3. the teacher's ffv1 command (AAD_A1.pdf, "awesome") + the audio as FLAC -> movie/movie.mkv
#   4. the teacher's check: frames extracted again -> WORKDIR/y, diff with x, every SHA1 must end in 00000000
#
# the frames are written by ffmpeg itself, so their PPM header is exactly the one ffmpeg writes when it extracts them;
# the audio is a separate stream, ffmpeg ignores it when writing PPM frames
#
set -e
N=${1:-96}; ENGINE=${2:-metal}; W=${3:-/tmp/aad_movie}
FF=ffmpeg
[ -x /opt/homebrew/opt/ffmpeg-full/bin/ffmpeg ] && FF=/opt/homebrew/opt/ffmpeg-full/bin/ffmpeg
FPS=24
DUR=$(awk -v n=$N -v r=$FPS 'BEGIN{ printf "%.3f", n / r }')
FADE_ST=$(awk -v d=$DUR 'BEGIN{ s = d - 0.5; if(s < 0) s = 0; printf "%.3f", s }')

rm -rf "$W/raw" "$W/x" "$W/y" "$W/audio.wav"
mkdir -p "$W/raw" "$W/x" "$W/y"

# 1. frames: zoom 1.00 -> 1.12 towards the cat's face, a few pixels of shake, brightness flicker (two sines)
$FF -v error -loop 1 -i movie/cat_source.png -vf "zoompan=z='1+0.12*on/$N':\
x='iw*0.5-iw/zoom/2+3*sin(on*1.9)':y='ih*0.25-ih/zoom*0.25+2*sin(on*2.7)':d=$N:s=320x180:fps=$FPS,\
eq=brightness='0.035*sin(2*PI*t*5.3)+0.02*sin(2*PI*t*11.7)':saturation='1.1+0.1*sin(2*PI*t*3.1)':eval=frame" \
  -frames:v $N -pix_fmt rgb24 "$W/raw/frame_%03d.ppm"
$FF -v error -f lavfi -i "anoisesrc=d=$DUR:c=brown:a=0.6" \
  -af "lowpass=f=900,tremolo=f=7:d=0.35,afade=t=in:d=0.4,afade=t=out:st=$FADE_ST:d=0.5" "$W/audio.wav"

# 2. search every frame
T0=$(date +%s)
for f in "$W"/raw/frame_*.ppm; do
  ./sha1_search -e "$ENGINE" -z 32 -o "$W/x/$(basename "$f")" "$f" | tail -1
done
echo "search: $(( $(date +%s) - T0 )) s for $N frames ($ENGINE)"

# 3. join: the teacher's command, plus the audio
rm -f movie/movie.mkv
$FF -v error -framerate $FPS -pattern_type glob -i "$W/x/*.ppm" -i "$W/audio.wav" -vcodec ffv1 -level 3 -threads 1 \
  -coder 1 -context 1 -g 4 -slices 24 -slicecrc 1 -c:a flac -shortest movie/movie.mkv

# 4. check: extract again, compare, hash
$FF -v error -i movie/movie.mkv "$W/y/frame_%03d.ppm"
echo "frames: searched $(ls "$W/x" | wc -l | tr -d ' '), extracted $(ls "$W/y" | wc -l | tr -d ' ')"
if diff -rsq "$W/x" "$W/y" | grep -v identical; then echo "FRAMES DIFFER"; exit 1; fi
BAD=$(shasum "$W"/y/*.ppm | awk 'substr($1, 33) != "00000000"' | wc -l | tr -d ' ')
echo "extracted frames whose SHA1 does not end in 00000000: $BAD"
[ "$BAD" = 0 ]
