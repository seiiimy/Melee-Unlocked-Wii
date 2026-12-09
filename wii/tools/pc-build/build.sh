#!/bin/bash
# Melee Wii + YouGame Online: everything to build it, inside WSL Ubuntu (run as root by setup.ps1).
# Logs to build.log beside this script; the last line of status.txt says how it ended.
HERE="$(cd "$(dirname "$0")" && pwd)"
LOG="$HERE/build.log"
exec > >(tee -a "$LOG") 2>&1
status() { echo "$*" > "$HERE/status.txt"; echo "== $*"; }
fail() { status "ERROR: $*"; exit 1; }
set -o pipefail
ISO="$(ls "$HERE"/../*.iso 2>/dev/null | head -1)"
[ -f "$ISO" ] || fail "no ISO de Melee en $(dirname "$HERE")"
W=/root/melee-wii
DKP=/opt/devkitpro-libogc-3.1.0
echo "== $(date) ISO: $ISO"

status "1/7 paquetes de Ubuntu"
export DEBIAN_FRONTEND=noninteractive
apt-get update -q && apt-get install -y -q git python3 python3-pip ninja-build cmake make wget curl ca-certificates \
  build-essential bzip2 xz-utils zip unzip pkg-config || fail "apt-get"

status "2/7 devkitPro (devkitPPC, libfat, zlib)"
if ! command -v dkp-pacman >/dev/null; then
  # El script oficial usa apt-key (ya no existe en Ubuntu nuevo): repo a mano con signed-by
  apt-get install -y -q gnupg apt-transport-https || true
  mkdir -p /usr/share/keyrings
  curl -fsSL https://apt.devkitpro.org/devkitpro-pub.gpg -o /tmp/dkp.gpg || fail "bajar llave devkitPro"
  if grep -q 'BEGIN PGP' /tmp/dkp.gpg; then
    gpg --dearmor < /tmp/dkp.gpg > /usr/share/keyrings/devkitpro-pub.gpg || fail "dearmor llave"
  else
    cp /tmp/dkp.gpg /usr/share/keyrings/devkitpro-pub.gpg
  fi
  echo "deb [signed-by=/usr/share/keyrings/devkitpro-pub.gpg] https://apt.devkitpro.org stable main" > /etc/apt/sources.list.d/devkitpro.list
  apt-get update -q || fail "apt-get update con repo devkitPro"
  apt-get install -y devkitpro-pacman || fail "instalar devkitpro-pacman (apt)"
fi
command -v dkp-pacman || fail "dkp-pacman no quedo en el PATH"
[ -f /etc/mtab ] || ln -s /proc/self/mounts /etc/mtab
dkp-pacman -Syu --noconfirm && dkp-pacman -S --needed --noconfirm wii-dev ppc-zlib || fail "dkp-pacman wii-dev"

status "3/7 libogc 3.1.0 (la que exige el port) en $DKP"
if ! grep -q '_V_MINOR_\s*1' "$DKP/libogc/include/ogc/libversion.h" 2>/dev/null || ! grep -q '_V_MAJOR_\s*3' "$DKP/libogc/include/ogc/libversion.h"; then
  rm -rf "$DKP" && cp -a /opt/devkitpro "$DKP" || fail "copiar devkitpro"
  rm -rf /root/libogc && git clone -q --depth 1 --branch v3.1.0 https://github.com/devkitPro/libogc /root/libogc || fail "clonar libogc"
  (cd /root/libogc && export DEVKITPRO=$DKP DEVKITPPC=$DKP/devkitPPC PATH=$DKP/devkitPPC/bin:$PATH && \
   make -j"$(nproc)" && make install) || fail "compilar libogc 3.1.0"
fi
grep -E '_V_(MAJOR|MINOR|PATCH)_' "$DKP/libogc/include/ogc/libversion.h"

status "4/7 melee-wii + parche YouGame"
if [ ! -d "$W/.git" ]; then
  git clone -q https://github.com/wize-logic/melee-wii "$W" || fail "clonar melee-wii"
fi
cd "$W" || fail "cd"
if ! git log --oneline -1 | grep -q YouGame && [ ! -f wii/src/slippi/so_yg.c ]; then
  git checkout -q 7ec27bebc || fail "checkout 7ec27bebc"
  git apply "$HERE/melee-wii-yougame.patch" || fail "aplicar el parche"
fi

status "5/7 main.dol y build matching del decomp"
mkdir -p orig/GALE01/sys
[ -f orig/GALE01/sys/main.dol ] || python3 "$HERE/extract_dol.py" "$ISO" orig/GALE01/sys/main.dol || fail "sacar main.dol"
python3 configure.py && ninja || fail "build matching (decomp)"

status "6/7 melee.dol (Wii)"
cmake --preset wii && cmake --build --preset wii || fail "build Wii"

status "7/7 zip para la SD"
python3 wii/tools/make_release.py --iso "$ISO" || fail "make_release"
mkdir -p "$HERE/out" && cp build/release/*.zip build/wii/melee.dol "$HERE/out/" || fail "copiar"
# pruebas de YouGame sin Wii (no bloquean)
(apt-get install -y -q gcc-powerpc-linux-gnu qemu-user >/dev/null && \
  git clone -q --depth 1 https://github.com/hero88go/melee-unlocked /root/melee-unlocked 2>/dev/null; \
  MU=/root/melee-unlocked B=/root/yg-tests sh wii/tests/host/yg_run.sh 2>&1 | grep -E ': ok|FAIL|ERROR' ) || echo "(pruebas host: ver arriba)"
status "LISTO: $(ls "$HERE"/out/*.zip)"
