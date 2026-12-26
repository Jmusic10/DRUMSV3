# Gospel Drums JJ — by JezoarMartínez
Instrumento VST3 de batería (C++ / JUCE 8). Versión 0.3.0.

## Obtener el VST3 sin instalar nada (GitHub)
1. Crea un repositorio y sube **el contenido** de esta carpeta (incluida `.github`; con GitHub Desktop es lo más seguro).
2. Pestaña **Actions** → "Compilar VST3 (Windows)". Espera a que termine.
3. Descarga el artefacto `GospelDrumsJJ-VST3-Windows`. Si falla, copia el texto del error del registro.

## Compilar en tu PC
Instala Visual Studio 2022 (Desarrollo para escritorio con C++), CMake y Git:

    cmake -B build -A x64
    cmake --build build --config Release

## Instalar en Windows
Copia la carpeta `Gospel Drums JJ.vst3` en `C:\Program Files\Common Files\VST3\`.

* **Ableton Live 11/12:** Preferencias → Plug-ins → activa VST3 system folders → Rescan. Arrastra el plugin a una pista MIDI y ármala.
* **FL Studio:** Options → Manage plugins → Find installed plugins. Añádelo desde el Channel Rack.
* **Salidas múltiples:** Ableton: en otra pista de audio, "Audio From" → pista del plugin → elige la salida. FL: menú del wrapper → Processing → activa las salidas y asígnalas al Mixer.

## Incluido
19 WAV propios · capas de velocity y round robin · importar y arrastrar WAV · 11 salidas estéreo (Master + 10) ·
mixer con mute/solo/pan · Reverb, Delay y Compresor en el Master · mapeo de teclado y MIDI (con aprendizaje) · CC4 ·
editor de onda (inicio, final, invertir) · presets · batería 2.5D animada.

## Pendiente
* Batería 3D real (ahora: imagen de referencia con animaciones 2.5D).
* Efectos por instrumento, EQ, Saturación, Transient Shaper, Pre-Delay y ancho del Delay.
* Canales Room y Overhead (requieren samples de esos micrófonos).
* Decay por pieza, fundido entre capas, rangos globales de velocity, mapas y kits con nombre aparte del preset.
* Selector de kit en el panel izquierdo; iconos originales de botones e instrumentos.

## Notas
* Claps y Percussion vienen vacíos: faltan sus WAV.
* Los WAV importados se copian a `%APPDATA%\GospelDrumsJJ\Samples`, así los presets no dependen de su ubicación original.
* Teclado del PC: velocity fija (100); funciona con la ventana del plugin enfocada. Algunos DAWs capturan teclas
  (en FL activa "Send keyboard input"; en Ableton desactiva el teclado MIDI del equipo, tecla M).
* JUCE tiene su propia licencia (AGPLv3 o comercial): revísala antes de vender o distribuir.

## Nuevo en 0.3.0
**Salidas separadas en FL Studio:** enciende MULTI SALIDA en el plugin. Asigna el canal a una pista libre del Mixer
(con 10 pistas libres a continuación), abre el engranaje del wrapper → VST wrapper settings → Processing →
Connections → Outputs → **Auto map outputs**. Orden: Kick, Snare, Toms, Hi-Hat, Crash, Ride, Splash, China, Rim, Percussion.
Los efectos del plugin solo actúan en el Master; en las pistas separadas usa los del Mixer.

**Grabar lo tocado con el teclado:** el plugin lo captura siempre. Arrastra ARRASTRAR MIDI al canal o al Piano roll.
BORRAR TOMA antes de empezar. La toma comienza en el primer golpe, al tempo del proyecto, y se pierde al cerrar el plugin.

**Otros:** EQ de 3 bandas y Pitch por pieza (pestaña EQ / PITCH), velocity del teclado (pestaña MAPPING),
baquetas nuevas que alternan izquierda/derecha en golpes repetidos, salida MIDI para DAWs que la graban.
