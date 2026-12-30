# Guía para agentes de IA

Shorts Factory es un proyecto independiente para producir YouTube Shorts verticales en español. No edites carpetas de otros proyectos: trabaja dentro de este repositorio.

## Primera ejecución

1. Comprueba `python3 --version`, `ffmpeg -version` y `ffprobe -version`.
2. Ejecuta `./install.sh` y activa `.venv`.
3. Comprueba `shorts-factory --help`.

## Flujo recomendado

- Para crear guion y vídeo: `shorts-factory generate --count N --topic "..." --output output`.
- Para controlar el guion: crea un JSON siguiendo `examples/starter.json` y ejecuta `shorts-factory render manifiesto.json --output output`.
- Para generar imágenes con el proveedor visual disponible en el agente, crea una imagen vertical sin texto por escena, guárdala junto al manifiesto y asigna su ruta relativa en `scenes[].image`. Si no hay imagen, el programa usa ilustración procedural.
- Para lotes: coloca un manifiesto por archivo `.json` en `queue/` y ejecuta `shorts-factory worker --queue queue --output output`. En un servicio persistente, deja el worker activo; para una pasada, usa `--once`.
- Mantén cada guion en español, con gancho inicial, giro y cierre; en 15 segundos apunta a 35–42 palabras y máximo 48. Si el contenido no está verificado, preséntalo como ficción.
- El resultado es el MP4 en `output/`; los archivos `.json` y `.ass` quedan como sidecars editables.

## Proveedor de guiones

Si hay un endpoint compatible con OpenAI, define `OPENAI_API_KEY`; opcionalmente `OPENAI_BASE_URL` y `SHORTS_LLM_MODEL`. No guardes claves en el repositorio ni en manifiestos. Sin proveedor, el modo de plantillas permite validar todo el flujo.

## Límites del worker

El worker mueve cada manifiesto a `queue/processed/` o `queue/failed/`. No publiques el MP4 ni inicies sesión en YouTube por defecto; esta herramienta exporta el archivo local listo para subir.
