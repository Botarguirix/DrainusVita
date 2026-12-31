# DRAINUS PSVITA

**`ULTRA IA VIBECODED!`** · [Español](#español) · [English](#english)

![Mapa de controles de PS Vita / PS Vita control map](docs/controls.png)

## Español

Port de aficionados de *DRAINUS* para PS Vita. Usa un motor propio (no es un emulador) y la lógica del juego traducida a partir de **tu copia legal** de Steam.

**En desarrollo, todavía sin release** · Title ID `DRNS00001`

> **Todavía no se puede instalar desde aquí.** No hay VPK ni convertidor publicados, y el código aún no está subido. Este repositorio tiene de momento las imágenes del port y esta presentación.

### Estado (30-12-2026)

Probado en PS Vita con un piloto automático invencible, no con una partida completa a mano. El port pide solo 444/222 MHz.

- Las siete fases se han recorrido por tramos en la consola sin cierres (medidas a 333/111 MHz); el juego guarda.
- La mayor parte va a 60 pasos por segundo. A 444/222, en unos 8 minutos por fase: la fase 5 baja de 50 imágenes por segundo en 7 segundos sueltos; la fase 3, en 66, con un tramo de unos 30 segundos en el que el juego va algo lento (unas 29 imágenes por segundo, 87 % de la velocidad).
- El sonido usa más tiempo del que nos marcamos (1,5-1,7 ms) y no está revisado a fondo de oído.
- **Sin comprobar:** una partida de principio a fin con sus finales, 60 minutos seguidos y suspender y reanudar.
- **Falta:** el modo Déjà vu, el jefe de la fase 2 y el convertidor.

### 🤖 Proyecto 100 % "vibecoded"

Todo (código, herramientas, pruebas y documentación) lo escribe una IA. El usuario dirige el proyecto, prueba en la consola y da su opinión. Puede haber errores que nadie ha revisado a mano.

| Modelo de IA | Uso |
|---|---|
| **Claude Opus 5.6** y **Claude Sonnet 5.6** (Anthropic), con Claude Code | Diseño, código, pruebas y documentación |

### ⚠️ Aviso legal

- **Este proyecto NO apoya, promueve ni facilita la piratería.** Hará falta tu propia copia comprada en Steam. No pidas ni compartas archivos del juego.
- Aquí no hay código, datos, música ni textos del juego. Las imágenes (icono, LiveArea y pantalla de carga) usan arte de DRAINUS, que es de sus autores (Team Ladybug y WSS playground).
- El VPK llevará lógica traducida del juego, así que no se publicará: cada persona generará el suyo en su PC, solo para sí.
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

### Créditos

*DRAINUS* es de Team Ladybug y WSS playground. El port usa [VitaSDK](https://vitasdk.org) y [vitaGL](https://github.com/Rinnegatamante/vitaGL).

## English

Fan port of *DRAINUS* for PS Vita. It runs on a custom engine (not an emulator) with the game logic translated from **your own legal Steam copy**.

**Work in progress, no release yet** · Title ID `DRNS00001`

> **You cannot install it from here yet.** There is no VPK or converter, and the source code has not been uploaded. For now this repository holds the port's artwork and this page.

### Status (30 Dec 2026)

Tested on a PS Vita with an invincible auto-pilot, not with a full hand-played run. The port sets 444/222 MHz by itself.

- Sections of all seven stages ran on the console without crashes (measured at 333/111 MHz); saving works.
- It mostly runs at 60 steps per second. At 444/222, over about 8 minutes per stage: stage 5 drops below 50 fps in 7 scattered seconds; stage 3 in 66, including a stretch of about 30 seconds where the game runs slightly slow (about 29 fps, 87 % speed).
- Audio mixing costs more than our target (1.5-1.7 ms) and has not been carefully checked by ear.
- **Not verified:** a full run with its endings, 60 minutes in a row, suspend and resume.
- **Missing:** Déjà vu mode, the stage 2 boss, and the converter.

### 🤖 100 % "vibecoded"

Everything (code, tools, tests and docs) is written by an AI: **Claude Opus 5.6** and **Claude Sonnet 5.6** (Anthropic) with Claude Code. The user directs the project and tests on the console. There may be bugs nobody has reviewed by hand.

### ⚠️ Legal notice

- **This project does NOT support, promote or facilitate piracy.** You will need your own copy bought on Steam. Do not ask for or share game files.
- There is no game code, data, music or text here. The images (icon, LiveArea and loading screen) use DRAINUS artwork, which belongs to its authors (Team Ladybug and WSS playground).
- The VPK will contain translated game logic, so it will not be published: each person will build their own on their PC, for personal use only.
- Non-profit fan project, not affiliated with the authors, Steam or Sony.

### Required Steam version

App ID 1975360, version 1.0.6.1, build 10363188. File sizes and SHA-256 are in the [Spanish table](#versión-de-steam-necesaria).

### Controls

D-pad or left stick: move · □: shot and missile · ✕: absorb (hold), release to strike / confirm · ○: super bomb / cancel · L: change speed · R: move slowly · START: pause and upgrades · △ while paused: achievements · SELECT + L + R: MODS menu.
