# Git — priority port (planned)

First qualify an upstream-pinned local Git build against Dunit musl/static
zlib and actual native repository init/add/commit/status/log/branch and
persistence. HTTPS/remote helpers, subprocess behavior and broader command
support are separate gates, including an independently verified cURL/TLS
path. This is not yet a build recipe or qualified port.
