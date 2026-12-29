# libepoxy 1.5.10, static x86_64 CPU-oriented profile

This package builds the real upstream GL/EGL dispatch source and generated headers. It does **not** implement OpenGL or supply EGL, an EGL driver, a GPU device, or X11/Wayland/GLX. It is an enabling dependency for building GTK 4 with its existing software Cairo renderer while preserving the original “no EGL provider” failure path. Do not invoke GL/EGL dispatch functions when `epoxy_has_egl()` returns false. The pkg-config `epoxy_has_egl=1` means that the EGL dispatch code exists at compile time, not that a provider exists at runtime. No ARM or GPU/runtime qualification is implied.

Source and exact SHA-256 are in package.toml. The two Khronos headers are pinned and verified independently in build.sh. The documented `EGL_NO_PLATFORM_SPECIFIC_TYPES` branch avoids choosing a foreign platform's native window type. The original source and Khronos license notices are preserved.

This package alone does not provide GTK, a GDK Dunit backend, or GTK window rendering. The native witness checks the real provider probe twice without a provider and must return false both times.

Native historical x86_64 QEMU proof (2026-12-29): GCC -O2 compiled all four genuine upstream dispatch objects. Archive SHA-256 `a5f59aa1a3cf058a13a91b44603541fd103ee24ec0da946075952cd946ade60e`; exact static ET_EXEC witness SHA-256 `ae272879e99ba9cbf523b3190a04149b55ebf89a66ef947a826908d5d63c40c8` on kernel SHA-256 `4379b10c46aa89621e577db7f8b8598505640804010b56d85b671ea325149320` returned `EPOXY_NO_PROVIDER_PASS`, exit 0. This verifies absence detection under Dunit, not GPU support. Current-main-kernel validation is separate.

Current-main replay: fresh d5b2f9c kernel SHA256 74bb69c9736f2eaee754a7a30f4fd22b1288bf39c20af470717110bedfeea87d ran the exact witness again, exit 0 and clean VFS handles, no fake provider. This does not qualify GL.
