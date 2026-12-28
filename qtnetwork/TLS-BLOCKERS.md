# Native Qt TLS prerequisites (not a TLS port)

The current tested QtNetwork profile supports native direct numeric IPv4
TCP and an isolated plain HTTP/1.1 fixture. It does not support HTTPS.
QtBase and QtNetwork in that profile were configured without SSL/OpenSSL.
The separately qualified Dunit Mbed TLS/cURL profiles do not implement
Qt's OpenSSL backend and cannot be substituted for it.

Before qualifying actual QSslSocket or HTTPS:

1. Build and independently qualify a maintained upstream OpenSSL native
   static profile and its ordinary Dunit SDK dependencies. Preserve
   normal certificate validation and strict OS entropy; do not substitute
   host libraries, mocked entropy or a new hand-written TLS backend.
2. Qualify strict native entropy and clock behavior and release-mode
   QtCore entropy-failure handling. The separately tested [strict QtCore
   system entropy profile](../qtcore/strict-random/README.md) now checks the
   real native source and terminates if it is unavailable in Release. This is
   an opt-in Core profile; it is not the existing no-SSL GUI/network profile.
   These are prerequisites for any cryptographic claim, not optional
   runtime workarounds.
3. Reconfigure a separate QtBase profile with the official linked
   OpenSSL backend and the exact native libraries; compare ABI,
   headers, configuration and ordinary native QtCore/Gui/Widgets behavior.
   Do not relabel or mutate the currently verified no-SSL profile.
4. Qualify a separate true QtNetwork linked TLS candidate against a
   disposable isolated standards-based local peer using normal hostname,
   certificate and date verification. The trusted CA response must
   succeed; an unrelated CA must be rejected before application data is
   sent. Do not weaken verification to make a demonstration pass.

A maintained upstream candidate is [OpenSSL 3.5 LTS](https://openssl-library.org/source/). A verified source archive and independently qualified native static library are still required.

No native OpenSSL build, TLS-enabled Qt configuration, Qt HTTPS,
general Internet trust or production security claim is made by this note.
DNS, IPv6, UDP, server, proxy and HTTP/2 remain separate functional gates.
