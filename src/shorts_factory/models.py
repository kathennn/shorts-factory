from __future__ import annotations

from dataclasses import dataclass, field
from typing import Any
import re


@dataclass
class Scene:
    narration: str
    visual_prompt: str
    duration_sec: float = 5.0
    image: str | None = None

    @classmethod
    def from_dict(cls, raw: dict[str, Any], fallback_duration: float = 5.0) -> "Scene":
        narration = str(raw.get("narration", raw.get("text", ""))).strip()
        visual_prompt = str(raw.get("visual_prompt", raw.get("prompt", ""))).strip()
        if not narration:
            raise ValueError("Cada escena necesita narration o text.")
        return cls(
            narration=narration,
            visual_prompt=visual_prompt or narration,
            duration_sec=max(0.5, float(raw.get("duration_sec", raw.get("duration", fallback_duration)))),
            image=raw.get("image"),
        )


@dataclass
class Story:
    title: str
    idea: str
    scenes: list[Scene]
    topic: str = "microficción"
    style: str = "cinematográfico, vertical, alto contraste"
    voice: str = "es-ES-ElviraNeural"
    metadata: dict[str, Any] = field(default_factory=dict)

    @classmethod
    def from_dict(cls, raw: dict[str, Any]) -> "Story":
        scene_rows = raw.get("scenes")
        if not isinstance(scene_rows, list) or not scene_rows:
            raise ValueError("El manifiesto necesita una lista scenes con al menos una escena.")
        fallback = 15.0 / len(scene_rows)
        scenes = [Scene.from_dict(row, fallback) for row in scene_rows]
        title = str(raw.get("title", raw.get("idea", "Historia breve"))).strip()
        idea = str(raw.get("idea", title)).strip()
        story = cls(
            title=title,
            idea=idea,
            scenes=scenes,
            topic=str(raw.get("topic", "microficción")),
            style=str(raw.get("style", "cinematográfico, vertical, alto contraste")),
            voice=str(raw.get("voice", "es-ES-ElviraNeural")),
            metadata=dict(raw.get("metadata", {})),
        )
        story.normalize_durations()
        return story

    def normalize_durations(self, target: float = 15.0) -> None:
        total = sum(s.duration_sec for s in self.scenes)
        if total <= 0:
            raise ValueError("La duración total de escenas debe ser mayor que cero.")
        for scene in self.scenes:
            scene.duration_sec = target * scene.duration_sec / total
        # Keep the final scene as the exact remainder to avoid cumulative drift.
        self.scenes[-1].duration_sec = target - sum(s.duration_sec for s in self.scenes[:-1])

    @property
    def narration(self) -> str:
        return " ".join(scene.narration for scene in self.scenes)

    def validate_short(self) -> None:
        words = re.findall(r"\S+", self.narration)
        if len(words) > 48:
            raise ValueError(f"El guion tiene {len(words)} palabras; el límite recomendado es 48 para 15 s.")
        if len(self.scenes) > 5:
            raise ValueError("El renderizador admite hasta 5 escenas por Short.")

    def to_dict(self) -> dict[str, Any]:
        return {
            "title": self.title,
            "idea": self.idea,
            "topic": self.topic,
            "style": self.style,
            "voice": self.voice,
            "scenes": [
                {
                    "narration": s.narration,
                    "visual_prompt": s.visual_prompt,
                    "duration_sec": round(s.duration_sec, 3),
                    **({"image": s.image} if s.image else {}),
                }
                for s in self.scenes
            ],
            "metadata": self.metadata,
        }
