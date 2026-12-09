#!/bin/bash
# Libera espacio dentro de WSL Ubuntu sin romper la compilacion (BUILD.bat sigue funcionando):
# se queda /opt/devkitpro-libogc-3.1.0 (el que usa el build; /opt/devkitpro queda como enlace a el) y /root/melee-wii (sus objetos: recompilar es lento).
echo "== antes"; df -h / | tail -1
du -sh /opt/* /root/* /var/cache/apt /var/log 2>/dev/null | sort -h | tail -12
# /opt/devkitpro (la imagen) y /opt/devkitpro-libogc-3.1.0 (su copia con libogc 3.1.0) son casi iguales:
# la primera pasa a ser un enlace a la segunda (el build ya configurado sigue encontrando sus compiladores)
if [ -d /opt/devkitpro ] && [ ! -L /opt/devkitpro ] && [ -x /opt/devkitpro-libogc-3.1.0/devkitPPC/bin/powerpc-eabi-gcc ]; then
  rm -rf /opt/devkitpro && ln -s /opt/devkitpro-libogc-3.1.0 /opt/devkitpro
fi
rm -rf /opt/.dkp-img /opt/tmp* /root/libogc /root/zlib   # restos de la descarga y fuentes ya compiladas
apt-get clean
journalctl --vacuum-size=20M >/dev/null 2>&1 || true
rm -rf /tmp/* /root/.cache 2>/dev/null
( cd /root/melee-wii 2>/dev/null && git gc -q --prune=now 2>/dev/null ) || true
fstrim -av 2>/dev/null || true
echo "== despues"; df -h / | tail -1
