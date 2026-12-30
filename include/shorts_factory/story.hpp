#pragma once

#include "shorts_factory/json.hpp"
#include <string>
#include <vector>

namespace shorts_factory {

struct Scene {
    std::string narration;
    std::string visual_prompt;
    double duration_sec = 5.0;
    std::string image;
};

struct Story {
    std::string title = "Historia breve";
    std::string idea;
    std::string topic = "microficción";
    std::string style = "cinematográfico, vertical, alto contraste";
    std::string voice = "es-ES-ElviraNeural";
    std::string visual_mode = "3d";
    std::vector<Scene> scenes;
    Json metadata = Json::object();

    static Story from_json(const Json& value);
    Json to_json() const;
    void normalize_durations(double target = 15.0);
    void validate_short() const;
    std::string full_narration() const;
};

} // namespace shorts_factory
