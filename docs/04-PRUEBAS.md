# Informe de pruebas

Versión 1.0.0, compilada en GitHub Actions el 26 de diciembre de 2026 (ejecución 52004875595). Cada número sale de una prueba hecha. Lo que no se probó está al final.

## Resumen

| Qué | Resultado |
|---|---|
| Compilación VST3 x64 con MSVC | correcta |
| pluginval, nivel 10 (el más estricto) | aprobado |
| Validador de VST3 de Steinberg (SDK 3.8.0) | 47 de 47 |
| Pruebas propias | 119 de 119 |
| FL Studio 26.2: escaneo, uso, grabación, clip, READ, guardar y abrir | comprobado |
| Cubase 15 | solo el escaneo; el programa se cierra solo en el PC de pruebas |
| 12 voces reales | más parejas en los cuatro modos, con una excepción que se detalla |

## Voces reales y comparación con Waves Vocal Rider

**Material.** 12 tomas de CRAY LDR de unos 40 segundos: voz principal, dobles agudos y graves, rap, drill y melódico. Se midieron copias en su PC. Las voces no se subieron a ningún sitio.

**Medida.** Sonoridad momentánea BS.1770: distancia entre los tramos flojos y los fuertes (p90 − p10) y desviación típica, en dB. Menos es más parejo. El modelo del plugin no interviene en esta medida.

**Waves Vocal Rider Mono 17.1**, con rango de ±9 dB, igual que el nuestro. Para cada toma se probaron 17 valores de Target y se usó el mejor. Se midió con Attack lento y con Attack rápido.

| Media de 12 tomas | p90 − p10 | Desviación | Variación que queda |
|---|---|---|---|
| Sin procesar | 7,98 | 3,64 | 100 % |
| Waves, lento | 7,06 | 3,33 | 88 % |
| Waves, rápido | 7,08 | 3,25 | 89 % |
| PERCEPTUAL en vivo | 6,22 | 3,15 | 78 % |
| ULTRA RIDER en vivo | 5,46 | 2,93 | 68 % |
| PERCEPTUAL con ANALYZE | 5,50 | 2,80 | 69 % |
| ULTRA RIDER con ANALYZE | 4,55 | 2,42 | 57 % |

Lo que hay que saber para leer la tabla:

- **No es una comparación entre iguales.** Waves trabaja sin latencia. Nuestro plugin escucha 120 ms por adelantado y, con ANALYZE, conoce la toma entera. De ahí viene gran parte de la ventaja.
- **Más parejo no significa siempre mejor.** Es una medida de regularidad, no de gusto. Eso se decide escuchando: la entrega lleva una carpeta `Escucha_AB` con tres tomas en cinco versiones, igualadas en volumen (no está en el repositorio: son voces privadas).
- **Hay una toma donde Waves gana al modo en vivo:** los coros graves (toma 7). Waves la deja en 9,23 y PERCEPTUAL en vivo en 9,53, sin mejora en la desviación (4,41 frente a 4,39). Con ANALYZE baja a 8,29.
- **ULTRA RIDER sube más los huecos.** Entre frases, la ganancia llega a quedar 8,8 dB por encima de la de la voz, de media. En PERCEPTUAL con ANALYZE son 5,3 dB, y en Waves 5,0 a 5,2.

<details><summary>Resultado de cada toma (p90 − p10 / desviación, en dB)</summary>

| Toma | Sin procesar | Waves lento | Waves rápido | PERC vivo | ULTRA vivo | PERC ANALYZE | ULTRA ANALYZE |
|---|---|---|---|---|---|---|---|
| 1 | 6,86/3,45 | 6,85/3,42 | 6,87/3,38 | 6,22/3,25 | 5,76/3,05 | 5,99/3,06 | 5,14/2,76 |
| 2 | 8,88/3,68 | 7,76/3,40 | 7,78/3,34 | 6,13/2,84 | 4,90/2,45 | 5,15/2,64 | 4,14/2,13 |
| 3 | 6,17/2,57 | 4,96/2,19 | 5,15/2,17 | 4,42/2,06 | 3,84/1,93 | 4,23/1,83 | 3,55/1,55 |
| 4 | 6,03/2,63 | 4,91/2,25 | 4,89/2,24 | 4,05/2,14 | 3,61/2,01 | 3,82/1,93 | 3,21/1,77 |
| 5 | 8,56/3,87 | 7,17/3,67 | 7,39/3,65 | 6,21/3,37 | 5,64/3,18 | 5,62/3,20 | 4,79/2,84 |
| 6 | 5,83/2,90 | 5,31/2,65 | 5,36/2,66 | 4,75/2,50 | 4,06/2,33 | 4,42/2,22 | 3,66/1,83 |
| 7 | 10,25/4,39 | 9,29/4,29 | 9,23/4,22 | 9,53/4,41 | 9,39/4,32 | 8,29/3,93 | 7,21/3,62 |
| 8 | 11,15/4,59 | 10,14/4,39 | 10,13/4,14 | 9,22/4,29 | 7,98/3,92 | 7,52/3,66 | 6,19/3,24 |
| 9 | 7,38/3,96 | 6,28/3,28 | 6,57/3,16 | 5,17/2,75 | 4,79/2,51 | 4,61/2,52 | 4,13/2,19 |
| 10 | 7,93/4,34 | 7,42/3,95 | 7,20/3,66 | 6,38/3,71 | 5,00/3,56 | 5,04/2,80 | 3,59/2,57 |
| 11 | 8,69/3,97 | 7,16/3,34 | 7,11/3,28 | 6,13/3,47 | 4,88/3,15 | 5,57/3,09 | 4,07/2,18 |
| 12 | 8,00/3,37 | 7,53/3,16 | 7,35/3,09 | 6,43/3,01 | 5,68/2,80 | 5,79/2,72 | 4,95/2,37 |

</details>

### Bombeo, distorsión y picos

| | Movimiento de la ganancia entre 3 y 10 Hz | Señal que no es «entrada × ganancia» | Pico más alto |
|---|---|---|---|
| Waves lento / rápido | 0,15 / 0,22 dB | −51 / −43 dB | −5,7 / −4,2 dBFS |
| PERCEPTUAL en vivo / ANALYZE | 0,14 / 0,02 dB | −66 / −74 dB | +2,2 / −3,5 dBFS |
| ULTRA en vivo / ANALYZE | 0,28 / 0,07 dB | −62 / −65 dB | −0,6 / −3,2 dBFS |

- El bombeo se oye como un movimiento rápido y repetido de la ganancia. ULTRA RIDER en vivo es el modo que más se mueve, algo más que Waves rápido.
- La segunda columna incluye lo que la propia medida no puede seguir. Con una voz fija, el residuo de nuestro plugin es de −99,3 dB.
- El pico de +2,2 dBFS ocurre dentro del DAW, en coma flotante. No recorta, pero confirma que **el plugin no sustituye a un limitador**.

## FL Studio 26.2.0.5858

Probado en Windows 10 a 48 kHz con una voz real, manejando FL como lo haría una persona.

| Prueba | Resultado |
|---|---|
| Escaneo | aparece en Efectos / VST3 |
| Parámetros | los 12, con nombre y unidades. LOOKAHEAD y AUTOMATION salen sin nombre porque no se pueden automatizar |
| Latencia | FL recibe 5760 muestras (120 ms) y la compensa |
| Mandos, modos, presets, A/B, BYPASS y tamaño de ventana | responden, y FL recibe cada valor |
| ANALYZE | 37 segundos analizados. TARGET queda en −27,9 dB; el laboratorio da −28,1 |
| WRITE con grabación activada | **FL graba 872 valores de Rider Gain en 37,8 s**, uno cada 40 ms |
| Lo grabado frente a la curva del motor | error medio de 0,15 dB |
| Al parar | el plugin pasa solo a READ y FL coloca el patrón en la Playlist |
| Convertir en Automation Clip | el clip existe en la Playlist, con sus puntos editables |
| READ | el clip mueve la ganancia |
| Exportar a WAV | termina bien. **La ganancia medida en ese audio sigue la curva del motor con 0,09 dB de dispersión**, unos 15 ms adelantada |
| Guardar, cerrar y abrir | vuelven los ajustes, el análisis, el modo y el clip |
| Cinco instancias en serie | funcionan a la vez; FL marca un 6 % de CPU |

Dos cosas que hace FL y conviene conocer:

- **El primer punto del clip queda en −12 dB.** Lo añade FL al convertir los eventos, justo en el inicio, y dura unos 30 ms. No se oye si la grabación arranca antes que la voz.
- Un intento de exportar con FL desde la línea de comandos no terminó en 100 segundos y se canceló. Desde la ventana de FL, el mismo proyecto se exportó en menos de 8 segundos. No se investigó la causa.

## Cubase 15

Cubase escanea el plugin y lo registra. **No se pudo ir más allá:** el Cubase 15.0.10 de este PC se cierra solo unos 30 segundos después de arrancar, con código 0x67. Se repitió sin el plugin instalado y pasó lo mismo. Hay además un volcado del 10 de diciembre, anterior al plugin, con un fallo dentro de `Cubase15.exe`.

Quedan sin probar en Cubase la inserción, la escritura con W, la lectura con R y guardar y abrir un proyecto.

## Pruebas automáticas

Se ejecutan en cada compilación. Si una falla, la compilación sale en rojo.

**Transparencia.** En BYPASS la salida es la entrada retrasada, **bit a bit**, a 44,1, 48, 96 y 192 kHz y con tres valores de LOOKAHEAD. Con SENSITIVITY al 0 %, también.

**Buffer y frecuencia.** La salida es idéntica con buffers de 1 a 4096 muestras y de tamaño aleatorio. Funciona a ocho frecuencias, de 22,05 a 192 kHz.

**Reacción a la voz**

| Situación | Resultado |
|---|---|
| Sibilante 7 dB más fuerte que la vocal | mueve la ganancia 0,11 dB |
| Plosiva 10 dB más fuerte | 0,30 dB |
| Nota de 20 segundos | varía 0,01 dB |
| Final de palabra que cae 24 dB, PERCEPTUAL | sube 4,6 dB en vivo y 4,0 con ANALYZE |
| El mismo final, ULTRA RIDER | sube 7,5 dB |
| Silencio | la ganancia vuelve a 0 dB |
| Fuga 34 dB por debajo de la voz | sube 0,3 dB como máximo |
| Fuga justo antes de la primera palabra, ULTRA con ANALYZE | sube 3,3 dB: el fader ya va de camino |

**Doce voces sintéticas** (hablada, cantada, rap rápido, reggaetón, trap, grave, aguda, suave, agresiva, frases muy desiguales, respiraciones y plosivas). Las 48 combinaciones de voz y modo terminan más parejas. La desviación media pasa de 4,22 dB a 3,45 (PERCEPTUAL en vivo), 3,37 (ULTRA en vivo), 2,80 (PERCEPTUAL con ANALYZE) y 2,76 (ULTRA con ANALYZE). Estas voces comprueban el código; las reales son las que miden la calidad.

**Automatización con un host simulado.** READ repite lo que hizo WRITE con 0,06 dB de error usando ANALYZE y 0,31 dB en vivo. En vivo, el mayor error puntual fue de 1,8 dB.

**Solidez.** Cero reservas de memoria en el hilo de audio en 2000 bloques. Cuatro instancias en paralelo. La ventana se abre y se cierra 25 veces. Los estados dañados se rechazan sin romper nada.

**CPU**, en un núcleo de la máquina de GitHub, en estéreo:

| | 48 kHz | 96 kHz | 192 kHz |
|---|---|---|---|
| Carga media | 0,95 % | 1,2 % | 1,4 % |

**Interfaz.** Ningún texto cortado en 30 dibujos, a 720, 1200 y 2400 píxeles de ancho.

## Lo que no se probó

- **La escucha.** Quien hizo estas pruebas mide, pero no oye. El juicio de naturalidad es de CRAY LDR, con `Escucha_AB`.
- **La comparación con automatización hecha a mano.** Hace falta una curva escrita por una persona sobre la misma toma.
- **Un proyecto real de Cubase**, por lo explicado arriba.
- **Cambiar buffer y frecuencia dentro de FL.** Se probó en el laboratorio, no cambiando el controlador de audio del PC.
- Otros DAW, otras versiones de FL Studio y Windows 11.

## Cómo repetirlas

`CrayRiderLab.exe test` ejecuta las pruebas automáticas. `CrayRiderLab.exe render carpeta salida` procesa voces propias. El detalle está en [Instalar y compilar](03-INSTALAR-Y-COMPILAR.md).
