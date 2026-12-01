# Vendored Dependencies

OpenWarcraft compiles the dependencies below from checked-in sources, matching Quake 3's `code/jpeg-6/` pattern.

## PKWARE DCL decoder (`vendor/blast/`)

- Verbatim `contrib/blast/blast.c` and `blast.h` from zlib tag `v1.3.1`:
  https://github.com/madler/zlib/tree/v1.3.1/contrib/blast
- Mark Adler's blast 1.3; its permissive license is retained in `blast.h`.
- Built as a separate translation unit into `libshared`, avoiding unity-build symbol collisions.
  The standalone MPQ compatibility test binary and `wc3setup` compile it directly.
- `common/mpq.c` uses bounded output callbacks to decode MPQ method byte `0x08`.
  This supports retail archive listfiles and patch campaign data needed by the parity catalog.
- `make test-mpq-compression` checks the upstream reference stream, truncated input, and output bounds.
  This adds method-byte decoding, not a claim that every legacy `MPQ_FILE_IMPLODE` layout is supported.

## GL Shader (`vendor/gl_shader/`)

- GL Shader 1.0.0, extracted from Open Realm and shared with Corepunch Orion UI.
- Standalone C99 descriptors, profile generation, compilation and cached typed uniforms; MIT license retained.
- Unity-included once by `renderer/r_shader.c`; update both repositories' complete vendor directory together.
- See [shared shaders](architecture/shared-shaders.md) and the [module contract](https://github.com/saschb2b/open-work-work/blob/main/vendor/gl_shader/README.md).
- `make test-gl-shader` exercises the shared contract; renderer model/shadow tests exercise integration.

## MP3 decoder (`vendor/minimp3/`)

- Single-header `minimp3.h` from https://github.com/lieff/minimp3; its CC0 public-domain dedication is retained in the header.
- `sound/s_mp3.c` compiles the implementation (`MINIMP3_IMPLEMENTATION`, `MINIMP3_ONLY_MP3`) for one-shot MP3 sounds, so
  dialogue needs no FFmpeg. `client/cl_music.c` uses it for MP3 music only in `BZ_MUSIC_MP3` builds without `BZ_FFMPEG`.
- Local change: the Huffman bit reader bounds reads at the main-data buffer end (upstream issue
  [#145](https://github.com/lieff/minimp3/issues/145)). Keep that guard when updating the header.
- `make test-sound` and `make test-music-mp3` decode the checked-in `tests/resources/sound-test.mp3`.
