# Instalar y compilar

## Instalar en Windows

1. Cierra el DAW.
2. Copia la carpeta `CRAY LDR Vocal Rider.vst3` completa en `C:\Program Files\Common Files\VST3\`. Es una carpeta, no un archivo suelto: no copies solo lo que lleva dentro.
3. Abre el DAW y busca plugins nuevos.
   - **FL Studio:** *Opciones > Administrar plugins > Buscar plugins instalados*. Aparece como **CRAY LDR Vocal Rider**, en efectos.
   - **Cubase:** lo busca al arrancar. Si no sale, *Estudio > Administrador de plug-ins VST > Volver a escanear*.

Hace falta Windows 10 o posterior de 64 bits. No hay que instalar nada más: el plugin no depende de las librerías de Visual C++.

El plugin **no está firmado** con un certificado. Windows puede mostrar un aviso si lo descargas con el navegador.

## Desinstalar

Borra `C:\Program Files\Common Files\VST3\CRAY LDR Vocal Rider.vst3`. Tus presets están en `Documentos\CRAY LDR\Vocal Rider\Presets` y no se borran.

## Compilar en GitHub

El flujo `.github/workflows/build.yml` compila en una máquina de GitHub cada vez que cambia el código. También se puede lanzar a mano en *Actions > Build > Run workflow*. Deja tres paquetes para descargar:

| Paquete | Contenido |
|---|---|
| `CRAY-LDR-Vocal-Rider-VST3-Win64` | el plugin |
| `CrayRiderLab-Win64` | la herramienta de pruebas |
| `Screenshots` | capturas de la interfaz real |

Además pasa **pluginval** al nivel más estricto, el **validador de VST3 de Steinberg** y todas las pruebas propias. Si algo falla, la compilación sale en rojo.

## Compilar en un PC

Hacen falta Visual Studio 2022 o posterior con C++, CMake 3.22 y Git. JUCE se descarga solo.

```powershell
cmake -S . -B build -A x64
```

```powershell
cmake --build build --config Release --target CrayVocalRider_VST3 --parallel
```

## La herramienta de pruebas

```powershell
CrayRiderLab.exe test
```

```powershell
CrayRiderLab.exe shots capturas
```

```powershell
CrayRiderLab.exe render mis_voces salida
```

`render` procesa todos los archivos `.f32` de una carpeta (mono, 48 kHz, 32 bits flotante, sin cabecera). Escribe un WAV por modo y una tabla con la dispersión de sonoridad antes y después.
