#!/usr/bin/env python3
"""Read-only public bzip2 source TLS 1.3 evidence; never a trust-store producer."""
from __future__ import annotations
import argparse
import hashlib
import http.client
import json
from pathlib import Path
import re
import ssl
import subprocess
from datetime import datetime, timezone

ORIGIN = "github.com"
ASSETS = "release-assets.githubusercontent.com"
PATH = "/DunitOS/Dunit-PB/releases/download/source-bzip2-1.0.8-ab5a0317/bzip2-1.0.8.tar.gz"
ASSET_PREFIX = f"https://{ASSETS}/github-production-release-asset/1511547130/"
SOURCE_BYTES = 810029
SOURCE_SHA = "ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269"
UUID = re.compile(r"[0-9a-f]{8}(?:-[0-9a-f]{4}){3}-[0-9a-f]{12}\Z")
QUERY = re.compile(r"(?:[A-Za-z0-9._~!$&'()*+,;=:/-]|%[0-9a-fA-F]{2})+\Z")
CERTS = re.compile(rb"-----BEGIN CERTIFICATE-----\r?\n[A-Za-z0-9+/=\r\n]+?-----END CERTIFICATE-----")

def redirect_path(raw: str) -> str:
    """Match the exact native PBC one-hop policy, not permissive URL normalization."""
    if len(raw) > 4096 or not raw.startswith(ASSET_PREFIX):
        raise ValueError("reviewed release redirect refused")
    body = raw[len(ASSET_PREFIX):]
    uuid, sep, query = body.partition("?")
    if not sep or not UUID.fullmatch(uuid) or not 1 <= len(query) <= 3072 or not QUERY.fullmatch(query):
        raise ValueError("reviewed release redirect refused")
    # Callers use the known fixed hostname; preserve the opaque signed query.
    return raw[len(f"https://{ASSETS}"):]

def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()

def verified_context() -> ssl.SSLContext:
    ctx = ssl.create_default_context()
    ctx.minimum_version = ssl.TLSVersion.TLSv1_3
    ctx.maximum_version = ssl.TLSVersion.TLSv1_3
    if not ctx.check_hostname or ctx.verify_mode != ssl.CERT_REQUIRED:
        raise RuntimeError("verified TLS context required")
    return ctx

def connect(host: str, ctx: ssl.SSLContext):
    conn = http.client.HTTPSConnection(host, 443, timeout=30, context=ctx)
    conn.connect()
    if conn.sock is None or conn.sock.version() != "TLSv1.3":
        conn.close()
        raise RuntimeError("TLS 1.3 connection required")
    leaf = conn.sock.getpeercert(binary_form=True)
    if not leaf:
        conn.close()
        raise RuntimeError("peer certificate absent")
    return conn, leaf

def get_source(out: Path) -> dict:
    ctx = verified_context()
    headers = {"Accept-Encoding": "identity", "User-Agent": "DunitOS-PBC-public-evidence"}
    first, first_leaf = connect(ORIGIN, ctx)
    try:
        first.request("GET", PATH, headers=headers)
        response = first.getresponse()
        locations = response.headers.get_all("Location", [])
        if response.status not in (301, 302, 307, 308) or len(locations) != 1:
            raise RuntimeError("expected one reviewed release redirect")
        target = redirect_path(locations[0])
        status = response.status
    finally:
        first.close()
    second, second_leaf = connect(ASSETS, ctx)
    try:
        second.request("GET", target, headers=headers)
        response = second.getresponse()
        size = response.headers.get_all("Content-Length", [])
        enc = response.headers.get_all("Content-Encoding", [])
        if response.status != 200 or (size and size != [str(SOURCE_BYTES)]) or enc not in ([], ["identity"]):
            raise RuntimeError("unexpected source response")
        raw = response.read(SOURCE_BYTES + 1)
        if len(raw) != SOURCE_BYTES or digest(raw) != SOURCE_SHA:
            raise RuntimeError("source extent or digest differs")
    finally:
        second.close()
    # Do not log or persist the signed CDN query, source body or headers.
    for host, leaf in [(ORIGIN, first_leaf), (ASSETS, second_leaf)]:
        (out / f"{host}-actual-leaf.der").write_bytes(leaf)
    return {"first_status": status, "second_status": 200, "redirect_admitted": True,
            "redirect_count": 1, "source_size": len(raw), "source_sha256": digest(raw),
            "actual_leaf_sha256": {ORIGIN: digest(first_leaf), ASSETS: digest(second_leaf)}}

def capture_verified_server_chain(host: str, out: Path, actual_leaf: str) -> dict:
    cmd = ["openssl", "s_client", "-connect", f"{host}:443", "-servername", host,
           "-verify_hostname", host, "-verify_return_error", "-showcerts", "-tls1_3"]
    result = subprocess.run(cmd, input=b"", stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE, timeout=45, check=False)
    if result.returncode:
        raise RuntimeError(f"verified OpenSSL chain capture failed for {host}")
    certs = CERTS.findall(result.stdout)
    if not 1 <= len(certs) <= 8:
        raise RuntimeError(f"unexpected public chain count for {host}")
    records = []
    for i, pem in enumerate(certs):
        der = ssl.PEM_cert_to_DER_cert(pem.decode("ascii"))
        path = out / f"{host}-server-chain-{i}.pem"
        path.write_bytes(pem + b"\n")
        meta = subprocess.run(["openssl", "x509", "-in", str(path), "-noout",
                               "-subject", "-issuer", "-dates", "-fingerprint", "-sha256"],
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              timeout=10, check=True).stdout.decode("utf-8").splitlines()
        records.append({"file": path.name, "sha256": digest(der),
                        "size": len(der), "public_metadata": meta})
    return {"tls": "TLSv1.3", "verified_by_runner_ca_and_hostname": True,
            "chain": records, "actual_http_leaf_matches_chain_leaf": records[0]["sha256"] == actual_leaf}

def main() -> None:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out", type=Path, required=True)
    a = p.parse_args()
    out = a.out.resolve()
    if a.out.is_symlink() or out.exists() or out.is_relative_to(Path("/dev")):
        raise RuntimeError("fresh regular evidence directory required")
    out.mkdir(parents=True)
    try:
        source = get_source(out)
        chains = {host: capture_verified_server_chain(host, out, source["actual_leaf_sha256"][host])
                  for host in (ORIGIN, ASSETS)}
    except Exception as error:
        # Never stringify network exceptions: they may contain the signed URL.
        raise SystemExit(f"Public TLS evidence failed: {type(error).__name__}") from None
    result = {"format": 1, "time_utc": datetime.now(timezone.utc).isoformat(),
              "scope": "host runner verified TLS, not Dunit guest qualification or admitted trust anchors",
              "source": source, "separate_verified_server_chain_handshakes": chains}
    (out / "receipt.json").write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
    print("Public source TLS 1.3 evidence captured; exact source digest verified.")

if __name__ == "__main__":
    main()
