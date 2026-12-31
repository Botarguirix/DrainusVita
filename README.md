# DRAINUS PSVITA

**`ULTRA IA VIBECODED!`** · [Español](#español) · [English](#english)

![Mapa de controles de PS Vita / PS Vita control map](docs/controls.png)

## Español

Port de aficionados de *DRAINUS* para PS Vita. Usa un motor propio (no es un emulador) y la lógica del juego traducida a partir de **tu copia legal** de Steam.

**Versión 0.2.0-alpha** · Title ID `DRNS00001` · En desarrollo

**No hay VPK para descargar:** el VPK lleva lógica traducida del juego, así que cada persona fabrica el suyo en su PC, desde su copia, con el convertidor de este repositorio.

### Requisitos

**En el PC (Windows):**
- Tu copia de Steam de DRAINUS (versión de la tabla de abajo).
- [Python 3](https://www.python.org) (con [Pillow](https://pypi.org/project/pillow/) si quieres los iconos de los logros).
- [MSYS2](https://www.msys2.org) en `C:\msys64`, con `pacman -S mingw-w64-ucrt-x86_64-{gcc,binutils,cmake,ninja,zlib,bzip2}`.
- [VitaSDK](https://vitasdk.org) (variable `VITASDK`) con vitaGL, vitaShaRK, SceShaccCgExt, mathneon, libtaihen, libvorbis, libogg, zlib y bzip2.
- Unos 3 GB libres.

**En la Vita:** HENkaku/Ensō, VitaShell y `libshacccg.suprx` en `ur0:data/`. Unos 500 MB libres. Se ha probado con un plugin de memoria ampliada (DMR) y CapUnlocker; sin ellos no se ha probado. El port sube solo los relojes a 444/222 MHz.

### Instalación

1. Descarga el zip de la [release](https://github.com/Botarguirix/DrainusVita/releases) (o clona el repositorio) en una ruta corta y sin espacios.
2. En esa carpeta, ejecuta (tarda alrededor de media hora; la carpeta del juego solo se lee):

```powershell
python tools/vpk_personal.py "C:\Program Files (x86)\Steam\steamapps\common\DRAINUS"
```

3. Instala con VitaShell `build/personal/datos.vpk` y después `build/personal/drainus.vpk`.
4. Abre **DRAINUS**. La primera vez coloca los datos en `ux0:data/drainus/`; después puedes borrar la app «DRAINUS datos».

**No compartas los dos VPK:** llevan datos y lógica de tu copia.

### Estado (30-12-2026)

Probado en PS Vita con un piloto automático invencible, no con una partida completa a mano. El port pide solo 444/222 MHz.

- Las siete fases se han recorrido por tramos en la consola sin cierres (medidas a 333/111 MHz); el juego guarda.
- La mayor parte va a 60 pasos por segundo. A 444/222, en unos 8 minutos por fase: la fase 5 baja de 50 imágenes por segundo en 7 segundos sueltos; la fase 3, en 66, con un tramo de unos 30 segundos en el que el juego va algo lento (unas 29 imágenes por segundo, 87 % de la velocidad).
- El sonido usa más tiempo del que nos marcamos (1,5-1,7 ms) y no está revisado a fondo de oído.
- **Sin comprobar:** una partida de principio a fin con sus finales, 60 minutos seguidos y suspender y reanudar.
- **Falta:** el modo Déjà vu y comprobar a mano el jefe de la fase 2.
- **El convertidor** se ha probado en un solo PC, desde una carpeta limpia: lo que genera se comporta igual que la versión de pruebas en las siete fases (comprobado en PC) y arranca en la Vita.

### 🤖 Proyecto 100 % "vibecoded"

Todo (código, herramientas, pruebas y documentación) lo escribe una IA. El usuario dirige el proyecto, prueba en la consola y da su opinión. Puede haber errores que nadie ha revisado a mano.

| Modelo de IA | Uso |
|---|---|
| **Claude Opus 5.6** y **Claude Sonnet 5.6** (Anthropic), con Claude Code | Diseño, código, pruebas y documentación |

### ⚠️ Aviso legal

- **Este proyecto NO apoya, promueve ni facilita la piratería.** Hace falta tu propia copia comprada en Steam. No pidas ni compartas archivos del juego.
- Aquí no hay datos, música ni código del juego: el motor es propio y tiene algunas rutinas reescritas a mano para ir más rápido. Las imágenes (icono, LiveArea y pantalla de carga) usan arte de DRAINUS, que es de sus autores (Team Ladybug y WSS playground).
- El VPK lleva lógica traducida del juego, así que no se publica: cada persona genera el suyo en su PC, solo para sí.
- Proyecto de fans sin ánimo de lucro, sin relación con los autores, Steam ni Sony.

### Versión de Steam necesaria

| Dato | Valor |
|---|---|
| App ID | 1975360 |
| Versión / build | 1.0.6.1 / 10363188 |
| `DRAINUS.exe` | 53.550.080 bytes |
| SHA-256 | `1c9874c745f6a4f7855e7a5937cd52fe679165f3a4cf831b46609f4d74d3c6c3` |
| `data.win` | 86.310.406 bytes |
| SHA-256 | `1a05a0d1ce66917fda1500b2aab617783d610c0e3e88cc0022d566a216d9c666` |

```powershell
Get-FileHash "C:\Program Files (x86)\Steam\steamapps\common\DRAINUS\DRAINUS.exe" -Algorithm SHA256
```

### Controles

| Acción | Botón |
|---|---|
| Mover | Cruceta o palanca izquierda |
| Disparo y misil | □ |
| Absorber (mantener) y contraatacar (soltar) / aceptar | ✕ |
| Superbomba / cancelar | ○ |
| Cambiar velocidad | L |
| Ir lento | R |
| Pausa y mejoras | START |
| Logros | △ en la pausa |
| Menú MODS (letra, logros, panel trasero) | SELECT + L + R |

### Documentación

[Hoja de ruta y medidas](docs/ROADMAP.md) · [Estudio de viabilidad](docs/VIABILIDAD.md)

### Créditos

*DRAINUS* es de Team Ladybug y WSS playground. El port usa [VitaSDK](https://vitasdk.org), [vitaGL](https://github.com/Rinnegatamante/vitaGL), vitaShaRK, libvorbis/libogg, zlib, bzip2 y stb (dominio público). Letras con licencia SIL OFL ([avisos](fuentes/LICENCIAS.md)). Código bajo licencia MIT, que no cubre las imágenes del juego.

## English

Fan port of *DRAINUS* for PS Vita. It runs on a custom engine (not an emulator) with the game logic translated from **your own legal Steam copy**.

**Version 0.2.0-alpha** · Title ID `DRNS00001` · Work in progress

**There is no VPK to download:** it would contain translated game logic, so each person builds their own on their PC, from their own copy, with the converter in this repository.

### Requirements and installation

On Windows you need your Steam copy, Python 3 (plus Pillow for the achievement icons), MSYS2 in `C:\msys64` (`ucrt64` gcc, binutils, cmake, ninja, zlib, bzip2) and VitaSDK with vitaGL, vitaShaRK, SceShaccCgExt, mathneon, libtaihen, libvorbis, libogg, zlib and bzip2. About 3 GB free.

1. Unzip the [release](https://github.com/Botarguirix/DrainusVita/releases) into a short path without spaces.
2. Run `python tools/vpk_personal.py "<your DRAINUS folder>"` (about half an hour; the game folder is only read).
3. Install `build/personal/datos.vpk`, then `build/personal/drainus.vpk`, with VitaShell. On first start the data moves to `ux0:data/drainus/`; you can then delete the "DRAINUS datos" app.

The console needs HENkaku/Ensō, VitaShell, `libshacccg.suprx` and about 500 MB free. Tested with an extended-memory plugin (DMR) and CapUnlocker only. Do not share the two VPKs.

### Status (30 Dec 2026)

Tested on a PS Vita with an invincible auto-pilot, not with a full hand-played run. The port sets 444/222 MHz by itself.

- Sections of all seven stages ran on the console without crashes (measured at 333/111 MHz); saving works.
- It mostly runs at 60 steps per second. At 444/222, over about 8 minutes per stage: stage 5 drops below 50 fps in 7 scattered seconds; stage 3 in 66, including a stretch of about 30 seconds where the game runs slightly slow (about 29 fps, 87 % speed).
- Audio mixing costs more than our target (1.5-1.7 ms) and has not been carefully checked by ear.
- **Not verified:** a full run with its endings, 60 minutes in a row, suspend and resume.
- **Missing:** Déjà vu mode and checking the stage 2 boss by hand.
- **The converter** has been tried on one PC, from a clean folder: its output behaves like the test build in all seven stages (checked on PC) and boots on the Vita.

### 🤖 100 % "vibecoded"

Everything (code, tools, tests and docs) is written by an AI: **Claude Opus 5.6** and **Claude Sonnet 5.6** (Anthropic) with Claude Code. The user directs the project and tests on the console. There may be bugs nobody has reviewed by hand.

### ⚠️ Legal notice

- **This project does NOT support, promote or facilitate piracy.** You need your own copy bought on Steam. Do not ask for or share game files.
- There is no game data, music or game code here: the engine is our own, with a few routines rewritten by hand for speed. The images (icon, LiveArea and loading screen) use DRAINUS artwork, which belongs to its authors (Team Ladybug and WSS playground).
- The VPK contains translated game logic, so it is not published: each person builds their own on their PC, for personal use only.
- Non-profit fan project, not affiliated with the authors, Steam or Sony.

### Required Steam version

App ID 1975360, version 1.0.6.1, build 10363188. File sizes and SHA-256 are in the [Spanish table](#versión-de-steam-necesaria).

### Controls

D-pad or left stick: move · □: shot and missile · ✕: absorb (hold), release to strike / confirm · ○: super bomb / cancel · L: change speed · R: move slowly · START: pause and upgrades · △ while paused: achievements · SELECT + L + R: MODS menu.
