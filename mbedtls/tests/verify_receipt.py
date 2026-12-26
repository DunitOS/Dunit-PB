#!/usr/bin/env python3
"""Create/check receipt from actual native harness output and target archives.
Run from the qualification stage containing proof/, stage-repro/, build/.
No QEMU or artifact execution is performed by this verifier.
"""
import hashlib
import json
from pathlib import Path
import subprocess

root = Path('.')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def artifact(path, target_path=None):
    return {'path': target_path or str(path), 'sha256': sha(path), 'bytes': path.stat().st_size}


prefix = root / 'stage-repro/system'
original = root / 'stage/system'
repeated = root / 'stage-repro2/system'
archive_names = ['libmbedtls.a', 'libmbedx509.a', 'libtfpsacrypto.a', 'libmbedcrypto.a']
archives = []
for name in archive_names:
    path = prefix / 'lib' / name
    assert path.read_bytes() == (repeated / 'lib' / name).read_bytes(), name
    headers = subprocess.check_output(['readelf', '-h', str(path)], text=True)
    objects = headers.count('REL (Relocatable file)')
    assert objects > 0 and headers.count('ELF64') == objects
    assert headers.count('Advanced Micro Devices X86-64') == objects
    archives.append({**artifact(path, 'system/lib/' + name), 'elf': 'ELF64 REL x86_64', 'members': objects})
assert (prefix / 'lib/libtfpsacrypto.a').read_bytes() == (prefix / 'lib/libmbedcrypto.a').read_bytes()
assert not list(prefix.rglob('*.so*'))


def verify_run(path, features):
    data = json.loads(path.read_text())
    assert data['ok'] and data['booted'] and data['markers_checked']
    assert data['exit_code'] == 0 and not data['missing_markers'] and not data['forbidden_hits']
    assert features in data['boot_serial']
    modes = []
    for result, name in zip(data['commands'], ['mbedtls_selftest', 'mbedtls_native_platform'], strict=True):
        output = result['serial_output']
        assert result['command'] == 'exec /app/' + name and not result['timed_out']
        assert f'[EXEC] /app/{name} returned code=0' in output
        assert '[PROCESS-RUN] VFS handles clean' in output
        assert not any(m in output for m in ['[PANIC]', '[USER-FAULT]', 'FAIL line='])
        if name == 'mbedtls_selftest':
            assert 'Executed 27 test suites' in output and '[ All tests PASS ]' in output
            assert 'ENTROPY test: passed' in output
        else:
            for marker in ('PSA SHA256 known-answer PASS', 'PSA RNG initialized and two deliveries succeeded',
                           'X509 verification result=0 flags=0x00000000', 'verification-required TLS context PASS'):
                assert marker in output
            assert 'realtime=' in output and 'UTC=' in output
        modes.append({'name': name, 'exit': 0, 'duration_s': result['duration_s'], 'vfs_handles_clean': True})
    return {'cpu_marker': features, 'harness_receipt_sha256': sha(path), 'commands': modes, 'passed': True}


features = ['[ENTROPY] csprng=chacha20 rdseed=0 rdrand=0', '[ENTROPY] csprng=chacha20 rdseed=1 rdrand=1']
final_lanes = [verify_run(root / f'proof/final-qemu-{lane}.json', evidence) for lane, evidence in zip(['default', 'max'], features)]
initial_lanes = [verify_run(root / f'proof/native-qemu-{lane}.json', evidence) for lane, evidence in zip(['absolute', 'max'], features)]
receipt = {
    'format': 1, 'package': 'mbedtls', 'version': '4.1.2', 'bundled_tf_psa_crypto': '1.1.2',
    'target': 'x86_64', 'mode': 'musl-static', 'license': 'Apache-2.0',
    'source_sha256': sha(root / 'downloads/mbedtls-4.1.2.tar.bz2'),
    'musl_revision': '7492af8fcdc070c546769403091930f7b55add76',
    'musl_libc_a_sha256': '5d7b25547537849f735c0bea1eca5dd7876480eb5d9e253a0ac08ad9f4e417e9',
    'compiler': 'GCC 14.2.0 with OS-native x86-64 baseline wrapper', 'cmake': '3.31.6',
    'kernel_sha256': sha(root / 'build/final-native-iso/boot/kernel.elf'),
    'root_archive_sha256': sha(root / 'build/final-native-iso/boot/root-archive.bin'),
    'iso_sha256': sha(root / 'build/mbedtls-final-native.iso'),
    'target_artifacts': archives, 'archive_reproducibility': 'two independent clean archive sets byte-identical',
    'witness_artifacts': [artifact(p, '/app/' + p.name) for p in sorted((root / 'build/final-overlay/app').iterdir())],
    'native_qemu': {'machine': 'q35', 'firmware': 'BIOS', 'accel': 'tcg', 'vcpus': 4, 'mem_mib': 512,
                    'lanes': final_lanes, 'upstream_selftest_suites_each': 27},
    'superseded_initial_source_path_variant': {
        'archives': [artifact(original / 'lib' / name, 'system/lib/' + name) for name in archive_names],
        'native_lanes': initial_lanes,
        'difference': 'Only libmbedtls.a bytes differ due to compiler source path normalization; original preserved for early cURL integration qualification.'},
    'limits': [
        'Actual x86_64 DunitOS guest; no ARM or physical hardware claim.',
        'Positive upstream self-test and local X.509/required TLS context only; socket transport proven separately by curl package.',
        'Default emulated CPU lacks RDSEED/RDRAND, so kernel may use timing/jitter fallback. Successful RNG API calls are not evidence of entropy strength or production-safe TLS on that configuration.',
        'CPU max emulates RDSEED/RDRAND availability; this is not physical hardware assurance.',
        'Unmodified default Mbed TLS config, including certificate validity checks and native entropy path; no TLS downgrade or certificate bypass.',
        'No security audit or complete upstream test-suite claim. Deployment requires strong entropy readiness and trust-store policy.',
        'Two expected musl brk ENOSYS diagnostics per application may precede successful mmap-backed allocation.'
    ],
}
assert receipt['source_sha256'] == '392215e5e4846df04e2f4c4516079303bd73edde837d8f3e68fb4d4d7ddf0126'
output = root / 'recipe/mbedtls/proofs/x86_64.json'
output.parent.mkdir(parents=True, exist_ok=True)
output.write_text(json.dumps(receipt, indent=2) + '\n')
print('Mbed TLS 4.1.2: 4 archives, 2 byte-identical clean builds; final native 2/2 lanes, 27 upstream self-test suites each; PSA/X509 normal native PASS.')
