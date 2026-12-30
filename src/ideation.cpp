#include "shorts_factory/engine.hpp"

#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;
namespace shorts_factory {
namespace {
std::string env(const char* key, const std::string& fallback = {}) {
    const char* value = std::getenv(key);
    return value && *value ? value : fallback;
}
std::string curl_quote(std::string value) {
    std::string out = "\"";
    for (char c : value) {
        if (c == '\\' || c == '"') out.push_back('\\');
        if (c == '\n' || c == '\r') continue;
        out.push_back(c);
    }
    out.push_back('"');
    return out;
}
std::string shell_quote_local(const std::string& value) {
    std::string out = "'";
    for (char c : value) {
        if (c == '\'') out += "'\\''";
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}
std::string strip_fences(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first != std::string::npos) value.erase(0, first);
    if (value.rfind("```", 0) == 0) {
        const auto line = value.find('\n');
        if (line != std::string::npos) value = value.substr(line + 1);
        const auto end = value.rfind("```");
        if (end != std::string::npos) value.resize(end);
    }
    return value;
}

Story template_story(int index, const std::string& topic, const std::string& style, const std::string& voice) {
    struct Entry { const char* title; const char* idea; std::array<const char*, 3> narration; std::array<const char*, 3> prompts; };
    static const std::array<Entry, 4> entries{{
        {"El ascensor del piso que no existe", "Una noche, un ascensor marca un piso que no aparece en ningún plano.",
         {"A las doce, el ascensor se detuvo en el piso trece.", "El edificio solo tenía doce. Las puertas se abrieron a un pasillo cubierto de nieve.", "Al fondo, una niña le hizo señas. Llevaba la foto que él había perdido de pequeño."},
         {"old apartment elevator, brass buttons, midnight, mysterious red light", "impossible snowy corridor inside an apartment building, cold blue light", "child holding an old photograph at the end of a snowy corridor"}},
        {"La radio que contestó desde el mar", "Un operador aislado recibe una respuesta en una frecuencia que llevaba décadas muda.",
         {"En mitad del océano, una radio rota empezó a sonar sola.", "Una voz pidió ayuda desde una isla que no figuraba en los mapas.", "El marinero respondió. Y la voz dijo su nombre antes de que él se presentara."},
         {"small ship at night on a vast dark ocean, old radio glowing", "misty uncharted island emerging from the sea, beam of light through fog", "sailor listening to a radio, distant lighthouse, cinematic suspense"}},
        {"El faro que nadie apagó", "Un farero sigue guiando barcos en una costa de la que el mar ya se retiró.",
         {"Cada noche, un faro iluminaba una costa sin mar.", "El pueblo decía que su guardián estaba loco. Él solo repetía: esta noche vuelve.", "Entonces, una luz apareció en la niebla. Y el farero sonrió: era su casa."},
         {"lone lighthouse on a dry cliff under a starry sky, dramatic beam", "old lighthouse keeper watching an empty horizon from a weathered window", "warm glowing cottage appearing through coastal mist, emotional cinematic ending"}},
        {"El buzón que recibía cartas del mañana", "Una cartero encuentra mensajes fechados un día en el futuro.",
         {"El buzón llevaba años vacío… hasta que apareció una carta fechada mañana.", "Cada mensaje avisaba de algo pequeño: lluvia, una llamada, una taza rota.", "El último decía: no tomes el tren. Por primera vez, decidió hacer caso."},
         {"old red mailbox on a quiet street at dawn, mysterious envelope", "hands opening an aged letter, raindrops and a cracked teacup nearby", "empty train platform at dusk, lone figure stepping away from the tracks"}}
    }};
    const Entry& entry = entries[static_cast<std::size_t>(index) % entries.size()];
    Story story;
    story.title = entry.title;
    if (index >= static_cast<int>(entries.size())) story.title += " — variante " + std::to_string(index + 1);
    story.idea = entry.idea; story.topic = topic; story.style = style; story.voice = voice;
    story.metadata = Json::object(); story.metadata["fiction"] = true; story.metadata["generator"] = "offline-template";
    story.metadata["template_index"] = index % static_cast<int>(entries.size());
    for (std::size_t i = 0; i < 3; ++i) story.scenes.push_back({entry.narration[i], entry.prompts[i], 5.0, {}});
    story.validate_short();
    return story;
}

Story request_one(const std::string& topic, const std::string& style, const std::string& voice, int index) {
    const std::string key = env("OPENAI_API_KEY");
    if (key.empty()) throw std::runtime_error("OPENAI_API_KEY no configurada.");
    Json body = Json::object();
    body["model"] = env("SHORTS_LLM_MODEL", "gpt-4o-mini");
    body["temperature"] = .9;
    Json messages = Json::array();
    Json system = Json::object(); system["role"] = "system";
    system["content"] = "Eres guionista de Shorts en español. Devuelve SOLO JSON válido con title, idea, topic, style, voice, scenes (3 o 4 objetos con narration y visual_prompt) y metadata. Escribe una microhistoria original con gancho inicial, giro claro y cierre memorable; máximo 42 palabras narradas para 15 segundos. Por defecto metadata.fiction=true, no presentes datos inventados como reales. Los visual_prompt van en inglés, sin texto renderizado, con estilo cinematográfico vertical.";
    messages.as_array().push_back(std::move(system));
    Json user = Json::object(); user["role"] = "user";
    user["content"] = "Tema: " + topic + ". Estilo: " + style + ". Voz: " + voice + ". Variante: " + std::to_string(index+1) + ".";
    messages.as_array().push_back(std::move(user));
    body["messages"] = std::move(messages);

    std::string base = env("OPENAI_BASE_URL", env("OPENAI_API_BASE", "https://api.openai.com/v1"));
    while (!base.empty() && base.back() == '/') base.pop_back();
    const std::string suffix = "/chat/completions";
    if (base.size() < suffix.size() || base.compare(base.size() - suffix.size(), suffix.size(), suffix) != 0) base += suffix;

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path temp = fs::temp_directory_path() / ("shorts-factory-llm-" + std::to_string(nonce));
    fs::create_directories(temp);
    fs::permissions(temp, fs::perms::owner_all, fs::perm_options::replace);
    struct TempCleanup {
        fs::path path;
        ~TempCleanup() { std::error_code ec; fs::remove_all(path, ec); }
    } cleanup{temp};
    const fs::path request = temp / "request.json", response = temp / "response.json", config = temp / "curl.conf";
    { std::ofstream out(request); out << body.dump(0); }
    {
        std::ofstream out(config);
        out << "url = " << curl_quote(base) << '\n'
            << "request = \"POST\"\n"
            << "header = " << curl_quote("Authorization: Bearer " + key) << '\n'
            << "header = \"Content-Type: application/json\"\n"
            << "data-binary = " << curl_quote("@" + request.string()) << '\n'
            << "output = " << curl_quote(response.string()) << '\n'
            << "fail-with-body\nmax-time = 60\nsilent\nshow-error\n";
    }
    fs::permissions(config, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace);
    const std::string command = "curl --config " + shell_quote_local(config.string()) + " >/dev/null 2>&1";
    const int status = std::system(command.c_str());
    if (status != 0 || !fs::exists(response)) throw std::runtime_error("El proveedor LLM no respondió a la solicitud.");
    Json envelope = Json::parse([&] { std::ifstream in(response); std::ostringstream data; data << in.rdbuf(); return data.str(); }());
    const Json* choices = envelope.find("choices");
    if (!choices || !choices->is_array() || choices->as_array().empty()) throw std::runtime_error("Respuesta LLM sin choices.");
    const Json* message = choices->as_array().front().find("message");
    if (!message) throw std::runtime_error("Respuesta LLM sin message.");
    const Json* content = message->find("content");
    if (!content || !content->is_string()) throw std::runtime_error("Respuesta LLM sin contenido de texto.");
    Story story = Story::from_json(Json::parse(strip_fences(content->string_value())));
    story.topic = topic; story.style = style; story.voice = voice;
    story.validate_short();
    return story;
}
}

GenerationResult generate_stories(int count, const std::string& topic, const std::string& style, const std::string& voice) {
    if (count < 1) throw std::runtime_error("count debe ser mayor que cero.");
    GenerationResult result;
    if (!env("OPENAI_API_KEY").empty()) {
        try {
            for (int i = 0; i < count; ++i) result.stories.push_back(request_one(topic, style, voice, i));
            result.provider = "LLM compatible";
            return result;
        } catch (const std::exception& error) {
            result.stories.clear();
            result.provider = std::string("respaldo local; ") + error.what();
        }
    } else result.provider = "plantillas locales (sin OPENAI_API_KEY)";
    for (int i = 0; i < count; ++i) result.stories.push_back(template_story(i, topic, style, voice));
    return result;
}

} // namespace shorts_factory
