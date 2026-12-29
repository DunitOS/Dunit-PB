#!/bin/sh
# Generate disposable local-only PKI fixture; never use these keys outside tests.
set -eu
: "${FIXTURE_DIR:?set empty test fixture directory}"
mkdir -p "$FIXTURE_DIR"; cd "$FIXTURE_DIR"; umask 077
openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -days 3650 -subj '/CN=Dunit local fixture CA' -addext 'basicConstraints=critical,CA:TRUE' -addext 'keyUsage=critical,keyCertSign,cRLSign' -keyout ca.key -out ca.pem
openssl req -new -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -subj '/CN=fixture.invalid' -keyout server.key -out server.csr
printf 'basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=serverAuth\nsubjectAltName=DNS:fixture.invalid\n' >server.ext
openssl x509 -req -in server.csr -CA ca.pem -CAkey ca.key -CAcreateserial -days 3650 -extfile server.ext -out server.pem
openssl verify -CAfile ca.pem -verify_hostname fixture.invalid server.pem
python3 - <<'PY'
import json,time
from pathlib import Path
Path('fixture_pem.h').write_text('#pragma once\n#define FIXTURE_VERIFY_TIME '+str(int(time.time())+60)+'LL\n'+''.join('static const char '+name+'[] = '+json.dumps(Path(f).read_text())+';\n' for name,f in [('ca_pem','ca.pem'),('server_pem','server.pem'),('server_key','server.key')]))
PY
