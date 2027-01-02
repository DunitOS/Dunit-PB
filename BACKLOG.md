# Porting queue

These are **candidate packages**, not a count of ported applications. Only a
directory with a real pinned recipe participates in dependency resolution;
explicit planned discovery entries are searchable metadata, not build recipes.
Only a target with actual artifact/guest receipts is qualified. Coordinate dependency
work so independent builds can proceed without duplicating libraries.

| Stage | Candidate package directories | Acceptance before advancing |
| --- | --- | --- |
| P0 development/network | zlib, zstd, bzip2, xz, expat, libiconv, pcre2, openssl, **curl**, **git** | Native dependency builds and representative behavior; Git local repository first; cURL local HTTP then normally verified TLS. |
| P1 small CLI | sbase, ubase, xxhash, cmark, jq, yq, sqlite, ripgrep, fd, tree, entr, patch | Actual command/exit/output on DunitOS, separately scoped file/process/std/watch support. |
| P1 data libraries | libarchive, gzip, tar, unzip, zip, libpng, libjpeg-turbo, libwebp, libtiff, giflib, freetype, harfbuzz, utf8proc, oniguruma | Native library/sample fixture with known bytes or pixels; explicit dependency and staging output. |
| P2 terminal/development | ncurses, libedit, readline, dash, bash, less, nano, vim, lua, make, gawk, diffutils | Native process, TTY/PTY, terminal rendering or deterministic file/text behavior; don't assume general Linux semantics. |
| P2 networking | ca-certificates, libpsl, libidn2, c-ares, nghttp2, mbedtls, wget, openssh | Documented capabilities, native controlled network behavior, time/entropy and verified trust. |
| P3 media/UI | libogg, opus, libvorbis, flac, libsndfile, wavpack, ffmpeg, sdl3, gstreamer, wpewebkit, [wing](wing/README.md) (planned discovery only) | Native codec/sample/frame and file fixtures first; display/input/audio/device integration separately. |

Current evidence: `sbase` has six independently tested native x86_64 commands.
`zlib` and `mbedtls` have native x86_64 static library receipts and reproducible
builds. Mbed TLS has standalone crypto and local certificate verification tests,
not an end-to-end HTTPS or deployment entropy guarantee. `git` is experimental:
seven native read-only cases pass; repository writes and networking remain
blocked. `diffutils` qualifies native regular-file diff/cmp (13 cases) and two
correct refusals for unsupported modes; recursive/symlink support is not ready. `curl` qualifies local native HTTP,
TLS 1.3 with explicit trusted CA, rejection of an unrelated CA, and file/libcurl
use; the two local TLS lanes also pass on the exact strict V2 kernel with trusted CPU entropy ready. Default Internet trust, ARM, and physical entropy are not qualified. `bzip2` qualifies stream CLI and libbz2 round-trip on x86_64;
metadata-preserving named-file mode lacks fchmod. `libpng` qualifies native
RGB/RGBA memory and file image roundtrips using the qualified zlib. `xz`/
liblzma qualifies single-thread stdout compression, decompression and validation;
named-output operations explicitly refuse rather than guess file ownership.
`pcre2` qualifies interpreter 8-bit/Unicode/POSIX matching without JIT. `expat`
qualifies benign generated XML with explicitly acquired trusted random seed;
upstream security warnings remain, no production untrusted XML claim. `zstd`
qualifies stream CLI and library with safe named-output refusals; `sqlite`
qualifies in-memory CLI/database transactions only (file VFS explicitly
refuses). `libjpeg-turbo` qualifies native generated RGB encode/decode. `ffmpeg`
qualifies native threaded `ffmpeg` and `ffprobe` for generated local WAV/PCM and FLAC, exact 8000 stereo frames and 32000 bytes in both direct and lossless roundtrip, independent libFLAC STREAMINFO and MD5 checks, eight native clean exits; not multimedia playback or general codecs. `cmark` qualifies local native Markdown rendering and
UTF-8; `utf8proc` qualifies generated Unicode normalization, casefold and
grapheme/width examples. `libwebp` qualifies generated native lossless RGB and
RGBA (including transparent color) roundtrips. `xxhash` qualifies non-cryptographic checksums and streaming library, including upstream sanity vectors and expected checksum mismatch rejection. `libogg` qualifies synthetic packet/page and CRC framing. `libarchive` qualifies memory-only ustar and gzip roundtrips against actual zlib; extraction and CLI are not qualified. `opus` qualifies generated test signal packet encode/decode and silence, not playback or general conformance. `libvorbis` qualifies a generated test signal encode/decode and Vorbisfile seek with exact frame count and bounded RMS error. `freetype` qualifies original generated glyph rasterization at two scales and memory/file equality. `libiconv` qualifies generated UTF-8/16 and Latin-1 conversions, buffer resumption and unsupported encoding rejection. `flac` qualifies generated 16/24-bit PCM lossless memory roundtrips and STREAMINFO MD5 checks. `libsndfile` qualifies trusted generated WAV PCM16 file read/write/seek, not untrusted audio (upstream unresolved security reports). `oniguruma` qualifies benign locally generated interpreted UTF-8 regex; upstream archived and no security assurance. `gzip` qualifies stream compression/decompression, exact 64 KiB, named read-only input, explicit refusal of named mutation or truncation. `giflib` qualifies original generated normal/interlaced GIF89 palette/index and transparency memory/file encode/decode. `tree` qualifies ordinary directory traversal and exact listing output with unavailable metadata/refused options clearly bounded. `jq` qualifies local generated JSON processing and static API exact outputs with regex disabled, not module import/canonicalization. `wavpack` qualifies generated 16/24-bit lossless native memory PCM roundtrips and seek. `libtiff` qualifies generated uncompressed and Deflate RGB/RGBA file metadata, scanlines and strips using zlib. `ncurses` qualifies only fixed built-in fallback entry terminfo/termcap lookup and formatting; normal filesystem database and general TTY remain blocked. `jansson` qualifies trusted generated ordinary local JSON encode/decode and ownership, with actual strict-entropy urandom read observed in native fixture. `gawk` qualifies trusted generated local record/field/map/regex processing, inherited stdin and explicit script files, with four expected failure cases for unsupported local operations; no execution or network claim. `pixman` qualifies generated native CPU-memory clipped OVER/SRC compositing (234 exact pixels) and region intersection; no display/GPU backend. `cairo` qualifies native generated CPU image surface (418 exact pixels) and original FreeType glyph (576 exact pixels) against Pixman, FreeType, zlib; Fontconfig/Pango/output/display backends not enabled. `fontconfig` qualifies trusted generated explicit local XML alias substitution, original font charset and in-memory set matching; default config/cache/directory scanning are not qualified. `glib-core` qualifies native generated utility data structures, PCRE2, UTF-8, actual pipe polling and one GMainContext timer; GObject and narrow local-stream GIO profiles are separately ported; GI and GTK are not built. `graphene` qualifies native generated scalar vectors, rectangle intersection and matrix translation/inverse; GObject integration and SIMD not built. `libffi-call` qualifies statically linked known ordinary SysV C call marshalling, no runtime closure/trampoline APIs. `gobject` qualifies native generated property, fixed C generic mixed int/double signal and weak-pointer lifetime; GIO now has a native local regular-file and memory-stream proof; GI/GTK are not yet built. `harfbuzz` qualifies generated GSUB/GPOS shaping and the actual FreeType memory-face lifetime on x86_64; no Pango/GTK runtime claim. QtCore 6.12.1 in `qtcore/` now qualifies the ordinary native QCoreApplication event loop with a real queued callback and timer on the launch-state ABI; privileged and old-kernel launch refusal demonstrated. The exact data-only fixtures remain a prior qualified lane. No installable Qt package is claimed. Later native QtGui/Widgets, scoped QPA and module/application candidates are tracked separately in [native Qt status](QT-PORT-STATUS.md). Other entries are
planned or under investigation; a library build without native acceptance is
not a qualified port. GUI applications require an actual
native backend, not a Linux binary copied into the package. x86_64 and AArch64
receipts are independent.
