# cmark 0.31.2

Official latest reference implementation release:
https://github.com/commonmark/cmark/releases/tag/0.31.2
The exact official tag resolves to commit
`eec0eeba6d31189fd828314576494566d539b1e3`; the build verifies this
revision and archives the clean source. The upstream COPYING file covers
the BSD-2-Clause core and MIT-derived implementation components. The
separate test/spec source has its own notices, and is not compiled into
these artifacts. No claim is made about a signed release tag.

Set the native `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC`, `DESTDIR`, optionally
`CMARK_SRC` (cached official checkout). The source-only recipe mirrors
the exact 19 C library translation units declared by upstream
`src/CMakeLists.txt` and the CLI's `main.c`. It generates the static
export header, exact version header and pkg-config data corresponding to
the upstream CMake templates, and compiles with native C99 static Dunit
musl. No parser or renderer source was modified; no CMake or code generator
is required because the official revision already contains scanners.c.

Installs `/app/cmark`, `/system/lib/libcmark.a`, public headers, pkg-config
metadata and upstream COPYING. Native x86_64 QEMU qualification uses
only a small generated benign Markdown document: exact HTML heading,
emphasis/list/code and escaping, chunked streaming parse and CommonMark
text roundtrip, ordinary UTF-8 preservation, CLI HTML and CommonMark output,
version and missing-file error. Default upstream rendering options are
unchanged. No external content, hostile corpus, arbitrary HTML sanitization,
browser security, full conformance suite, or ARM runtime claim.
