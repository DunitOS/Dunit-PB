#!/bin/sh
# Private test CA: certificate/public leaf only are copied to the guest.
set -eu
[ "$#" -eq 1 ]
mkdir -p "$1"
out=$(CDPATH= cd -- "$1" && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT HUP INT TERM
umask 077
openssl req -new -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -noenc \
    -subj '/CN=Dunit Mbed TLS local test CA' -days 2 -sha256 \
    -addext 'basicConstraints=critical,CA:TRUE,pathlen:0' \
    -addext 'keyUsage=critical,keyCertSign,cRLSign' \
    -keyout "$work/ca.key" -out "$work/ca.pem"
openssl req -new -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -noenc \
    -subj '/CN=localhost' -keyout "$work/leaf.key" -out "$work/leaf.csr"
cat > "$work/extensions" <<'EXT'
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature
extendedKeyUsage=serverAuth
subjectAltName=DNS:localhost
EXT
openssl x509 -req -in "$work/leaf.csr" -CA "$work/ca.pem" -CAkey "$work/ca.key" \
    -CAcreateserial -days 1 -sha256 -extfile "$work/extensions" -out "$work/leaf.pem"
openssl verify -purpose sslserver -verify_hostname localhost -CAfile "$work/ca.pem" "$work/leaf.pem"
install -m 644 "$work/ca.pem" "$out/mbed-local-ca.pem"
install -m 644 "$work/leaf.pem" "$out/mbed-local-leaf.pem"
