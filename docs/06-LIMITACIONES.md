# Limitaciones conocidas

## De los DAW, no del plugin

- **El plugin no puede crear un Automation Clip en la Playlist de FL Studio.** Puede enviar los valores. FL los graba como eventos en el patrón y tú los conviertes en clip con el Event Editor.
- **El plugin no sabe si el DAW está grabando automatización.** FL no lo comunica. Por eso cuenta los valores que envía, y no afirma que se hayan grabado.
- **FL guarda un punto cada 40 ms.** La curva grabada es una versión de 25 puntos por segundo de la original. En las pruebas, la diferencia entre lo escrito y lo leído es de décimas de dB.
- **El primer punto del clip de FL queda en −12 dB.** Lo añade FL al convertir los eventos y dura unos 30 ms. Empieza a grabar un compás antes de la voz, o sube ese punto en el clip. Por lo mismo, al abrir el proyecto el plugin marca −12 dB hasta que le das a reproducir.
- **ANALYZE necesita reproducir la canción.** Un VST3 solo oye lo que el DAW reproduce.
- **En READ, el plugin no puede dibujar la curva del DAW.** Solo recibe el valor de cada momento. Para verla entera, mira el clip.

## Del diseño

- **Con LOOKAHEAD corto, el modo en vivo nivela poco.** Por debajo de unos 60 ms llega tarde a las sílabas. Con ANALYZE esto no ocurre.
- **LOOKAHEAD añade latencia.** El DAW la compensa al reproducir, pero no sirve para monitorizar mientras se graba. No es su función.
- **La curva analizada está atada a la posición en la canción.** Si mueves o cambias la voz en la Playlist, hay que analizar otra vez.
- **El detector separa voz de ruido, no voz de música.** Está pensado para una voz sola. Con instrumentos en la misma pista, los nivela también.
- **Un susurro más de 24 dB por debajo del resto de la voz se trata como fondo** y no se sube. Si es una parte de la canción, ponla en su propia pista.
- **No es un limitador.** Si subes una voz con MAX BOOST alto, los picos pueden pasar de 0 dBFS dentro del DAW. El compresor o el limitador van después.
- **Es un modelo inspirado en la psicoacústica publicada**, no una medida normalizada de sonoridad.
- Máximo de 30 minutos de canción por análisis.

## De esta versión

- **No está validado dentro de un proyecto de Cubase.** El Cubase 15 del PC de pruebas se cierra solo unos 30 segundos después de arrancar, también sin este plugin instalado. Cubase sí lo escanea y lo registra, y el validador oficial de Steinberg lo aprueba.
- Solo Windows de 64 bits y solo VST3.
- El plugin no lleva firma digital.
- La interfaz está en inglés, como la mayoría de los plugins de estudio.
