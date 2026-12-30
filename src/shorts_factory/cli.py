from __future__ import annotations

import argparse
import json
import shutil
import sys
import time
from pathlib import Path
from typing import Any

from .ideation import generate_stories, llm_available
from .models import Story
from .pipeline import render_story

DEFAULT_VOICE = "es-ES-ElviraNeural"


def _read_payload(path: Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8"))


def _stories_from_payload(payload: Any) -> list[Story]:
    if isinstance(payload, dict) and isinstance(payload.get("stories"), list):
        rows = payload["stories"]
    elif isinstance(payload, list):
        rows = payload
    else:
        rows = [payload]
    return [Story.from_dict(row) for row in rows]


def _manifest_paths(source: Path) -> list[Path]:
    if source.is_file():
        if source.suffix.lower() != ".json":
            raise ValueError("El manifiesto debe ser un archivo .json.")
        return [source]
    if source.is_dir():
        return sorted(p for p in source.glob("*.json") if p.is_file())
    raise FileNotFoundError(source)


def _render_manifest(path: Path, output: Path, voice: str | None, seed: int) -> list[Path]:
    stories = _stories_from_payload(_read_payload(path))
    output_paths: list[Path] = []
    for i, story in enumerate(stories):
        result = render_story(story, output, assets_root=path.parent, voice_override=voice, seed=seed + i)
        output_paths.append(result)
        print(f"MP4 listo: {result}")
    return output_paths


def cmd_generate(args: argparse.Namespace) -> int:
    stories, provider_status = generate_stories(args.count, args.topic, args.style, args.voice)
    if provider_status != "LLM":
        print(f"Generación de ideas: {provider_status}.")
    else:
        print("Ideas y guiones creados con el LLM configurado.")
    out = Path(args.output).resolve()
    out.mkdir(parents=True, exist_ok=True)
    for i, story in enumerate(stories):
        if i and story.title == stories[i - 1].title:
            story.title = f"{story.title} — toma {i + 1}"
        manifest = out / f"{_safe_slug(story.title)}.json"
        manifest.write_text(json.dumps(story.to_dict(), ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        result = render_story(story, out, voice_override=args.voice, seed=args.seed + i)
        print(f"MP4 listo: {result}")
    return 0


def _safe_slug(text: str) -> str:
    import re
    return re.sub(r"[^a-zA-Z0-9]+", "-", text.lower()).strip("-")[:64] or "short"


def cmd_render(args: argparse.Namespace) -> int:
    _render_manifest(Path(args.manifest).resolve(), Path(args.output).resolve(), args.voice, args.seed)
    return 0


def cmd_batch(args: argparse.Namespace) -> int:
    source = Path(args.source).resolve()
    paths = _manifest_paths(source)
    if not paths:
        print(f"No hay manifiestos .json en {source}")
        return 0
    failures = 0
    for index, manifest in enumerate(paths):
        try:
            _render_manifest(manifest, Path(args.output).resolve(), args.voice, args.seed + index)
        except Exception as exc:
            failures += 1
            print(f"ERROR {manifest.name}: {exc}", file=sys.stderr)
    print(f"Lote terminado: {len(paths) - failures} correcto(s), {failures} con error.")
    return 1 if failures else 0


def _process_queue(queue: Path, output: Path, voice: str | None, seed: int) -> tuple[int, int]:
    processed_dir = queue / "processed"
    failed_dir = queue / "failed"
    processed_dir.mkdir(exist_ok=True)
    failed_dir.mkdir(exist_ok=True)
    files = sorted(p for p in queue.glob("*.json") if p.is_file())
    succeeded = failed = 0
    for index, manifest in enumerate(files):
        try:
            _render_manifest(manifest, output, voice, seed + index)
            target = processed_dir / manifest.name
            if target.exists():
                target = processed_dir / f"{manifest.stem}-{int(time.time())}{manifest.suffix}"
            shutil.move(str(manifest), str(target))
            succeeded += 1
        except Exception as exc:
            print(f"ERROR {manifest.name}: {exc}", file=sys.stderr)
            target = failed_dir / manifest.name
            if target.exists():
                target = failed_dir / f"{manifest.stem}-{int(time.time())}{manifest.suffix}"
            shutil.move(str(manifest), str(target))
            (failed_dir / f"{target.stem}.error.txt").write_text(str(exc) + "\n", encoding="utf-8")
            failed += 1
    return succeeded, failed


def cmd_worker(args: argparse.Namespace) -> int:
    queue = Path(args.queue).resolve()
    output = Path(args.output).resolve()
    queue.mkdir(parents=True, exist_ok=True)
    print(f"Worker activo. Cola: {queue} | salida: {output}")
    while True:
        succeeded, failed = _process_queue(queue, output, args.voice, args.seed)
        if succeeded or failed:
            print(f"Ciclo: {succeeded} terminado(s), {failed} fallido(s).")
        elif args.once:
            print("Cola vacía.")
        if args.once:
            return 1 if failed else 0
        time.sleep(max(2, args.poll_seconds))


def cmd_voices(_: argparse.Namespace) -> int:
    print("Voces gratuitas de Edge TTS (requieren conexión a Internet):")
    for voice in ("es-ES-ElviraNeural", "es-ES-AlvaroNeural", "es-ES-DaliaNeural", "es-MX-DaliaNeural", "es-MX-JorgeNeural"):
        print(f"  {voice}")
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="shorts-factory", description="Fábrica de Shorts: guion, visuales, voz, mezcla, subtítulos y MP4.")
    sub = parser.add_subparsers(dest="command", required=True)

    gen = sub.add_parser("generate", help="Genera ideas y Shorts completos automáticamente.")
    gen.add_argument("--count", type=int, default=1, help="Número de vídeos.")
    gen.add_argument("--topic", default="microficción", help="Tema para el generador de ideas.")
    gen.add_argument("--style", default="cinematográfico, vertical, alto contraste")
    gen.add_argument("--voice", default=DEFAULT_VOICE)
    gen.add_argument("--output", default="output")
    gen.add_argument("--seed", type=int, default=41)
    gen.set_defaults(func=cmd_generate)

    render = sub.add_parser("render", help="Renderiza un manifiesto JSON ya preparado.")
    render.add_argument("manifest")
    render.add_argument("--output", default="output")
    render.add_argument("--voice")
    render.add_argument("--seed", type=int, default=41)
    render.set_defaults(func=cmd_render)

    batch = sub.add_parser("batch", help="Renderiza todos los manifiestos JSON de un archivo o carpeta.")
    batch.add_argument("source")
    batch.add_argument("--output", default="output")
    batch.add_argument("--voice")
    batch.add_argument("--seed", type=int, default=41)
    batch.set_defaults(func=cmd_batch)

    worker = sub.add_parser("worker", help="Vigila una cola JSON y procesa cada vídeo sin intervención.")
    worker.add_argument("--queue", default="queue")
    worker.add_argument("--output", default="output")
    worker.add_argument("--voice")
    worker.add_argument("--seed", type=int, default=41)
    worker.add_argument("--poll-seconds", type=int, default=30)
    worker.add_argument("--once", action="store_true", help="Procesa la cola una vez y sale.")
    worker.set_defaults(func=cmd_worker)

    voices = sub.add_parser("voices", help="Muestra voces españolas gratuitas disponibles.")
    voices.set_defaults(func=cmd_voices)
    return parser


def main() -> int:
    args = build_parser().parse_args()
    try:
        return args.func(args)
    except KeyboardInterrupt:
        print("Worker detenido.")
        return 130
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
