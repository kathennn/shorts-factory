from __future__ import annotations

import asyncio
import json
import math
import re
import shutil
import subprocess
import wave
from pathlib import Path

import numpy as np
from PIL import Image

from .models import Story
from .visuals import generate_scene_image

FPS = 30
WIDTH = 1080
HEIGHT = 1920
TOTAL_SECONDS = 15.0


def _run(args: list[str], cwd: Path | None = None) -> None:
    result = subprocess.run(args, cwd=cwd, text=True, capture_output=True)
    if result.returncode:
        tail = (result.stderr or result.stdout)[-3500:]
        raise RuntimeError(f"Fallo en {' '.join(args[:3])}:\n{tail}")


def _slug(text: str) -> str:
    value = re.sub(r"[^a-zA-Z0-9]+", "-", text.lower()).strip("-")
    return value[:64] or "short" 


def _probe_seconds(path: Path) -> float:
    result = subprocess.run(
        ["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "default=noprint_wrappers=1:nokey=1", str(path)],
        capture_output=True, text=True, check=True,
    )
    return float(result.stdout.strip())


async def _tts(text: str, voice: str, output: Path) -> None:
    import edge_tts
    communicate = edge_tts.Communicate(text=text, voice=voice, rate="+0%", volume="+0%", pitch="+0Hz")
    await communicate.save(str(output))


def _make_exact_audio(source: Path, output: Path, duration: float) -> None:
    actual = max(0.1, _probe_seconds(source))
    # Speed up a little when needed; retain natural delivery and pad the remaining time.
    factor = min(1.45, max(0.78, actual / duration))
    _run([
        "ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(source),
        "-af", f"atempo={factor:.5f},apad,atrim=duration={duration:.5f},asetpts=N/SR/TB",
        "-ar", "48000", "-ac", "2", "-c:a", "pcm_s16le", str(output),
    ])


def _caption_escape(text: str) -> str:
    return text.replace("\\", "\\\\").replace("{", "\\{").replace("}", "\\}").replace("\n", " ")


def _time_ass(seconds: float) -> str:
    centiseconds = max(0, int(round(seconds * 100)))
    h, rem = divmod(centiseconds, 360000)
    m, rem = divmod(rem, 6000)
    s, cs = divmod(rem, 100)
    return f"{h}:{m:02d}:{s:02d}.{cs:02d}"


def _caption_groups(text: str, max_words: int = 5) -> list[list[str]]:
    words = text.split()
    return [words[i:i + max_words] for i in range(0, len(words), max_words)]


def _write_ass(story: Story, output: Path) -> None:
    header = """[Script Info]
ScriptType: v4.00+
PlayResX: 1080
PlayResY: 1920
ScaledBorderAndShadow: yes
WrapStyle: 2

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Default,DejaVu Sans,63,&H0000DFFF,&H00FFFFFF,&HCC050914,&H99000000,-1,0,0,0,100,100,0,0,1,5,2,2,70,70,330,1

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
"""
    rows: list[str] = []
    scene_start = 0.0
    for scene in story.scenes:
        groups = _caption_groups(scene.narration)
        weights = [sum(max(1, len(re.sub(r"\W", "", word))) for word in group) for group in groups]
        total_weight = sum(weights) or 1
        cursor = scene_start
        for group, weight in zip(groups, weights):
            group_duration = scene.duration_sec * weight / total_weight
            end = cursor + group_duration
            # Per-word karaoke timing follows character weight for a readable kinetic reveal.
            word_weights = [max(1, len(re.sub(r"\W", "", word))) for word in group]
            total_chars = sum(word_weights) or 1
            tags: list[str] = []
            for word, word_weight in zip(group, word_weights):
                kf = max(1, int(round(group_duration * 100 * word_weight / total_chars)))
                tags.append("{\\kf" + str(kf) + "}" + _caption_escape(word))
            text = " ".join(tags)
            rows.append(f"Dialogue: 0,{_time_ass(cursor)},{_time_ass(end)},Default,,0,0,0,,{text}")
            cursor = end
        scene_start += scene.duration_sec
    output.write_text(header + "\n".join(rows) + "\n", encoding="utf-8")


def _write_audio_bed(output: Path, duration: float, seed: int = 0, scene_count: int = 3) -> None:
    """Create original, royalty-free procedural music plus soft scene-change whooshes."""
    sample_rate = 48000
    count = int(sample_rate * duration)
    t = np.arange(count, dtype=np.float64) / sample_rate
    rng = np.random.default_rng(seed)
    # A restrained minor-key pad and pulsing bass, intentionally below narration.
    progression = [(110.00, 164.81, 220.00), (98.00, 146.83, 196.00), (130.81, 196.00, 261.63)]
    bar_seconds = 3.0
    music = np.zeros(count, dtype=np.float64)
    for bar, start in enumerate(np.arange(0, duration, bar_seconds)):
        mask = (t >= start) & (t < min(duration, start + bar_seconds))
        local = t[mask] - start
        chord = progression[bar % len(progression)]
        pad = sum(np.sin(2 * np.pi * f * local) for f in chord) / len(chord)
        slow = 0.56 + 0.44 * np.sin(2 * np.pi * 0.16 * local + bar * .5) ** 2
        music[mask] += 0.085 * pad * slow
    beat = 60 / 96
    for k, start in enumerate(np.arange(0, duration, beat)):
        idx0 = int(start * sample_rate)
        n = min(int(.11 * sample_rate), count - idx0)
        if n <= 0:
            continue
        local = np.arange(n) / sample_rate
        kick = np.sin(2 * np.pi * (64 - 22 * local / .11) * local) * np.exp(-local * 30)
        music[idx0:idx0+n] += .08 * kick
        if k % 2:
            n2 = min(int(.045 * sample_rate), count - idx0)
            hiss = rng.normal(0, 1, n2) * np.exp(-np.arange(n2) / sample_rate * 70)
            music[idx0:idx0+n2] += .012 * hiss
    # Gentle whoosh at scene boundaries.
    for boundary in (duration * (i / scene_count) for i in range(1, scene_count)):
        center = int(boundary * sample_rate)
        left = max(0, center - int(.24 * sample_rate)); right = min(count, center + int(.22 * sample_rate))
        noise = rng.normal(0, 1, right-left)
        env = np.sin(np.linspace(0, np.pi, right-left)) ** 2
        music[left:right] += .018 * noise * env
    fade = np.minimum(1.0, t / .35) * np.minimum(1.0, (duration - t) / .7)
    music *= fade
    music = np.clip(music, -.32, .32)
    stereo = np.column_stack((music, music * .97))
    pcm = (stereo * 32767).astype("<i2")
    output.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(output), "wb") as wf:
        wf.setnchannels(2); wf.setsampwidth(2); wf.setframerate(sample_rate)
        wf.writeframes(pcm.tobytes())


def _render_motion(image: Path, output: Path, duration: float, index: int) -> None:
    frames = max(1, int(round(duration * FPS)))
    direction = 1 if index % 2 == 0 else -1
    x_expr = f"iw/2-(iw/zoom/2)+{direction}*10*sin(on/36)"
    y_expr = f"ih/2-(ih/zoom/2)+{(-direction)}*12*sin(on/43)"
    vf = f"zoompan=z='1+0.055*on/{max(1, frames-1)}':x='{x_expr}':y='{y_expr}':d={frames}:s={WIDTH}x{HEIGHT}:fps={FPS},format=yuv420p"
    _run([
        "ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-loop", "1", "-framerate", "1",
        "-i", str(image), "-vf", vf, "-t", f"{duration:.5f}", "-an", "-c:v", "libx264", "-preset", "ultrafast",
        "-crf", "20", "-pix_fmt", "yuv420p", str(output),
    ])


def render_story(story: Story, output_dir: str | Path, assets_root: str | Path | None = None, voice_override: str | None = None, seed: int = 0) -> Path:
    story.validate_short()
    story.normalize_durations(TOTAL_SECONDS)
    output_dir = Path(output_dir).resolve()
    output_dir.mkdir(parents=True, exist_ok=True)
    slug = _slug(story.title)
    final_path = output_dir / f"{slug}.mp4"
    work = output_dir / f".work-{slug}"
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)
    assets_root = Path(assets_root).resolve() if assets_root else None

    try:
        scene_videos: list[Path] = []
        fitted_audio: list[Path] = []
        for i, scene in enumerate(story.scenes):
            stem = f"scene_{i+1:02d}"
            image_path = work / f"{stem}.png"
            if scene.image:
                supplied = Path(scene.image)
                if not supplied.is_absolute() and assets_root:
                    supplied = assets_root / supplied
                if not supplied.exists():
                    raise FileNotFoundError(f"No existe la imagen de escena: {supplied}")
                # Center-crop to vertical canvas, preserving the source image in project assets.
                img = Image.open(supplied).convert("RGB")
                ratio = max(WIDTH / img.width, HEIGHT / img.height)
                resized = img.resize((int(img.width * ratio), int(img.height * ratio)), Image.Resampling.LANCZOS)
                left = (resized.width - WIDTH) // 2; top = (resized.height - HEIGHT) // 2
                resized.crop((left, top, left + WIDTH, top + HEIGHT)).save(image_path, "PNG")
            else:
                generate_scene_image(scene.visual_prompt, image_path, seed + i, story.style)
            video_path = work / f"{stem}.mp4"
            _render_motion(image_path, video_path, scene.duration_sec, i)
            scene_videos.append(video_path)

            tts_path = work / f"{stem}_tts.mp3"
            fitted_path = work / f"{stem}_voice.wav"
            asyncio.run(_tts(scene.narration, voice_override or story.voice, tts_path))
            _make_exact_audio(tts_path, fitted_path, scene.duration_sec)
            fitted_audio.append(fitted_path)

        concat_list = work / "concat.txt"
        concat_list.write_text("".join(f"file '{p.name}'\n" for p in scene_videos), encoding="utf-8")
        silent_video = work / "silent.mp4"
        _run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", str(concat_list), "-c", "copy", str(silent_video)], cwd=work)

        voice_concat_list = work / "voice_concat.txt"
        voice_concat_list.write_text("".join(f"file '{p.name}'\n" for p in fitted_audio), encoding="utf-8")
        voice_wav = work / "voice.wav"
        _run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", str(voice_concat_list), "-c", "copy", str(voice_wav)], cwd=work)
        music_wav = work / "music_sfx.wav"
        _write_audio_bed(music_wav, TOTAL_SECONDS, seed, len(story.scenes))
        mix = work / "mix.m4a"
        _run([
            "ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(voice_wav), "-i", str(music_wav),
            "-filter_complex", "[0:a]volume=1.0[v];[1:a]volume=0.70[m];[v][m]amix=inputs=2:duration=first:dropout_transition=0,alimiter=limit=0.94[a]",
            "-map", "[a]", "-t", str(TOTAL_SECONDS), "-c:a", "aac", "-b:a", "192k", str(mix),
        ])
        ass_path = work / "captions.ass"
        _write_ass(story, ass_path)
        # FFmpeg's libass can load the sidecar by relative name from the private work directory.
        final_temp = work / "final.mp4"
        _run([
            "ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(silent_video), "-i", str(mix),
            "-vf", "ass=captions.ass", "-map", "0:v:0", "-map", "1:a:0", "-t", str(TOTAL_SECONDS),
            "-c:v", "libx264", "-preset", "medium", "-crf", "19", "-pix_fmt", "yuv420p",
            "-c:a", "copy", "-movflags", "+faststart", str(final_temp),
        ], cwd=work)
        shutil.copy2(final_temp, final_path)
        (output_dir / f"{slug}.json").write_text(json.dumps(story.to_dict(), ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        shutil.copy2(ass_path, output_dir / f"{slug}.ass")
        return final_path
    finally:
        shutil.rmtree(work, ignore_errors=True)
