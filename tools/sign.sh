#!/bin/sh
# usage: tools/sign.sh <package folder> <private key.pem>
set -e
KEY=$(realpath "$2"); cd "$1"
rm -f SHA256SUMS SHA256SUMS.sig
find . -type f ! -name 'SHA256SUMS*' ! -path './logs/*' ! -path './config/config.json' | LC_ALL=C sort | xargs sha256sum > SHA256SUMS
openssl pkeyutl -sign -inkey "$KEY" -rawin -in SHA256SUMS -out SHA256SUMS.sig
