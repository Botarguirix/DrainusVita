# DRAINUS PS Vita — Roadmap

✅ visto en la Vita · 🖥️ solo en PC (Vita3K incluido) · ⬜ pendiente. ⚠️ = estimación.
Cifras y riesgos: [VIABILIDAD.md](VIABILIDAD.md).

**Ahora:** H5. Falta que el usuario lo juegue a 500/222. Estado al detalle: [CHECKPOINT.md](CHECKPOINT.md).

## Hitos
| # | Hito | Terminado cuando | Estado |
|---|---|---|---|
| H0 | Viabilidad | Informe entregado | 🖥️ |
| H0b | Ruta aprobada | El usuario da el visto bueno | aprobada (28-12-2026) |
| H1 | **Prueba decisiva en PC** | Toda la lógica traducida, el juego llega al título y la nave se mueve y dispara en la primera fase | 🖥️ 28-12-2026 |
| H2 | Arranca en Vita3K propio | Título y primera fase, con sonido | 🖥️ 29-12-2026 |
| H3 | Toma de contacto en la Vita | Primera fase medida: fps, RAM, VRAM, sonido y núcleos | ✅ 29-12-2026 |
| H4 | Juego al 100 % en Vita3K | Todas las fases, jefes, mejoras, guardado, finales y menús | 🖥️ en PC, las 7 fases y los créditos; falta una partida seguida y el jefe de `stage02` |
| H5 | 60 fps en la Vita | Todas las fases y jefes medidos | en curso: a 333 MHz, 60 salvo en los picos; sin medir a 500/222 |
| H6 | Partida completa en la Vita | De principio a fin y 60 minutos seguidos sin cierres | ⬜ |
| H7 | Publicación | Código y convertidor, probado en una copia limpia | ⬜ |

H3 va antes que H4 solo para medir pronto la velocidad real, que Vita3K no enseña. El juego se completa en Vita3K antes de afinarlo en la consola.

## Controles
| Acción | Vita |
|---|---|
| Mover | Cruceta y palanca izquierda |
| Disparo y misil | □ |
| Absorber: mantener; soltar para contraatacar. Aceptar | ✕ |
| Superbomba. Cancelar | ○ |
| Cambiar velocidad | L |
| Ir lento | R |
| Pausa y mejoras | START |
| Menú MODS | SELECT + L + R |

- Panel trasero: absorber, opcional y apagado de serie. Delantero y giro: nada, para no tapar balas ni perder precisión.
- Fuera de los menús: resolución, vsync, ventana, teclado y vibración. Avisos con los botones de la Vita.

## Builds
| Fecha | VPK (SHA-256) | RAM pico | VRAM pico | Sonido | fps | Núcleos 0/1/2/3 | Relojes | Estado |
|---|---|---|---|---|---|---|---|---|
| 29-12-2026 | `vsvita.vpk` 3c5250ec358b… | 251 MB medidos antes; montón hasta 97 MB | 117 MB reservados, 94 en láminas | 1,8-2,1 ms | 60; en picos los pasos bajan a 49-58 y la imagen a 24-30 (fases 1, 2, 3, 4 y 5) | 86/11/3/20 % (medido antes) | CPU 333 / GPU 111 | ✅ arranca; medido con la de pruebas del mismo código |
| 29-12-2026 | `vsvita.vpk` 4648efc031a3… (logros en el título y láminas pequeñas en memoria) | sin medir | sin medir | sin medir | sin medir en la Vita | sin medir | — | 🖥️ PC y Vita3K; instalada en la .79 |
| 29-12-2026 | `vsvita.vpk` 0cc7d2dfa834… (guardado sin espera) | montón 89 MB | vitaGL casi lleno (VRAM libre ~0, RAM 9 MB, phycont 26 MB) | 1,7-2,1 ms | 60 salvo tramos a 30 (sobre todo fases 3 y 5) | sin medir | CPU 333 / GPU 111 | ✅ 7 fases con piloto automático sin cierres (.79) |

VRAM y sonido no cumplen la meta (112 MB y 1 ms). El sonido va en su propio núcleo.

## Recortes hechos (desactivables)
| Recorte | Por qué | Cómo se desactiva |
|---|---|---|
