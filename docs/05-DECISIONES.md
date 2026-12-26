# Registro de decisiones y problemas

| # | Decisión | Motivo |
|---|---|---|
| 1 | Compilar solo en GitHub Actions | Lo pidió CRAY LDR. En su PC no se instaló ningún compilador |
| 2 | Enviar la automatización desde el hilo de mensajes, con gesto | En FL Studio, lo enviado desde el hilo de audio no se graba: 0 eventos frente a 338 |
| 3 | WRITE se activa a mano | `isRecording` vale 0 en FL aunque esté grabando |
| 4 | Pasar a READ al parar | En WRITE, los cambios hechos a mano en la curva no se oirían |
| 5 | LOOKAHEAD de 5 a 200 ms, 120 de fábrica | Con 5 a 15 ms el rider llega tarde y casi no mejora las voces reales |
| 6 | Una sola etapa de suavizado | Con varias en serie, el prototipo empeoraba 8,16 dB frente a 7,98 dB sin procesar |
| 7 | ANALYZE por reproducción | Un VST3 no puede leer el archivo de la pista por su cuenta |
| 8 | ANALYZE guarda nivel y clase, no audio | Ocupa pocos kB, permite mover los controles después y no duplica la voz en el proyecto |
| 9 | La primera vez, ANALYZE coloca TARGET | Un TARGET lejos de la voz gasta todo el margen en un cambio fijo de volumen |
| 10 | Los presets no tocan TARGET | TARGET depende de la grabación, no del estilo |
| 11 | LOOKAHEAD no se puede automatizar y A/B no lo cambia | Cambiar la latencia interrumpe la reproducción en el host |
| 12 | Interfaz dibujada por código | Nitidez a cualquier tamaño y ningún gráfico ajeno |
| 13 | Rangos de ATTACK, RELEASE y SMOOTHING algo mayores que los del encargo | El encargo los daba como punto de partida; los mejores valores medidos quedaban cerca del borde |

## Problemas encontrados

- **El primer motor empeoraba la voz.** Era exacto, pero lento: su retraso superaba la duración de una sílaba. Se rehízo con una etapa y más lookahead.
- **El ruido de fondo adaptativo tomaba una nota larga por ruido.** Ahora casi no sube mientras el sonido tiene tono. Hay una prueba con una nota de 20 segundos.
- **MSVC no acepta `using juce::Colours`.** Es un espacio de nombres; se usa un alias.
- **La lectura estaba 6 dB por debajo de lo prometido.** El código calibraba con una pendiente de −6 dB por octava y el comentario decía −12. Se recalibró con voces reales.
- **Una «s» fuerte movía la ganancia 1,1 dB.** Su energía seguía en el integrador al empezar la vocal siguiente. Ahora no entra: 0,13 dB en el prototipo.
- **La línea naranja del gráfico no se dibujaba.** En JUCE, un trazo que solo tiene el primer punto cuenta como vacío, y el código lo reiniciaba en cada punto. Lo descubrió la captura, no las pruebas.
- **Rótulos cortados en los medidores.** «PERCEIVED» y «REDUCTION» no cabían. Ahora una prueba mide todos los textos de la interfaz en cada estado y tamaño.
- **Con buffer de 1 muestra la salida cambiaba en −100 dB.** La rampa de ganancia acumulaba redondeos. Ahora depende solo de la posición dentro del tramo de 5 ms.
- **En READ, el gráfico parado parecía mostrar la automatización.** Mostraba la curva analizada, que en ese modo no se usa. Ahora sale atenuada y con ese aviso. El plugin no puede dibujar la curva del DAW: solo recibe el valor de cada momento.
- **A/B no recordaba el nombre del preset de cada lado.** Los valores sí cambiaban, pero la pantalla seguía mostrando el último preset cargado. Visto al usarlo en FL Studio; corregido y con prueba propia.
- **El programa del plugin no tenía nombre.** Lo encontró el validador oficial de Steinberg; pluginval no lo mira. Corregido, y el validador forma parte de cada compilación.
- **La fuga de los auriculares subía 9 dB.** Se vio en FL Studio con una toma real: antes de entrar la voz había sonido de fondo 30 dB más bajo y el detector lo tomaba por voz. Ahora cuenta la distancia al nivel habitual de la voz. En las 12 tomas, la ganancia en el fondo baja de +6,7 a +2,1 dB (percentil 95) y la voz queda igual de nivelada.
- **La curva de ANALYZE subía los finales de palabra hasta 9 dB.** La regla que los protegía comparaba con la media cercana, que baja a la vez que la voz. Ahora compara con el pico de la palabra. En las 12 tomas reales nivela igual (5,41 dB) y la subida en un final de 24 dB baja de 8,6 a 4,1 dB.
- **A 192 kHz el análisis podía ocupar casi todo un buffer de 64 muestras.** Se analiza una copia a 48 kHz.
