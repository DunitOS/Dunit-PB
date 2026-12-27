# Peg-E 1.3.7 native Dunit candidate

Peg-E is GottCode's existing GPL-3.0-or-later desktop peg-solitaire game;
this candidate compiles its unmodified C++ application and original artwork.
The pinned source revision is 8fd74569a37cda5a6593b42691e36cd4c0ad7b65
([official archive](https://codeload.github.com/gottcode/peg-e/tar.gz/8fd74569a37cda5a6593b42691e36cd4c0ad7b65)).
The SHA-256 is e38874e73b56feea6af6bf68445399480fec51a5db2774ed26a1a54a8b6a160b.

Use `build-candidate.sh` with `CANDIDATE_DIR` pointing to the verified
[QtWidgets candidate](../qtwidgets/README.md), `PEGE_SRC` the pinned official
archive, `DUNIT_OS_ROOT` the pinned SDK checkout and `DUNIT_LLVM_BIN` the
qualified LLVM toolchain. The recipe checks each native static link input,
pins resource metadata to the upstream commit timestamp, builds in a fresh
subdirectory and stages the original application icon, bundled Oxygen toolbar
icons, license and credits. The only separate C++ source imports the native
QDunitIntegrationPlugin. The provided Qt host moc and rcc are real tools;
LinguistTools is absent, so the initial profile does not compile translations.
No host Qt, X11/Wayland, external network or fabricated functionality.

Deployment overlay: `/app/peg-e`, `/system/share/dunit/apps/peg-e/dunit.toml`,
`/system/share/peg-e/icons/hicolor`, `/assets/icons/peg-e.png` and
`/system/share/licenses/peg-e/{COPYING,CREDITS}`. The actual executable resolves
the datadir relative to its application directory. The recipe does not
install the app or change the default desktop.

Real BIOS/QEMU x86-64 runs verified launch through the authorized native
DWM catalog, the original visible game, actual drag of a blue peg over its
neighbor into an empty hole, toolbar undo restoring a 398×341 board crop
pixel-for-pixel, and normal compositor close with Exit0 and client reap.
The final canonical ELF matched exactly across two independent builds with
normalized QtWidgets libraries and pinned RCC metadata. A fresh native run
used a different randomized board and again passed move/undo/close.
See `proofs/x86_64-native.json` for the first proof, and
`proofs/x86_64-canonical.json` plus `proofs/canonical-link-inputs.json`
for the final qualified candidate.

For the legacy default profile, unqualified: autosave/persistence, modal
dialogs/popups (single top-level), complete menus/actions/themes, multiwindow,
translations, ARM,
actual hardware and full Qt/POSIX compatibility. The guest explicitly logs
known unsupported musl syscall sentinels (statx, uname, flock, brk, readlink,
chmod/fchmod, sched_getaffinity); no fake successful result or relaxed
privileges. This is a genuine playable upstream application candidate,
not an installed package or full port claim.


## Opt-in QPA profiles (x86-64)

The existing default `PEGE_QPA_PROFILE=legacy` and its original build proof
remain unchanged. The two opt-in profiles link the **same upstream application
source and original artwork** against separately built, exact pinned native
QPA/bridge archives; no Peg-E source changes or system installation occur.

- `PEGE_QPA_PROFILE=multi` uses the [two-top-level QPA](../qtgui/qpa/multi/README.md).
  The genuine app passed real game move, pixel-exact Undo and normal close;
  menus/dialogs remain unqualified in this profile.
- `PEGE_QPA_PROFILE=modal` uses the isolated stable-identity native modal
  QPA and DunitOS SDK revision `9d918085ec4a407ab48611904bf700f1ffd8c858`
  with Dunit-WM `1b7ffa4c77bb51de44a5d52ec7574c8b132da637`
  (the exact Stage5 V3 production candidate). Its genuine upstream Game
  menu opened the New Game dialog (Algorithm, Difficulty, Seed, OK, Cancel);
  an ordinary legal peg drag beginning on the visible parent board while
  the dialog was mapped did not change the board. Mouse Cancel restored
  the entire board pixel-for-pixel; the same drag then succeeded, Undo
  restored the board exactly, and red close exited with code 0 and client reap.
  The native role was application-modal. The dialog currently displays
  generic Window chrome instead of the upstream New Game title. No keyboard
  menu navigation, other dialogs, tooltips, arbitrary popup hierarchy,
  system theme, persistence, full Qt/POSIX or ARM/hardware claim.

For either opt-in profile, set `PEGE_QPA_PLUGIN` and `PEGE_QPA_BRIDGE`
to the independently built qualified archive paths in the corresponding
QPA candidate output. Set `DUNIT_OS_ROOT` to the exact clean SDK revision
specified in [opt-in-link-inputs.json](proofs/opt-in-link-inputs.json).
The build verifies every common Qt static library and resource object,
the two explicitly supplied QPA archives, every newly compiled original
Peg-E object against the canonical source-build receipt, and the final
ELF digest against the selected qualified profile before staging. By default
the output directories are separate (`peg-e-multi-candidate`,
`peg-e-modal-candidate`); an existing directory is never overwritten.
The archive pins require exact inputs, not merely a matching Qt version.

See [two-top-level native proof](proofs/x86_64-multi.json) and
[modal V3 native proof](proofs/x86_64-modal-v3.json) for the application-specific
scope and exact identities. Known optional musl syscall diagnostics remain.
