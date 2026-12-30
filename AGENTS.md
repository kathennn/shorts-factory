# Guía para agentes de IA

Shorts Factory es un proyecto independiente con núcleo y CLI C++20. No añadas un pipeline Python paralelo. Compila con CMake y usa `examples/starter.json` como contrato de manifiesto.

## Preparación

1. Verifica GCC/Clang C++20, CMake, OpenCV, FFmpeg/ffprobe y `edge-tts`.
2. Ejecuta `./install.sh` o `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j && ctest --test-dir build --output-on-failure`.
3. Prueba `./build/shorts-factory --help` y `./build/shorts-factory --self-test`.

## Flujo

- Generar ideas y vídeos: `shorts-factory generate --count N --topic "..." --output output`.
- Renderizar un JSON preparado por el agente: `shorts-factory render MANIFEST.json --output output`.
- Para visuales de IA, genera una imagen vertical sin texto por escena, guárdala junto al manifiesto y completa la ruta relativa en `scenes[].image`. Si no se aporta imagen, OpenCV genera una ilustración procedural.
- Procesar archivos en lote: `shorts-factory batch queue --output output`.
- Worker desatendido: `shorts-factory worker --queue queue --output output`; usa `--once` en pruebas puntuales.
- Cada guion debe tener gancho inicial y cierre, apuntar a 35–42 palabras y no superar 48. Marca como ficción lo que no esté verificado.
- Deja el MP4 junto a los sidecars JSON y ASS en `output/`. La herramienta no publica en YouTube.

## Integraciones

El generador puede llamar a un endpoint compatible con OpenAI si `OPENAI_API_KEY` está configurada; `OPENAI_BASE_URL` y `SHORTS_LLM_MODEL` son opcionales. Sin endpoint, las plantillas locales permiten seguir ejecutando el pipeline.

La voz española usa el ejecutable gratuito `edge-tts`, que necesita Internet. El repositorio no contiene runtime ni código Python. Los efectos musicales se sintetizan localmente. La generación de escena 3D real queda pendiente; el render actual anima imágenes 2D con cámara 2.5D.
