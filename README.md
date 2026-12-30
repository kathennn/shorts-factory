# Shorts Factory (C++20)

Shorts Factory es un núcleo y una CLI **C++20** para producir YouTube Shorts verticales de 15 segundos. Genera ideas/guiones (LLM compatible opcional o plantillas locales), renderiza escenas 3D procedurales animadas con **OpenGL + GLFW + GLM**, acepta imágenes externas con movimiento 2.5D, genera voz española gratuita con Edge TTS, mezcla voz/música/efectos, quema subtítulos karaoke y exporta MP4 H.264/AAC de 1080×1920.

## Instalación

Requisitos: GCC/Clang con C++20, CMake 3.24+, OpenCV 4.6+, OpenGL, GLFW 3.3+, GLM, FFmpeg/ffprobe con libass y `edge-tts` para narración. En Ubuntu/Debian:

```bash
sudo apt install build-essential cmake pkg-config libopencv-dev libgl1-mesa-dev libglfw3-dev libglm-dev ffmpeg xvfb xauth
```

Instala el ejecutable `edge-tts` siguiendo su distribución gratuita; por ejemplo, con `pipx install edge-tts`. La aplicación y la CLI son C++; no hay módulos Python del proyecto. En Linux sin pantalla, la CLI relanza automáticamente el render bajo `xvfb-run` cuando está instalado `xvfb`.

```bash
git clone https://github.com/kathennn/shorts-factory.git
cd shorts-factory
./install.sh
```

El instalador configura CMake, compila, ejecuta CTest (incluido un render OpenGL real de humo) y deja el binario en `~/.local/bin/shorts-factory`. Compilación manual:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/shorts-factory --help
```

## Crear vídeos

```bash
shorts-factory generate --count 3 --topic "misterios cotidianos" --output output
```

Con `OPENAI_API_KEY`, el comando usa un endpoint compatible con OpenAI para crear idea, guion y prompts de escenas. Configura el endpoint con `OPENAI_BASE_URL` (o `OPENAI_API_BASE`) y el modelo con `SHORTS_LLM_MODEL`. Sin credenciales o si el endpoint falla, usa plantillas locales.

La salida incluye `*.mp4`, `*.json` (guion/manifiesto) y `*.ass` (subtítulos editables). El objetivo es 1080×1920, 30 fps y 15 s, con audio AAC y vídeo H.264.

## Modos visuales

En un manifiesto, `visual_mode` acepta `"3d"` o `"2d"`; el valor predeterminado es `"3d"`. Cada escena sin `image` se renderiza como geometría 3D OpenGL, con cámara animada y movimiento de elementos, y después se incorpora al mismo pipeline de audio/subtítulos. El backend procedural reconoce actualmente faro, barco, buzón, ascensor/portal, tren y cabaña; prompts no reconocidos usan una escena abstracta con orbe y partículas.

```json
{
  "visual_mode": "3d",
  "scenes": [
    {"narration": "La señal giró sobre el mar.", "visual_prompt": "lighthouse, ocean, rotating beacon", "duration_sec": 5}
  ]
}
```

Para usar imágenes generadas por Cue u otro agente, guarda los archivos junto al manifiesto y establece `scenes[].image`. Las imágenes explícitas tienen prioridad sobre `visual_mode`: se ajustan a 9:16 y reciben animación de cámara 2.5D. Con `visual_mode: "2d"` y sin imagen, OpenCV produce una ilustración procedural 2D.

```bash
shorts-factory render examples/starter.json --output output
```

Las rutas de `image` pueden ser relativas al manifiesto.

## Lotes desatendidos

Renderiza todos los JSON de una carpeta una vez:

```bash
shorts-factory batch queue --output output
```

Mantén una cola vigilada:

```bash
shorts-factory worker --queue queue --output output --poll-seconds 30
```

`--once` hace una pasada y termina. Los manifiestos correctos se mueven a `queue/processed/`; los que fallan van a `queue/failed/` con un archivo `.error.txt`. Para evitar leer un JSON mientras un agente aún lo escribe, crea primero un archivo temporal y renómbralo a `.json` al completarlo.

## Voz

Voz predeterminada: `es-ES-ElviraNeural`. Otras voces gratuitas de Edge TTS:

```bash
shorts-factory voices
shorts-factory generate --voice es-ES-AlvaroNeural
```

También se listan `es-ES-DaliaNeural`, `es-MX-DaliaNeural` y `es-MX-JorgeNeural`. Necesita Internet; el adaptador de voz es un ejecutable externo.

## Estado del prototipo

- **Integrado y probado:** núcleo/CLI C++20, manifiestos JSON, backend OpenGL 3D animado, fallback OpenCV 2D, imágenes externas, FFmpeg, voz Edge TTS, mezcla de audio, subtítulos karaoke y cola por lotes.
- **3D procedural:** los modelos son geometría construida en C++ (no hay generación de mallas 3D desde texto ni importación glTF). Hay seis familias de escenas específicas; prompts genéricos caen en una composición abstracta. Los movimientos son cámara y animaciones simples de elementos, no un sistema completo de personajes o físicas.
- **Idea “viral”:** la calidad generativa depende del endpoint LLM configurado; el fallback local usa plantillas y no mide ni garantiza viralidad. La API LLM no se verificó sin credenciales en Sandbox.
- **Música/efectos:** se sintetiza localmente una cama musical original con transiciones; aún no hay biblioteca avanzada ni controles de diseño sonoro detallados por escena.

Shorts Factory exporta el archivo local. No inicia sesión ni publica en YouTube.
