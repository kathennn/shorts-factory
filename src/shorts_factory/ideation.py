from __future__ import annotations

import json
import os
import re
from typing import Any

from .models import Story


TEMPLATES: list[dict[str, Any]] = [
    {
        "title": "El ascensor del piso que no existe",
        "idea": "Una noche, un ascensor marca un piso que no aparece en ningún plano.",
        "scenes": [
            {"narration": "A las doce, el ascensor se detuvo en el piso trece.", "visual_prompt": "old apartment elevator, brass buttons, midnight, mysterious red light"},
            {"narration": "El edificio solo tenía doce. Las puertas se abrieron a un pasillo cubierto de nieve.", "visual_prompt": "impossible snowy corridor inside an apartment building, cold blue light, surreal"},
            {"narration": "Al fondo, una niña le hizo señas. Llevaba la foto que él había perdido de pequeño.", "visual_prompt": "silhouette of a child holding an old photograph at the end of a snowy corridor"},
        ],
        "metadata": {"fiction": True},
    },
    {
        "title": "La radio que contestó desde el mar",
        "idea": "Un operador aislado recibe una respuesta en una frecuencia que llevaba décadas muda.",
        "scenes": [
            {"narration": "En mitad del océano, una radio rota empezó a sonar sola.", "visual_prompt": "small ship at night on a vast dark ocean, old radio glowing"},
            {"narration": "Una voz pidió ayuda desde una isla que no figuraba en los mapas.", "visual_prompt": "misty uncharted island emerging from the sea, beam of light through fog"},
            {"narration": "El marinero respondió. Y la voz dijo su nombre antes de que él se presentara.", "visual_prompt": "close-up of a sailor listening to radio, distant lighthouse, cinematic suspense"},
        ],
        "metadata": {"fiction": True},
    },
    {
        "title": "El faro que nadie apagó",
        "idea": "Un farero sigue guiando barcos en una costa de la que el mar ya se retiró.",
        "scenes": [
            {"narration": "Cada noche, un faro iluminaba una costa sin mar.", "visual_prompt": "lone lighthouse on a dry cliff under a starry sky, dramatic beam"},
            {"narration": "El pueblo decía que su guardián estaba loco. Él solo repetía: ‘esta noche vuelve’. ", "visual_prompt": "old lighthouse keeper watching the empty horizon from a weathered window"},
            {"narration": "Entonces, una luz apareció en la niebla. Y el farero sonrió: no era un barco, era su casa.", "visual_prompt": "warm glowing cottage appearing through coastal mist, emotional cinematic ending"},
        ],
        "metadata": {"fiction": True},
    },
    {
        "title": "El buzón que recibía cartas del mañana",
        "idea": "Una cartero encuentra mensajes fechados un día en el futuro.",
        "scenes": [
            {"narration": "El buzón llevaba años vacío… hasta que apareció una carta fechada mañana.", "visual_prompt": "old red mailbox on a quiet street at dawn, mysterious envelope"},
            {"narration": "Cada mensaje avisaba de algo pequeño: lluvia, una llamada, una taza rota.", "visual_prompt": "hands opening an aged letter, raindrops and a cracked teacup nearby"},
            {"narration": "El último decía: ‘no tomes el tren’. Por primera vez, decidió hacer caso.", "visual_prompt": "empty train platform at dusk, lone figure stepping away from the tracks"},
        ],
        "metadata": {"fiction": True},
    },
]


def llm_available() -> bool:
    return bool(os.getenv("OPENAI_API_KEY"))


def _llm_story(topic: str, style: str, voice: str, index: int) -> Story:
    from openai import OpenAI

    base_url = os.getenv("OPENAI_BASE_URL") or os.getenv("OPENAI_API_BASE")
    client = OpenAI(base_url=base_url) if base_url else OpenAI()
    model = os.getenv("SHORTS_LLM_MODEL", "gpt-4o-mini")
    system = (
        "Eres guionista de Shorts en español. Devuelve SOLO un objeto JSON con title, idea, topic, style, voice, "
        "scenes (3 o 4 objetos con narration y visual_prompt), metadata. Crea una microhistoria original, con gancho "
        "en la primera frase, giro claro y cierre memorable. Máximo 42 palabras narradas, duración total 15 s. "
        "Por defecto usa ficción explícita en metadata.fiction=true. No afirmes hechos reales sin fuentes. "
        "Los visual_prompt describen imágenes sin texto, en inglés, verticales, cinematográficas y coherentes entre sí."
    )
    user = f"Tema: {topic}. Estilo: {style}. Voz: {voice}. Variante: {index + 1}."
    response = client.chat.completions.create(
        model=model,
        temperature=0.9,
        messages=[{"role": "system", "content": system}, {"role": "user", "content": user}],
    )
    raw = response.choices[0].message.content or ""
    raw = re.sub(r"^```(?:json)?\s*|\s*```$", "", raw.strip(), flags=re.IGNORECASE)
    payload = json.loads(raw)
    payload.setdefault("topic", topic)
    payload.setdefault("style", style)
    payload.setdefault("voice", voice)
    story = Story.from_dict(payload)
    story.validate_short()
    return story


def _fallback_story(index: int, topic: str, style: str, voice: str) -> Story:
    base = TEMPLATES[index % len(TEMPLATES)]
    payload = {
        **base,
        "title": base["title"] if index < len(TEMPLATES) else f"{base['title']} — variante {index + 1}",
        "topic": topic,
        "style": style,
        "voice": voice,
        "metadata": {**base.get("metadata", {}), "generator": "offline-template", "template_index": index % len(TEMPLATES)},
    }
    story = Story.from_dict(payload)
    story.validate_short()
    return story


def generate_stories(count: int = 1, topic: str = "microficción", style: str = "cinematográfico, vertical, alto contraste", voice: str = "es-ES-ElviraNeural") -> tuple[list[Story], str]:
    if count < 1:
        raise ValueError("count debe ser mayor que cero")
    stories: list[Story] = []
    if llm_available():
        try:
            for i in range(count):
                stories.append(_llm_story(topic, style, voice, i))
            return stories, "LLM"
        except Exception as exc:
            # Keep batch runs moving if an optional provider is unavailable or returns malformed JSON.
            reason = f"LLM no disponible ({type(exc).__name__}); respaldo local"
    else:
        reason = "sin credenciales LLM; respaldo local"
    stories = [_fallback_story(i, topic, style, voice) for i in range(count)]
    return stories, reason
