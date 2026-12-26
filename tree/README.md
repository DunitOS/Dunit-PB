# tree 2.3.2

Native x86_64 Dunit musl static stdout-only read-only regular-file and
directory name listing profile. Pinned official upstream mirror commit.
No fake inode, mount, ownership, permission, symlink, timestamp or size
claims. Unsupported mode requests fail before output-file creation.
## Native qualification

Actual x86_64 DunitOS (QEMU BIOS TCG, 1 CPU, 512 MiB) SDK fixture
created four real directories and five regular files, including one hidden
file, two nested levels and an empty directory. Independently built pristine
upstream host tree provided exact stdout references. The native CLI matched
them byte-for-byte (ASCII charset) for default recursive listing (four dirs,
four visible files), -a (four dirs, five files), -d, -L 1, empty directory,
regular-file operand and missing path. The ordinary regular entries are
listed normally; a regular-file root operand retains upstream's existing
"error opening dir" diagnostic with a one-file count and Exit 0.
Missing operand Exit 2.

Explicit permissions (-p), ownership (-u), inode (--inodes), symlink
follow (-l), filesystem filter (-x), and output-file (-o) all refused
(Exit 1) before generating fabricated output or creating a destination.
All original input bytes remained unchanged, destination absent; 13
actual native children, parent Exit 0, VFS handles clean. CLI and license
byte-identical fresh builds. See `proofs/x86_64.json`.

Build selects portable non-Linux paths. Native patch restricts all
unavailable metadata-dependent and alternate full-tree/structured output
modes; ordinary names/types come from the actual native stat and directory
APIs. Directory open failures, readdir errors, and closedir errors remain
errors, and non-regular/non-directory types are not guessed or traversed.
No symlink fixture, ARM, other file types, title/output-file generation,
full upstream suite or adversarial tests are claimed. Upstream commit is
pinned from its annotated release tag, not a signed-release claim.

```sh
DUNIT_SYSROOT=/path/to/dunit-sysroot \
DUNIT_NATIVE_CC=/path/to/DunitOS/tools/dunit-native-cc \
DESTDIR=/path/to/stage ./build.sh
```
For an offline build, TREE_SOURCE refers to a local git checkout containing
the exact pinned commit. The build always uses a pristine Git archive.
