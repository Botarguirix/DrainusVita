# Viabilidad: DRAINUS en PS Vita

28-12-2026. Solo análisis de archivos: no se ha ejecutado el juego ni escrito código del port.
📏 medido en los archivos · ⚠️ estimación.

## Copia
| Dato | Valor |
|---|---|
| Steam | App ID 1975360 · depot 1975361 · manifiesto 1657526161716085978 · build 10363188 · 208.005.439 bytes |
| Versión del ejecutable | 1.0.6.1 |
| `DRAINUS.exe` SHA-256 | `1C9874C745F6A4F7855E7A5937CD52FE679165F3A4CF831B46609F4D74D3C6C3` |
| `data.win` SHA-256 | `1a05a0d1ce66917fda1500b2aab617783d610c0e3e88cc0022d566a216d9c666` |
| `steam_api64.dll` SHA-256 | `1DB3FD414039D3E5815A5721925DD2E0A3A9F2549603C6CAB7C49B84966A1AF3` |

Sin señales de piratería: registro de instalación de Steam completo, los dos `steam_api*.dll` con firma válida de Valve y ningún archivo típico de crack. No se ha comparado archivo por archivo con los servidores de Steam.

## El juego por dentro 📏
| Pieza | Valor |
|---|---|
| Motor | GameMaker 2 (2.3 o posterior), YYC de 64 bits, sin bytecode; Direct3D 11 |
| Lógica | 2050 funciones con nombre, 15,0 MiB de x86-64. De ellas, 2,8 MiB son dos demos grabadas |
| Instrucciones (sin esas demos) | ~2,8 millones (cuenta aproximada: incluye algo de relleno) |
| Funciones de GameMaker que usa | 172 |
| Rutinas internas del motor a las que llama | hasta 837 destinos; 547 con 5 usos o más |
| Objetos / sprites / salas / sonidos | 431 / 990 / 14 (7 niveles) / 325 |
| Shaders | 12, sencillos por el nombre (grises, sepia, destello, invertir, ondulación) |
| Imagen y ritmo | 640×360, 60 pasos por segundo |
| Texturas | 322 páginas: 856 MiB sin comprimir, 214 en DXT5, **126 MiB** contando solo la parte con dibujo |
| Efectos de sonido | 325 WAV mono de 44,1 kHz: 42 MiB |
| Música | 17 OGG, 63 MiB, se lee de la tarjeta |
| Idiomas | 13 archivos de texto, español incluido |

## Encaje en la Vita
| Recurso | Previsión ⚠️ | Límite |
|---|---|---|
| Programa traducido | 35-60 MiB (Luna Nights: 33 MiB con ~2/3 de instrucciones) | dentro de la RAM |
| RAM pico | 180-240 MiB | 381 MiB con DMR |
| VRAM pico | ~57 MiB de dibujos en el nivel más cargado, recortando huecos; 70-85 con pantallas intermedias | 112 MiB |
| Sonido | por debajo de 1 ms, en otro núcleo; por medir | 1 ms |
| Lógica | 5-12 ms | 16,7 ms por fotograma |
| Dibujo | 4-9 ms | repartido con otro núcleo |

Los tiempos salen de Luna Nights, medido en Vita a 444/222: 3-9 ms de lógica y 3-6 de dibujo en la mayoría de puntos. DRAINUS puede pedir más.

**Lo más justo es el procesador**, no la gráfica ni la memoria. A vigilar: jefes con muchas balas, el acorazado de `stage03` (`stage03_senkan`), `scroll_Step`, `player_Step` y `NSenemy_0_027_Step`.

## Caminos
| Camino | A favor | En contra |
|---|---|---|
| **A. Motor de Luna Nights + traductor de 64 bits** (recomendado) | Mismo tipo de motor, tamaño de imagen y ritmo; ya va a 60 en la Vita en casi todo el recorrido; licencia MIT propia; atajos y pruebas ya hechos | El puente entre lógica y motor es de 32 bits: hay que rehacerlo para el formato de 64 |
| B. Traducir el ejecutable entero (como Environmental Station Alpha) | No hay que imitar el motor | 36 MiB de x86 en vez de 15, imitar Direct3D 11 y Windows; procesador mucho más justo |
| C. Motor de Fading Afternoon | Más moderno, carga de imágenes por trozos | Hecho para bytecode, que este juego no trae. Se aprovecha su carga por trozos |

## Dibujo
| Opción | Decisión |
|---|---|
| **vitaGL** | Elegida: es la del motor A, probada a 60 fps en la Vita. Los 12 shaders se pasan a mano |
| sceGxm directo | Reserva: solo si las medidas dicen que vitaGL es lo que impide los 60 |
| vkvita | No: el juego no usa Vulkan, es experimental y GPL-3.0 |

Se dibuja a 640×360 (44 % de los píxeles de la pantalla) y se amplía 1,5 veces a 960×540, con 2 líneas negras arriba y abajo. Como 1,5 no es exacto, se usará un ampliado nítido.

## Riesgos
1. **Formato interno de 64 bits de esta versión de GameMaker.** Es lo que decide el proyecto; se resuelve primero, en PC.
2. Picos de procesador con muchas balas.
3. El traductor de 64 bits se ha usado con otro tipo de juego, no con GameMaker YYC.
4. Vita3K no enseña ciertos fallos ni la velocidad real.

## Qué se podrá publicar
- Sí: el código del port, el traductor y un convertidor con el que cada persona genera su VPK desde su copia de Steam.
- No: un VPK listo para jugar, porque llevaría la lógica del juego traducida. Tampoco datos, música ni textos.
- Los datos los prepara la propia Vita; la lógica necesita un PC.
- vitaGL es LGPL/GPL: hay que respetar su licencia al repartir binarios.
