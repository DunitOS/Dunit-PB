# curl — DunitOS native port

Pinned upstream curl 8.24.0, released 2026-12-09; immutable release archive SHA-256 `fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174` verified against official GitHub release. License notice retained in `COPYING` and installed under `/system/share/licenses/curl/`.

## Build and installation

- x86_64 Dunit musl static `/app/curl`, development archive `/system/lib/libcurl.a`, headers `/system/include/curl/`, `/system/lib/pkgconfig/libcurl.pc`. Mbed TLS 4.1.2 LTS is a separate target package dependency. Default protocols: `file`, `http`, `https`; HTTP/2/3, compression libraries and other optional protocols not enabled. Upstream configure's host tuple is the conventional musl cross-build selector; the actual ELF is native Dunit, not Linux ABI.
- `DUNIT_SYSROOT`, `DUNIT_NATIVE_CC`, `DESTDIR`, `CURL_TLS_PREFIX` required; optional `CURL_SOURCE_ARCHIVE` uses cached official release with mandatory digest check. `CURL_HTTP_ONLY=1` explicitly selects no-TLS diagnostic build. No root install.
- SDK requires the existing opt-in `libdunit_posix_sockets.a` and `dunit/posix-sockets.h` prepared by `tools/ensure_posix_sockets.py --sysroot ...`. The port consumes only an established process-local NET_CONNECT grant through the actual supervisor handoff. No new or default network authority is granted. Ordinary offline use works with no grant; networking requires already authorized launcher. External libcurl applications select their own existing grant with `dunit_socket_use_grant` per SDK contract.
- Narrow source patch uses adapter nonblocking method and normal supported readiness; terminal ERR/HUP/NVAL preserved. Native pipe2 supplies wakeup because eventfd unavailable. Unsupported Linux alarm and effective UID probes disabled. Blocking resolver's existing 15-second deadline means curl's shorter name-lookup timeout is not guaranteed. General upstream suite/IPv6/HTTPS-proxy/other optional behavior unqualified.
- Link closure: `-lcurl -lmbedtls -lmbedx509 -lmbedcrypto -ldunit_posix_sockets`, normal Dunit SDK wrapper. No target library or header discovered via host pkg-config.
- Default CA bundle path `/system/etc/ssl/certs/ca-bundle.crt` must be provisioned by a trusted source; package ships no global trust store or test CA. PEM can be supplied explicitly via `--cacert`. No certificate verification bypass.

## Native qualification

Four independent native x86_64 QEMU BIOS/TCG lanes passed for the exact final artifacts, then passed again after executor recovery. Both ELF profiles and the libcurl archive rebuilt byte-identically. See `proofs/x86_64.json` and the separate native evidence pack.

1. HTTP-only executable: actual DNS, redirect, chunked response and POST echo (both status 200; exit 0) through E1000 and stock netd.
2. Default Mbed TLS executable: real TLS 1.3 to private OpenSSL peer, a locally generated explicitly trusted CA and matching DNS identity, status 200, exact payload, exit 0.
3. Same default executable, deliberately configured ordinary local trust store with unrelated CA: actual Mbed TLS rejects signer, exit 60, server receives **no HTTP request**. The upstream Mbed TLS backend's `%{ssl_verify_result}` write-out still reports 0 on the rejected handshake; it must not be used alone as a verification decision. No `--insecure` or verification bypass was used.
4. Ordinary terminal execution without any network grant: `curl --version`, `curl -sS file:///data/curl-offline.txt`, and an independently linked libcurl application with exact 31-byte data oracle, all exit 0 and clean VFS handles.

The network lanes use a private opt-in init with ordinary argv to a service that receives the **unchanged existing** NET_CONNECT grant, stock netd and exact kernel. The package does not change stock boot catalog, general shell/desktop authority, ABI, rights or kernel. Replay uses QEMU CPU `max` with emulated RDSEED/RDRAND. The same exact HTTPS executable additionally passed the two local TLS lanes on the strict V2 kernel (trusted=ready, source=cpu): trusted explicit CA gave TLS 1.3 and HTTP 200; unrelated CA was refused with exit 60 and no HTTP request. See `proofs/x86_64-strict-entropy.json`. This is not qualification of physical entropy, the default global trust store or a public Internet deployment. Test CA/private keys are not installed or published. No compression, public Internet, Git HTTPS, arbitrary launcher networking, ARM runtime or hardware qualification is asserted.
