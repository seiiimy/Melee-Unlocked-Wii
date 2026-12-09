# YouGame Online — pasos en tu PC

Rama `yougame-provider` (3 commits sobre melee-wii 1.1.1). Si aún no está en GitHub:
`git clone https://github.com/wize-logic/melee-wii && cd melee-wii && git checkout 7ec27bebc && git apply melee-wii-yougame.patch`.

## 1. Compilar (Windows: hazlo dentro de WSL Ubuntu, es lo más simple)

1. devkitPro con **libogc 3.1.0 exacto** (el que usa el port): devkitPPC, libogc, libfat, ppc-zlib.
   El preset espera `/opt/devkitpro-libogc-3.1.0`; si lo instalas en otro lado usa la línea de cmake de abajo.
2. CMake 3.25+, Ninja, Python 3.9+.
3. Tu `main.dol`: en Dolphin, Propiedades del ISO > Sistema de archivos > clic derecho en `Disc - GALE01` >
   *Extract System Data* a `orig/GALE01` (solo hace falta `main.dol`).
4. Compilar (en un i3-7100U la primera vez tarda; después solo recompila lo cambiado):
   ```sh
   python configure.py && ninja            # el build "matching" del juego
   cmake --preset wii && cmake --build --preset wii
   # o: cmake -S . -B build/wii -G Ninja -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Wii.cmake && ninja -C build/wii
   python3 wii/tools/make_release.py --iso TuMelee.iso   # build/release/melee-wii-v1.1.1.zip
   ```
5. Avísame cualquier error de compilación: aquí solo pude revisar la sintaxis contra los headers de libogc.

## 2. Pruebas sin Wii (opcional, WSL)

`sudo apt install gcc-powerpc-linux-gnu qemu-user` y luego, desde la raíz:
`MU=../melee-unlocked sh wii/tests/host/yg_run.sh` → debe terminar con `yg e2e: ok`, `relay: ok`, `reconnect: ok`.
(Usa el servidor falso de Melee Unlocked: no es el YouGame real.)

## 2b. Compilar con los scripts (Windows)

Copia `wii/tools/pc-build/*` y `melee-wii-yougame.patch` (`git diff 7ec27bebc` de este repo) a
`Documentos\melee\yougame\` y haz doble clic en `BUILD.bat`. devkitPPC sale de la imagen oficial
`devkitpro/devkitppc` de Docker Hub (`pull_dkp.py`, sin Docker); libogc 3.1.0 se compila con `catnip`.
Cuando el parche cambia, `build.sh` lo vuelve a aplicar solo. Resultado en `yougame\out\`.

## 3. En la Wii

1. Copia el zip a la SD como siempre. Launcher > Settings: **Diagnostics** activado.
2. Mientras YouGame no habilite la build de Wii, la búsqueda dirá
   *"YouGame doesn't recognise this copy (melee-wii)"*: es el bloqueo esperado (ver lista de notificaciones).
3. Para probar en staging cuando YouGame lo permita, en `/apps/melee/slippi/config.ini`:
   `yougame_site=https://staging.yougame.co`
4. **YouGame Online** > Online Play > Unranked. La primera vez sale un código en el cuadro de error:
   ábrelo en el celular, apruébalo y vuelve a buscar.
5. En el lanzador hay una sola entrada, **Online Play** (YouGame + Slippi juntos). **Z en Online Play** cambia entre YouGame y Slippi (como en Melee Unlocked): la línea de abajo dice
   cuál se usa ("YouGame Online   Z: Slippi"). Sin `user.json` no pasa a Slippi; durante una partida, no cambia.
   La elección queda guardada para la próxima vez.
6. Pruebas: Wii (Wi-Fi) ↔ PC con Melee Unlocked; Wii (cable LAN) ↔ PC; Wii ↔ Wii. 3 partidas cada una.

## 4. Medir

Saca de la SD `apps/melee/logs/` y corre:
`python3 wii/tools/yg_report.py --log apps/melee/logs/log.txt apps/melee/logs/diag/game-*.bin`
→ FPS, ping (mediana/p95), jitter, huecos de paquetes, esperas, rollbacks, transporte (directo o relay),
reconexiones y desyncs. Mándame esa salida y el log.

## Qué es cada archivo nuevo

| | |
|---|---|
| `wii/src/slippi/so_yg_msg.c` | mensajes de YouGame/Melee Unlocked (probados en big-endian) |
| `wii/src/slippi/so_ygws.c` | hilo de sesión: código de inicio de sesión, ticket, cola, sala, relay, reconexión |
| `wii/src/slippi/so_yg.c` | STUN, punch UDP, relay → resultado para el netplay de Slippi (sin cambios) |
| `wii/tests/host/yg_*` | pruebas en PC; `yg_fixture.py` es un servidor de prueba, nunca el real |
| `wii/tools/yg_report.py` | métricas de una partida real |
