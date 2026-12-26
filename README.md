# CRAY LDR VOCAL RIDER

Plugin VST3 para Windows de 64 bits. Nivela la sonoridad **percibida** de una voz ya grabada, antes del primer compresor, y envía su curva de ganancia al DAW para que la grabe como automatización editable.

![El plugin en FL Studio, siguiendo su Automation Clip](docs/capturas/fl-read-clip.jpg)

**Versión 1.0.0.** Aprobado por pluginval (nivel 10) y por el validador de VST3 de Steinberg. Probado en FL Studio 26.2. En Cubase 15 solo está comprobado el escaneo.

| Documento | Para qué |
|---|---|
| [Informe técnico](docs/01-INFORME-TECNICO.md) | cómo funciona y por qué |
| [Manual](docs/02-MANUAL.md) | uso, y cómo pasar la ganancia a una curva en FL Studio |
| [Instalar y compilar](docs/03-INSTALAR-Y-COMPILAR.md) | instalación, GitHub Actions y compilación local |
| [Pruebas](docs/04-PRUEBAS.md) | qué se midió, con qué resultado y qué falta |
| [Decisiones y problemas](docs/05-DECISIONES.md) | registro de decisiones y fallos corregidos |
| [Limitaciones](docs/06-LIMITACIONES.md) | qué no hace |

| Carpeta | Contenido |
|---|---|
| `Source/DSP` | análisis perceptual, detector de voz, decisión de ganancia y ANALYZE |
| `Source/Plugin` | procesador, parámetros, automatización y presets |
| `Source/GUI` | interfaz, dibujada por código |
| `Tests` | pruebas, voces sintéticas y render sin DAW |
| `PoC/AutomationProbe` | la sonda que midió qué graba FL Studio |

## Licencia de JUCE

El plugin usa JUCE 9.0.7, que es AGPLv3 o comercial. Antes de vender un binario cerrado hay que tener el plan de JUCE que corresponda.
