# Shorts Factory (C++20)

Shorts Factory es un núcleo y una CLI **C++20** para producir YouTube Shorts verticales de 15 segundos. Orquesta ideas y guiones, crea ilustraciones procedurales con OpenCV o acepta imágenes de un agente, anima con cámara 2.5D, genera voz española gratuita con Edge TTS, mezcla voz con música/efectos originales, quema subtítulos karaoke y exporta MP4 H.264/AAC.

## Instalación

Requisitos: GCC/Clang con C++20, CMake 3.24+, OpenCV 4.6+, FFmpeg/ffprobe con libass, y `edge-tts` para narración. En Ubuntu/Debian, las dependencias nativas habituales son:

```bash
sudo apt install build-essential cmake pkg-config libopencv-dev ffmpeg
```

Instala el ejecutable `edge-tts` siguiendo su distribución gratuita; por ejemplo, con `pipx install edge-tts`. La aplicación y la CLI de este repositorio son C++; no hay módulos Python del proyecto.

```bash
git clone https://github.com/kathennn/shorts-factory.git
cd shorts-factory
./install.sh
```

El instalador compila con CMake, ejecuta pruebas y deja el binario en `~/.local/bin/shorts-factory`. Si esa carpeta no está en `PATH`, añade `export PATH="$HOME/.local/bin:$PATH"` al shell. También puedes compilar manualmente:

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

Con `OPENAI_API_KEY`, el comando usa un endpoint compatible con OpenAI para crear idea, guion y prompts de escenas. Configura el endpoint con `OPENAI_BASE_URL` (o `OPENAI_API_BASE`) y el modelo con `SHORTS_LLM_MODEL`. Sin credenciales o si el endpoint falla, usa plantillas locales de microficción para conservar el flujo.

La salida trae `*.mp4`, `*.json` (guion/manifiesto) y `*.ass` (subtítulos editables). El MP4 objetivo es 1080×1920, 30 fps, 15 s, H.264/AAC.

## Renderizar un manifiesto con imágenes de Cue

Un agente puede preparar idea, guion y prompts; generar una imagen por escena con su proveedor visual; guardar las imágenes en una carpeta `assets/` junto al manifiesto y completar `scenes[].image`. El renderizador encuadra esas imágenes, añade movimiento de cámara y produce el Short.

```bash
shorts-factory render examples/starter.json --output output
```

El manifiesto debe seguir [`examples/starter.json`](examples/starter.json). Las rutas de `image` pueden ser relativas al manifiesto. Si se omite `image`, OpenCV construye una ilustración procedural a partir de `visual_prompt`.

## Lotes desatendidos

Renderiza todos los JSON de una carpeta una vez:

```bash
shorts-factory batch queue --output output
```

Mantén una cola vigilada y deja que procese cada manifiesto automáticamente:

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

También se listan `es-ES-DaliaNeural`, `es-MX-DaliaNeural` y `es-MX-JorgeNeural`. Necesita Internet; el adaptador de voz es un ejecutable externo, no código Python incluido en el proyecto.

## Estado del prototipo

- **Nativo y probado:** CLI/validación JSON en C++20, CMake, render con FFmpeg, voz Edge TTS, mezcla de audio, subtítulos karaoke y procesamiento de cola.
- **Imágenes/animación:** el modo local crea ilustraciones 2D procedurales y movimiento de cámara 2.5D; el modo de imágenes usa archivos que proporcione un agente como Cue. La generación de escenas 3D reales con OpenGL/GLFW/GLM aún es un prototipo pendiente.
- **Idea “viral”:** la calidad generativa depende del endpoint LLM configurado; el fallback local usa plantillas y no mide ni garantiza viralidad.
- **Música y efectos:** se sintetiza una cama musical original con transiciones suaves; todavía no hay biblioteca avanzada ni controles de diseño sonoro por escena.

Shorts Factory exporta el archivo local. No inicia sesión ni publica en YouTube.
