#include "shorts_factory/story.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

int main(int argc, char** argv) {
    try {
        using namespace shorts_factory;
        const Json parsed = Json::parse("{\"mensaje\":\"canción\",\"duración\":15,\"ok\":true,\"lista\":[1,2]}");
        if (parsed.at("mensaje").string_value() != "canción") throw std::runtime_error("UTF-8 JSON falló.");
        if (parsed.at("duración").number_value() != 15.0 || !parsed.at("ok").bool_value()) throw std::runtime_error("Tipos JSON fallaron.");
        const Json roundtrip = Json::parse(parsed.dump(0));
        if (roundtrip.at("mensaje").string_value() != "canción") throw std::runtime_error("Round-trip JSON falló.");
        if (argc < 2) throw std::runtime_error("Falta ruta al manifiesto de ejemplo.");
        std::ifstream in(argv[1]);
        if (!in) throw std::runtime_error("No se pudo abrir el manifiesto.");
        std::ostringstream content; content << in.rdbuf();
        const Story story = Story::from_json(Json::parse(content.str()));
        story.validate_short();
        if (story.visual_mode != "3d") throw std::runtime_error("El manifiesto predeterminado no activa el render 3D.");
        const Story roundtrip_story = Story::from_json(story.to_json());
        if (roundtrip_story.visual_mode != "3d") throw std::runtime_error("visual_mode no sobrevive al round-trip JSON.");
        double duration = 0;
        for (const auto& scene : story.scenes) duration += scene.duration_sec;
        if (story.scenes.size() != 3 || std::abs(duration - 15.0) > 1e-8) throw std::runtime_error("Duración o número de escenas inesperado.");
        if (story.full_narration().empty()) throw std::runtime_error("Narración vacía.");
        std::cout << "Pruebas C++ correctas: JSON UTF-8, modo 3D, round-trip y manifiesto de 15 s.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FALLO: " << error.what() << '\n';
        return 1;
    }
}
