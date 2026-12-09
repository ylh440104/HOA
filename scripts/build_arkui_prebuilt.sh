#!/bin/bash
# Build ArkUI-X (HOA manifest) and collect the three prebuilt files the
# official SDK does not ship: arkComponent.abc, jsEnumStyle.abc, stub.an.
#
# Requirements: Ubuntu 22.04/24.04, >=100 GB free disk, >=16 GB RAM, 8+ cores
# recommended. Takes roughly 3-8 hours depending on the machine.
#
# Usage:
#   WORK=~/arkui-x-hoa JOBS=8 ./scripts/build_arkui_prebuilt.sh
#   # result: $WORK/arkui_prebuilt.tgz  (copy contents to prebuilt/arkui/)
set -euo pipefail

WORK=${WORK:-$HOME/arkui-x-hoa}
JOBS=${JOBS:-$(nproc)}
REPO_URL=${REPO_URL:-https://gitcode.com/harmony-on-android/manifest}
BRANCH=${BRANCH:-hoa-weekly}
MANIFEST=${MANIFEST:-hoa-weekly.xml}

need() { command -v "$1" >/dev/null 2>&1 || { echo "missing: $1"; MISSING=1; }; }
MISSING=0
for c in git git-lfs python3 curl unzip java; do need "$c"; done
if [ "$MISSING" = 1 ]; then
  echo "install: sudo apt-get install -y git git-lfs python3 curl unzip openjdk-17-jdk build-essential"
  exit 1
fi
export JAVA_HOME=${JAVA_HOME:-$(dirname $(dirname $(readlink -f $(command -v javac))))}

mkdir -p "$WORK" "$WORK/bin"
cd "$WORK"
if [ ! -x "$WORK/bin/repo" ]; then
  curl -s https://raw.gitcode.com/gitcode-dev/repo/raw/main/repo-py3 -o "$WORK/bin/repo"
  chmod +x "$WORK/bin/repo"
fi
export PATH="$WORK/bin:$PATH"

if [ ! -d .repo ]; then
  repo init -u "$REPO_URL" -b "$BRANCH" -m "$MANIFEST" --no-repo-verify
fi
repo sync -c -j"$JOBS"
repo forall -c 'git lfs pull'

bash build/prebuilts_download.sh --build-arkuix --skip-ssl

./build.sh --product-name arkui-x --target-os android \
  --gn-args 'build_target_arch="arm64"'

OUT="$WORK/out/arkui-x/aosp_clang_arm64_release"
JSI="$OUT/obj/foundation/arkui/ace_engine/frameworks/bridge/declarative_frontend/engine/jsi"
mkdir -p "$WORK/prebuilt_out"
cp -v "$JSI/arkComponent.abc" "$WORK/prebuilt_out/" || true
cp -v "$JSI/jsEnumStyle.abc" "$WORK/prebuilt_out/" || true
cp -v "$OUT/gen/arkcompiler/ets_runtime/stub.an" "$WORK/prebuilt_out/" || true
tar -czf "$WORK/arkui_prebuilt.tgz" -C "$WORK/prebuilt_out" .
ls -lh "$WORK/arkui_prebuilt.tgz"
echo "DONE. Copy $WORK/prebuilt_out/* into prebuilt/arkui/ and push."
