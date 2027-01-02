#!/usr/bin/env python3
"""Build only the ordinary test runner and auditor from pinned native Rust inputs."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--os-root',type=Path,required=True)
p.add_argument('--out',type=Path,required=True)
p.add_argument('--cargo',default='cargo')
a=p.parse_args()
root=a.os_root.resolve(strict=True); out=a.out.resolve()
if a.out.is_symlink() or out.exists() or out.is_relative_to(Path('/dev')):
    raise SystemExit('fresh ordinary output required')
here=Path(__file__).resolve().parent
out.mkdir(parents=True)
shutil.copytree(here/'src',out/'src')
shutil.copyfile(here/'Cargo.lock',out/'Cargo.lock')
lib=lambda path:json.dumps(str(root/'userspace'/path))
(out/'Cargo.toml').write_text(f'''[package]
name = "wpe-native-audit"
version = "0.1.0"
edition = "2021"
[dependencies]
libdunit = {{ path = {lib('libdunit')} }}
dunit_tls_core = {{ path = {lib('tls-core')} }}
[[bin]]
name = "wpe-native-audit"
path = "src/main.rs"
test = false
[[bin]]
name = "wpe-native-build"
path = "src/runner.rs"
test = false
''')
env=dict(os.environ,CARGO_TARGET_DIR=str(out/'target'))
subprocess.run([a.cargo,'build','--offline','--locked','--manifest-path',str(out/'Cargo.toml'),'--release','--target',str(root/'userspace/x86_64-unknown-none.json'),'-Z','build-std=core,alloc','-Z','build-std-features=compiler-builtins-mem','-Z','json-target-spec'],env=env,check=True)
