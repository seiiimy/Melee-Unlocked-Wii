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
rm -f /etc/apt/sources.list.d/devkitpro.list /usr/share/keyrings/devkitpro-pub.gpg
export DEBIAN_FRONTEND=noninteractive
apt-get update -q && apt-get install -y -q git python3 python3-pip ninja-build cmake make wget curl ca-certificates \
  build-essential bzip2 xz-utils zip unzip pkg-config || fail "apt-get"

# devkitPPC + libogc 3.1.0 ya listos en $DKP: pasos 2 y 3 saltados (LIMPIAR.bat borra /opt/devkitpro)
if [ -x "$DKP/devkitPPC/bin/powerpc-eabi-gcc" ] && grep -q '_V_MINOR_\s*1' "$DKP/libogc/include/ogc/libversion.h" 2>/dev/null &&
   grep -q '_V_MAJOR_\s*3' "$DKP/libogc/include/ogc/libversion.h"; then
  status "2-3/7 devkitPPC y libogc 3.1.0 ya listos ($DKP)"
  export DEVKITPRO=$DKP DEVKITPPC=$DKP/devkitPPC
else
status "2/7 devkitPro (imagen oficial devkitpro/devkitppc de Docker Hub)"
  D=/opt/devkitpro
  if [ ! -x "$D/devkitPPC/bin/powerpc-eabi-gcc" ] || [ ! -d "$D/libogc" ]; then
    python3 "$HERE/pull_dkp.py" devkitpro/devkitppc latest / || fail "bajar imagen devkitppc"
  fi
  "$D/devkitPPC/bin/powerpc-eabi-gcc" --version | head -1 || fail "devkitPPC no funciona"
  ls "$D"/libogc/lib/wii/libfat.a "$D"/portlibs/ppc/lib/libfat.a 2>/dev/null | grep . || echo "(aviso: no veo libfat.a)"
  if [ ! -f "$D/portlibs/ppc/lib/libz.a" ]; then
    echo "zlib para PPC no viene en la imagen: compilando desde GitHub"
    rm -rf /root/zlib && git clone -q --depth 1 --branch v1.3.1 https://github.com/madler/zlib /root/zlib || fail "clonar zlib"
    (cd /root/zlib && CHOST=powerpc-eabi CC=$D/devkitPPC/bin/powerpc-eabi-gcc AR=$D/devkitPPC/bin/powerpc-eabi-ar \
       RANLIB=$D/devkitPPC/bin/powerpc-eabi-ranlib CFLAGS="-O2 -mcpu=750 -meabi -mhard-float" \
       ./configure --static --prefix=$D/portlibs/ppc && make -j"$(nproc)" libz.a && make install) || fail "compilar zlib PPC"
  fi
  export DEVKITPRO=$D DEVKITPPC=$D/devkitPPC
  
  status "3/7 libogc 3.1.0 (la que exige el port) en $DKP"
  if ! grep -q '_V_MINOR_\s*1' "$DKP/libogc/include/ogc/libversion.h" 2>/dev/null || ! grep -q '_V_MAJOR_\s*3' "$DKP/libogc/include/ogc/libversion.h"; then
    rm -rf "$DKP" && cp -a /opt/devkitpro "$DKP" || fail "copiar devkitpro"
    rm -rf /root/libogc && git clone -q --depth 1 --branch v3.1.0 https://github.com/devkitPro/libogc /root/libogc || fail "clonar libogc"
    CAT="$(command -v catnip || ls $DKP/tools/bin/catnip 2>/dev/null | head -1)"
    [ -n "$CAT" ] || { find $DKP -maxdepth 3 -iname '*catnip*'; fail "no encuentro catnip en devkitPro"; }
    (cd /root/libogc && export DEVKITPRO=$DKP DEVKITPPC=$DKP/devkitPPC LIBOGC_VER=v3.1.0 \
       PATH=$DKP/tools/bin:$DKP/devkitPPC/bin:$PATH && \
     "$CAT" && "$CAT" install) || fail "compilar libogc 3.1.0 (catnip)"
  fi
  grep -E '_V_(MAJOR|MINOR|PATCH)_' "$DKP/libogc/include/ogc/libversion.h"
  
fi

status "4/7 melee-wii + parche YouGame"
if [ ! -d "$W/.git" ]; then
  git clone -q https://github.com/wize-logic/melee-wii "$W" || fail "clonar melee-wii"
fi
cd "$W" || fail "cd"
# El parche se vuelve a aplicar cuando cambia (su sha256 queda en .yougame-patch): checkout limpio de
# 1.1.1 solo en wii/ (los builds y orig/ se quedan: ninja recompila solo lo cambiado)
PSUM="$(sha256sum "$HERE/melee-wii-yougame.patch" | cut -d' ' -f1)"
if [ "$(cat .yougame-patch 2>/dev/null)" != "$PSUM" ]; then
  git checkout -q -f 7ec27bebc -- . 2>/dev/null || git checkout -q -f 7ec27bebc || fail "checkout 7ec27bebc"
  # (los archivos que el parche crea y que un parche anterior ya dejo: fuera)
  for f in $(grep '^+++ b/' "$HERE/melee-wii-yougame.patch" | cut -c7-); do
    git ls-files --error-unmatch -- "$f" >/dev/null 2>&1 || rm -f -- "$f"
  done
  git apply "$HERE/melee-wii-yougame.patch" || fail "aplicar el parche"
  echo "$PSUM" > .yougame-patch
  echo "parche aplicado ($PSUM)"
fi
[ -f wii/src/slippi/so_yg.c ] || fail "el parche no quedo aplicado"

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
