# Native libxml2 2.15.4

Official GNOME release, SHA256 pinned. Native Clang23.1.5 static x86_64 target library, real Dunit musl, exact qualified zlib. Offline-controlled XML/HTML parse, ISO8859-1 conversion, namespace XPath and chunked parser qualified by actual Dunit QEMU guest. No host browser, external document resolution, network, arbitrary web-content qualification, dynamic loading, XSLT, ARM, or complete WPE engine claim. Guest reports two present musl `brk` unsupported probes before successful fallback and clean exit.

The standalone recipe is source-only; it uses static CMake compilation checks only. The supplied separate guest witness is the runtime proof. Upstream libxml2 2.15 removes legacy APIs; CMake's LEGACY configuration enables zlib support despite the dependent user option disabled. HTTP and dynamic modules are off. Actual archive has 36 native object members, SHA256 da7492aeaa196df20037efb28c1ed9526ef8894e6260d79762797b4f879bb738. See `proofs` and `tests`.
