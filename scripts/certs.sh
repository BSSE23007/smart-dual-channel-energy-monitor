#!/bin/sh
set -e
cd "$(dirname "$0")/.." && mkdir -p certs && cd certs
openssl req -x509 -newkey rsa:2048 -nodes -days 365 -subj /CN=EnergyCA -keyout ca.key -out ca.crt
echo "subjectAltName=DNS:broker,DNS:web,DNS:localhost,DNS:host.wokwi.internal" > san.ext
for n in server device sim telegraf; do
  openssl req -newkey rsa:2048 -nodes -subj /CN=$n -keyout $n.key -out $n.csr
  openssl x509 -req -in $n.csr -CA ca.crt -CAkey ca.key -CAcreateserial -days 365 -extfile san.ext -out $n.crt
done
chmod 644 *.key   # development only, so containers can read them
h=../firmware/include/certs.h; : > $h
for p in CA:ca.crt CERT:device.crt KEY:device.key; do
  printf 'const char %s[] = R"(\n%s\n)";\n' ${p%:*} "$(cat ${p#*:})" >> $h
done
