# CRAY LDR Vocal Rider: informe técnico y arquitectura

Qué se investigó, qué se comprobó de verdad y qué se decidió con ello. Lo que no se pudo comprobar está dicho en su sitio.

## 1. El punto crítico: escribir automatización en FL Studio

Antes de diseñar nada se hizo una prueba de concepto: un plugin mínimo (`PoC/AutomationProbe`) con tres parámetros que recorren la misma rampa, cada uno enviado al host de una forma distinta. Se compiló en GitHub Actions y se probó en **FL Studio 26.2.0.5858** con Windows 10.

| Vía | Cómo se envía | Eventos grabados en 14 s |
|---|---|---|
| Interfaz, con gesto | `beginEdit / performEdit / endEdit` desde el hilo de mensajes | **338** |
| Interfaz, sin gesto | solo `performEdit` desde el hilo de mensajes | **338** |
| Audio | `outputParameterChanges` dentro del callback de audio | **0** |

Lo medido en esa sesión:

- FL guarda un punto cada **40 ms** aproximadamente (hueco máximo, 58 ms).
- El punto queda unos **13 ms antes** de la posición real (entre 9 y 18 ms).
- Al reproducir, FL devuelve unos **24 valores por segundo**, con un retraso mediano de 4,5 ms.
- FL graba **eventos dentro del patrón**, no un Automation Clip. El manual de Image-Line lo dice igual.
- El Automation Clip se crea después, desde el Event Editor: *Editar > Convertir en clip de automatización*. Se hizo, el clip apareció en la Playlist y se comprobó que **mueve el parámetro del plugin** al reproducir.
- `isRecording` vale 0 aunque FL esté grabando. **El plugin no puede saber si FL graba.**
- El filtro de grabación de FL tenía *Automatización* desactivada. Si está así, no se graba nada.

### Consecuencias en el diseño

1. La ganancia se envía desde un temporizador de 100 Hz en el hilo de mensajes, dentro de un único gesto. El hilo de audio solo publica un número en una variable atómica.
2. El modo WRITE lo activa la persona. El plugin no finge detectar la grabación.
3. La interfaz nunca dice "Automation Clip creado". Dice cuántos valores ha enviado al host, que es lo que sabe.
4. En READ, si el host no mueve el parámetro durante 4 segundos de reproducción, aparece un aviso.
5. READ une los puntos con rectas de 40 ms, para que 24 valores por segundo no suenen a escalones.

## 2. Marco y licencias

- **JUCE 9.0.7** con el SDK de VST3 3.8 incluido, C++17, CMake y MSVC x64, enlazado estático.
- El SDK de VST3 tiene licencia MIT desde la versión 3.8.
- **JUCE no es gratuito para vender un producto cerrado en cualquier caso.** Es AGPLv3 o comercial. El plan Starter es gratuito hasta 20.000 USD de ingresos en 12 meses; por encima hacen falta los planes Indie o Pro. Conviene leer las condiciones vigentes en juce.com antes de vender.

## 3. Percepción: qué mide el plugin

Un medidor RMS trata igual una "s" que una vocal, y un grave fuerte que un medio presente. Por eso el nivel se calcula así, cada 5 ms:

1. Espectro de unos 21 ms (1024 puntos a 48 kHz). A partir de 88,2 kHz se analiza una copia filtrada a la mitad o a la cuarta parte, porque nada de esto mira por encima de 15 kHz.
2. 32 bandas en escala **ERB**, de 80 Hz a 15 kHz: el ancho de banda con que resuelve el oído.
3. Ponderación del oído externo y medio.
4. Compresión a sonoridad específica, `E^0,27`, y media entre bandas.
5. Integración temporal de 22 ms al subir y 50 ms al bajar, en la línea del modelo de Glasberg y Moore. Durante una sibilante o una plosiva el integrador puede bajar pero no subir, para que ese ruido no contamine la vocal siguiente.

La lectura vuelve a dB y se calibra para que una voz grabada marque su propio nivel RMS mientras canta. La constante sale de 12 tomas reales: la voz lee 5,7 dB menos que un ruido del mismo RMS, con solo 0,6 dB de diferencia entre tomas. Como todas las bandas se comprimen con la misma ley, **subir la voz 1 dB sube la lectura exactamente 1 dB**. Así la ganancia se calcula de forma directa.

Es un modelo inspirado en la psicoacústica publicada. **No** es una implementación certificada de ISO 532 ni de ITU-R BS.1770. BS.1770 se usa aparte, como juez externo en las pruebas.

## 4. Detector de actividad

Cada tramo de 5 ms se clasifica por nivel, periodicidad, energía aguda y velocidad de subida.

| Clase | Peso en la decisión | Efecto |
|---|---|---|
| Voz con tono | 1 | mueve la ganancia |
| Otro sonido sonoro | 0,35 | la mueve poco |
| Sibilante, plosiva, respiración, silencio | 0 | la ganancia se mantiene |

**Fondo.** La fuga de los auriculares, el zumbido y el ruido de sala pueden parecer una voz muy floja. Lo que está más de 18 dB por debajo del nivel habitual de la voz pierde peso, y desde 24 dB no cuenta nada.

**Finales de palabra.** Un sonido que está 8 dB por debajo del pico reciente de su palabra es un final natural y casi no cuenta (3 %). El recuerdo de ese pico baja 12 dB por segundo, así que una frase realmente más suave se corrige enseguida.

## 5. Decisión de ganancia

Trabaja en dos escalas: la **frase** y la **palabra**.

`ganancia = kF · (TARGET − frase) + kP · (frase − palabra)`

| Modo | kF | kP | Intención |
|---|---|---|---|
| PERCEPTUAL | 0,90 | 0,45 | iguala frases y deja casi la mitad del acento entre palabras |
| ULTRA RIDER | 1,00 | 0,82 | control firme palabra a palabra |

Después hay histéresis, límites de MAX BOOST y MAX CUT, una sola etapa de attack/release y un tope de 60 dB por segundo. En huecos de más de 0,6 s nunca queda realce: solo hay ruido de sala.

El prototipo inicial encadenaba más suavizados y **empeoraba** la voz, porque llegaba tarde. Por eso quedó una sola etapa.

### Lookahead

El encargo pedía de 5 a 15 ms. Con las 12 tomas reales y el modo ULTRA, la dispersión que queda es:

| Lookahead | 10 ms | 60 ms | 120 ms | 200 ms |
|---|---|---|---|---|
| Dispersión (dB) | 7,27 | 5,99 | 4,97 | 4,62 |

Sin procesar era de 7,98 dB. Con 10 ms el rider casi no mejora nada. Como la voz ya está grabada y el DAW compensa la latencia, el control va de **5 a 200 ms** y arranca en **120 ms**.

## 6. ANALYZE

Un VST3 insertado en una pista no puede leer el archivo entero por su cuenta: solo recibe el audio que el host reproduce. ANALYZE usa una pasada de reproducción:

1. Guarda nivel y clase de sonido de cada 5 ms, ordenados por su posición en la canción. **No guarda audio.**
2. Al parar, calcula la curva completa con medias centradas, mirando antes y después de cada palabra.
3. Al reproducir, aplica esa curva; con WRITE, además la envía al host.

La curva se recalcula al mover un control, sin repetir la pasada, y se guarda en el proyecto. El máximo son 30 minutos de canción.

ARA permitiría leer el archivo sin reproducirlo. Se descartó en esta versión: exige otra arquitectura y no se comprobó que FL Studio lo ofrezca.

## 7. Arquitectura

```
Source/DSP      SpectralAnalyzer → PerceptualAnalyzer ─┐
                VocalActivityDetector ─────────────────┤
                GainDecisionEngine → GainSmoothing ────┤→ RiderEngine (retardo × ganancia)
                TakeAnalysis (ANALYZE) ────────────────┘
                MeteringSystem (atómicos, sin bloqueos)
Source/Plugin   PluginProcessor · Parameters · AutomationManager · PresetManager
Source/GUI      PluginEditor · GainGraph · Meters · Controls · Theme
Tests           CrayRiderLab: pruebas, render sin DAW y capturas de la interfaz real
```

**Hilo de audio.** Sin bloqueos, sin reserva de memoria, sin disco y sin interfaz. La curva se protege con *try-lock*: si el hilo de mensajes la está cambiando, el audio mantiene la ganancia durante 5 ms y sigue.

**Ruta de señal.** Un retardo y una multiplicación. No hay compresor, limitador, saturación ni filtro. Con 0 dB la salida es la entrada retrasada, bit a bit.

## 8. Orden de los modos

| AUTOMATION | Origen de la ganancia | Qué se envía al host |
|---|---|---|
| LIVE | la curva analizada o el motor en vivo | nada |
| WRITE | la curva analizada o el motor en vivo | Rider Gain |
| READ | solo Rider Gain, desde el host | nada |

Al parar después de una pasada en WRITE, el plugin pasa a READ. Si siguiera en WRITE, los cambios hechos a mano en la curva no se oirían.
