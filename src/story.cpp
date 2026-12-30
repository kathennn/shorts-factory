#include "shorts_factory/story.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>

namespace shorts_factory {
namespace {
std::string str_field(const Json& obj, const std::string& key, const std::string& fallback = {}) {
    const Json* value = obj.find(key);
    return value ? value->string_value(fallback) : fallback;
}
double num_field(const Json& obj, const std::string& key, double fallback) {
    const Json* value = obj.find(key);
    return value ? value->number_value(fallback) : fallback;
}
}

Story Story::from_json(const Json& value) {
    if (!value.is_object()) throw std::runtime_error("El manifiesto de historia debe ser un objeto JSON.");
    const Json* rows = value.find("scenes");
    if (!rows || !rows->is_array() || rows->as_array().empty()) {
        throw std::runtime_error("El manifiesto necesita scenes con al menos una escena.");
    }
    Story story;
    story.title = str_field(value, "title", str_field(value, "idea", "Historia breve"));
    story.idea = str_field(value, "idea", story.title);
    story.topic = str_field(value, "topic", story.topic);
    story.style = str_field(value, "style", story.style);
    story.voice = str_field(value, "voice", story.voice);
    story.visual_mode = str_field(value, "visual_mode", story.visual_mode);
    if (const Json* metadata = value.find("metadata")) story.metadata = *metadata;
    const double fallback = 15.0 / static_cast<double>(rows->as_array().size());
    for (const Json& row : rows->as_array()) {
        if (!row.is_object()) throw std::runtime_error("Cada escena debe ser un objeto JSON.");
        Scene scene;
        scene.narration = str_field(row, "narration", str_field(row, "text"));
        scene.visual_prompt = str_field(row, "visual_prompt", str_field(row, "prompt", scene.narration));
        scene.duration_sec = std::max(0.5, num_field(row, "duration_sec", num_field(row, "duration", fallback)));
        scene.image = str_field(row, "image");
        if (scene.narration.empty()) throw std::runtime_error("Cada escena necesita narration o text.");
        story.scenes.push_back(std::move(scene));
    }
    story.normalize_durations();
    story.validate_short();
    return story;
}

Json Story::to_json() const {
    Json output = Json::object();
    output["title"] = title;
    output["idea"] = idea;
    output["topic"] = topic;
    output["style"] = style;
    output["voice"] = voice;
    output["visual_mode"] = visual_mode;
    Json scenes_json = Json::array();
    for (const Scene& scene : scenes) {
        Json row = Json::object();
        row["narration"] = scene.narration;
        row["visual_prompt"] = scene.visual_prompt;
        row["duration_sec"] = scene.duration_sec;
        if (!scene.image.empty()) row["image"] = scene.image;
        scenes_json.as_array().push_back(std::move(row));
    }
    output["scenes"] = std::move(scenes_json);
    output["metadata"] = metadata;
    return output;
}

void Story::normalize_durations(double target) {
    if (scenes.empty()) throw std::runtime_error("La historia no contiene escenas.");
    if (scenes.size() > 5) throw std::runtime_error("El renderizador admite hasta cinco escenas.");
    double total = 0.0;
    for (const Scene& scene : scenes) total += scene.duration_sec;
    if (total <= 0.0 || !std::isfinite(total)) throw std::runtime_error("Duración de escenas no válida.");
    for (Scene& scene : scenes) scene.duration_sec = target * scene.duration_sec / total;
    double preceding = 0.0;
    for (std::size_t i = 0; i + 1 < scenes.size(); ++i) preceding += scenes[i].duration_sec;
    scenes.back().duration_sec = target - preceding;
}

std::string Story::full_narration() const {
    std::string out;
    for (const Scene& scene : scenes) {
        if (!out.empty()) out.push_back(' ');
        out += scene.narration;
    }
    return out;
}

void Story::validate_short() const {
    if (title.empty()) throw std::runtime_error("La historia necesita un título.");
    if (visual_mode != "3d" && visual_mode != "2d") throw std::runtime_error("visual_mode debe ser '3d' o '2d'.");
    if (scenes.empty() || scenes.size() > 5) throw std::runtime_error("Se requiere entre una y cinco escenas.");
    std::size_t words = 0;
    bool inside = false;
    for (unsigned char ch : full_narration()) {
        if (std::isspace(ch)) inside = false;
        else if (!inside) { inside = true; ++words; }
    }
    if (words > 48) throw std::runtime_error("El guion supera 48 palabras para un Short de 15 s.");
}

} // namespace shorts_factory
