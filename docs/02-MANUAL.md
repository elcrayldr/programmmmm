# CRAY LDR Vocal Rider: manual de uso

Va como **primer insert** de una voz ya grabada, antes del primer compresor. Sube y baja el volumen como lo haría una mano en el fader, según lo fuerte que **suena** la voz.

No es un compresor ni un limitador, y no graba audio.

## Empezar en un minuto

1. Inserta el plugin en la pista de voz, en el primer slot.
2. Pulsa **ANALYZE**. La luz parpadea.
3. Reproduce la canción desde el principio de la voz hasta el final.
4. Para. El plugin calcula la curva y pone **TARGET** en el nivel medio de esa voz.
5. Reproduce otra vez y escucha. Ya está nivelando.

Si no usas ANALYZE también funciona, con detección en vivo. Es menos preciso porque solo conoce lo que viene en los próximos milisegundos.

## Pasar la ganancia a una curva editable en FL Studio

Probado en FL Studio 26.2. Dos cosas las tienes que hacer tú, porque ningún plugin puede hacerlas: activar la grabación y convertir los eventos en clip.

**Antes, una sola vez.** Clic derecho en el botón de grabar de FL y marca **Automatización**. Si está desmarcada, FL no graba nada.

1. Pon FL en modo **SONG** y selecciona un **patrón vacío**. Ahí irán los eventos.
2. En el plugin, pulsa **WRITE**. Parpadea hasta que empiece la reproducción.
3. Activa el botón de **grabar** de FL y dale a **reproducir**. Empieza **al menos un compás antes de la voz**: FL añade un primer punto en −12 dB que dura unos 30 ms, y así no se oye.
4. Mientras suena, el plugin muestra cuántos valores ha enviado al host.
5. Para. El plugin pasa solo a **READ**. FL ha guardado los movimientos como **eventos** en ese patrón y lo ha colocado en la Playlist.
6. Desactiva el botón de grabar.

La automatización ya funciona así. Para convertirla en un Automation Clip con puntos editables:

7. En el navegador de FL: *Proyecto actual > Patrones >* tu patrón. Clic derecho sobre **CRAY LDR Vocal Rider - Rider Gain** y elige *Editar eventos*.
8. En el menú del editor de eventos: *Editar > Convertir en clip de automatización*.
9. Deja la sensibilidad al máximo para conservar todo el detalle, o bájala para tener menos puntos, y acepta.
10. El clip ocupa el sitio del patrón en la Playlist. Comprueba que empieza en el compás donde empezaste a grabar.

Deja el plugin en **READ**. En ese modo la ganancia viene solo del clip, así que todo lo que cambies en la curva se oye. El gráfico del plugin, con la canción parada, sigue enseñando la curva analizada, atenuada: la que suena es la del clip.

## Pasar la ganancia a automatización en Cubase

Este procedimiento es el normal de Cubase, pero **no se ha podido probar**: el Cubase 15 del PC de pruebas se cierra solo antes de abrir un proyecto. Sí está comprobado que Cubase reconoce el plugin.

1. En la pista, activa **W** (escribir automatización).
2. En el plugin, pulsa **WRITE** y reproduce.
3. Para. El plugin pasa a **READ**. Desactiva **W** y deja activada **R**.
4. Muestra la automatización de la pista y elige el parámetro **Rider Gain**.

## Los tres modos de AUTOMATION

| Botón | Quién mueve la ganancia | Cuándo |
|---|---|---|
| **LIVE** | el rider | escuchar y ajustar, o trabajar sin automatización |
| **WRITE** | el rider, y además la envía al DAW | la pasada en la que grabas la curva |
| **READ** | solo la automatización del DAW | después, para editar la curva |

Si en READ aparece *NO AUTOMATION ARRIVING FROM THE HOST*, el DAW no ha grabado nada. Revisa el filtro de grabación y repite el paso con WRITE.

## Controles

| Control | Rango | De fábrica | Qué hace |
|---|---|---|---|
| TARGET | −40 a −8 dB | −20 | nivel percibido que debe tener la voz |
| SENSITIVITY | 0 a 100 % | 90 | parte de la corrección que se aplica |
| MAX BOOST | 0 a +12 dB | +9 | límite al subir |
| MAX CUT | 0 a −12 dB | −9 | límite al bajar |
| ATTACK | 20 a 150 ms | 40 | rapidez al bajar (solo en vivo) |
| RELEASE | 80 a 600 ms | 120 | rapidez al subir (solo en vivo) |
| LOOKAHEAD | 5 a 200 ms | 120 | cuánto escucha por adelantado; es la latencia que compensa el DAW |
| SMOOTHING | 30 a 300 ms | 60 | bajo: sigue cada palabra; alto: movimientos lentos y amplios |

Doble clic en un control lo devuelve a su valor de fábrica. Con *Shift* se mueve fino. También puedes escribir el número en su ventana.

- **PERCEPTUAL** iguala las frases y respeta parte del acento de cada palabra. Es el modo normal.
- **ULTRA RIDER** sigue cada palabra. Úsalo con tomas muy desiguales.
- **MATCH TARGET** pone TARGET en el nivel medido de la voz.
- **RESET ANALYSIS** olvida la toma analizada.
- **A / B** compara dos grupos de ajustes. LOOKAHEAD es común a los dos.
- **BYPASS** apaga el rider sin cambiar la latencia.
- **RESET** devuelve los controles a su valor de fábrica y conserva el análisis.

## Qué se ve

- **Gráfico.** La línea naranja es la ganancia. La gris es cuánto se aleja la voz de TARGET antes de corregirla. Con la toma analizada se ve también lo que viene, y al parar aparece la curva completa.
- **Aguja y columna PERCEIVED.** Nivel percibido. La marca verde es TARGET.
- **GAIN y REDUCTION.** La ganancia de este momento, y solo la parte que baja.
- **Luces.** Lo que oye el detector: voz, sibilante, plosiva, respiración o silencio.
- **Fotocélula.** Encendida cuando pasa audio. Brilla más cuanto más trabaja el rider.

## Consejos

- Si la voz se queda pegada a MAX BOOST o MAX CUT, pulsa MATCH TARGET.
- Si notas que se mueve demasiado, baja SENSITIVITY o sube SMOOTHING.
- Si cambias la toma o la mueves en la Playlist, repite ANALYZE. La curva está atada a la posición en la canción.
- Puedes analizar solo un trozo nuevo: el resto de la curva se conserva.
- LOOKAHEAD cambia la latencia. Ajústalo con la canción parada.
