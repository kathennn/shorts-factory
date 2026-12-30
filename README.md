# Shorts Factory

**Shorts Factory** convierte una idea en un MP4 vertical de 15 segundos: guion breve, imágenes/escenas ilustradas, animación 2.5D, voz española, música y efectos originales, subtítulos dinámicos y exportación lista para YouTube Shorts.

## Instalación rápida

Requisitos: Python 3.10+, FFmpeg con `ffprobe` y el filtro `ass`/libass. La voz se genera con Edge TTS gratuito y necesita conexión a Internet.

```bash
git clone https://github.com/kathennn/shorts-factory.git
cd shorts-factory
./install.sh
source .venv/bin/activate
```

`install.sh` crea `.venv`, instala el paquete y deja disponible el comando `shorts-factory`. Si prefieres instalarlo a mano:

```bash
python3 -m venv .venv
source .venv/bin/activate
python -m pip install .
```

## Crear Shorts automáticamente

```bash
shorts-factory generate --count 3 --topic "misterios cotidianos" --output output
```

Con `OPENAI_API_KEY` configurada, usa un endpoint compatible con OpenAI para crear ideas, guiones y prompts de escena. Se puede elegir modelo con `SHORTS_LLM_MODEL` y endpoint con `OPENAI_BASE_URL` (o `OPENAI_API_BASE`). Sin credenciales, usa ideas de microficción incluidas para que el flujo siga funcionando.

La salida incluye `*.mp4`, `*.json` (manifiesto del guion) y `*.ass` (subtítulos). El MP4 sale en 1080×1920, 30 fps, H.264/AAC, con duración objetivo de 15 segundos. Los fondos se generan localmente a partir de prompts, y el movimiento Ken Burns crea el efecto 2.5D.

## Voces españolas gratuitas

```bash
shorts-factory voices
shorts-factory generate --voice es-ES-AlvaroNeural
```

Voz predeterminada: `es-ES-ElviraNeural`. Otras opciones incluyen `es-ES-AlvaroNeural`, `es-ES-DaliaNeural`, `es-MX-DaliaNeural` y `es-MX-JorgeNeural`. Edge TTS necesita Internet; no se requiere una clave de pago.

## Imágenes generadas por Cue u otro agente

Un agente puede generar una imagen vertical por escena, guardarla junto al manifiesto y poner la ruta en `image`. El renderizador encuadra la imagen, aplica movimiento de cámara y sincroniza el resto del vídeo.

```json
{
  "title": "La señal en la niebla",
  "idea": "Una luz aparece donde no debería haber nadie.",
  "voice": "es-ES-ElviraNeural",
  "scenes": [
    {"narration": "A medianoche, una señal cruzó el valle.", "visual_prompt": "misty mountain valley, one glowing light", "duration_sec": 5, "image": "assets/scene_01.png"},
    {"narration": "El pueblo estaba vacío desde hacía décadas.", "visual_prompt": "empty village under fog", "duration_sec": 5, "image": "assets/scene_02.png"},
    {"narration": "Pero alguien respondió desde la última ventana.", "visual_prompt": "warm window in an abandoned village", "duration_sec": 5, "image": "assets/scene_03.png"}
  ]
}
```

Si se omite `image`, el proyecto crea una escena ilustrada local a partir de `visual_prompt`. Para usar imágenes externas o de Cue, conserva las rutas relativas al manifiesto.

## Lotes sin intervención

Renderizar una carpeta de manifiestos una sola vez:

```bash
shorts-factory batch queue --output output
```

Vigilar la carpeta `queue/` y procesar automáticamente cada archivo `.json` que aparezca:

```bash
shorts-factory worker --queue queue --output output --poll-seconds 30
```

Para una ejecución puntual, añade `--once`. Los archivos completados pasan a `queue/processed/`; los fallidos, a `queue/failed/` con un `.error.txt`. El worker no necesita aprobación por cada vídeo.

Manifiesto de ejemplo: [`examples/starter.json`](examples/starter.json).

## Comandos

- `shorts-factory generate` — idea, guion y MP4.
- `shorts-factory render MANIFEST.json` — renderiza un manifiesto existente.
- `shorts-factory batch PATH` — procesa un archivo o todos los JSON de una carpeta.
- `shorts-factory worker` — trabajador de cola continuo.
- `shorts-factory voices` — lista voces disponibles.

Ayuda: `shorts-factory --help` o `shorts-factory render --help`.

## Calidad y alcance

La duración está fijada en 15 segundos; el guion recomienda un máximo de 48 palabras. Las imágenes incluidas por defecto son ilustraciones procedurales y se animan con paneo/zoom. El renderizador también acepta imágenes creadas por un agente; no necesita acceso a una cuenta de YouTube y solo produce archivos locales.
