# Movie: every PPM frame hashes to ...00000000

The "awesome" item of AAD_A1.pdf: a short movie whose PPM frames all have SHA1 hashes that end with 32 zero bits.

- `movie.mkv`: 4 s, 96 frames at 24 fps, 320x180, lossless ffv1 video (the teacher's command) + FLAC audio (a fire roar)
- `cat_source.png`: the picture, cropped from the last page of AAD_A1.pdf (below the sign, so no text)
- `make_movie.sh`: makes everything again and checks it

## Check it

```
mkdir y && ffmpeg -i movie/movie.mkv 'y/frame_%03d.ppm'
sha1sum y/*        # every hash ends in 00000000
```

`movie.mkv` plays in VLC or IINA (QuickTime does not play ffv1).

## Make it again

From the AAD_A1 folder, after `make METAL=1` (or `make`, with another engine):

```
movie/make_movie.sh [FRAMES] [ENGINE] [WORKDIR]     # defaults: 96 metal /tmp/aad_movie
```

1. ffmpeg animates `cat_source.png` (slow zoom, fire flicker, slight shake) into PPM frames, and makes the audio
2. `sha1_search -z 32` on every frame (PPM front-end: the lowest bit of the last 40 colour bytes)
3. the teacher's command joins the frames: `ffmpeg -framerate 24 -pattern_type glob -i 'x/*.ppm' -vcodec ffv1 -level 3
   -threads 1 -coder 1 -context 1 -g 4 -slices 24 -slicecrc 1`, plus the audio (`-c:a flac -shortest`)
4. the teacher's check: frames extracted again, `diff` with the searched frames, every SHA1 checked

The frames are written by ffmpeg itself, so their PPM header is exactly the one ffmpeg writes when it extracts them.
The audio is a separate stream; ffmpeg ignores it when it writes PPM frames.

Needs ffmpeg (macOS: `brew install ffmpeg`). Search time: about 5 s per frame with `metal` on the Apple M5
(8 min for 96 frames); a 32-bit hit needs about 4.3e9 attempts on average.

Before: ffmpeg 9.1 reproduces the teacher's `examples/example_movie.mkv` exactly (90 frames, all ending in 00000000,
frame 001 identical to `examples/example_frame_001.ppm`), so the round trip is byte for byte.
