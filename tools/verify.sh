#!/bin/sh
# usage: tools/verify.sh <unzipped package folder> <M4Lych public key.pem>
# Always use a public key you got from M4Lych, not the one inside the package.
KEY=$(realpath "$2"); cd "$1" || exit 1
openssl pkeyutl -verify -pubin -inkey "$KEY" -rawin -in SHA256SUMS -sigfile SHA256SUMS.sig && sha256sum -c --quiet SHA256SUMS && echo "GENUINE M4Lych release"
