#pragma once

#include "shorts_factory/story.hpp"
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace shorts_factory {

struct GenerationResult {
    std::vector<Story> stories;
    std::string provider;
};

GenerationResult generate_stories(int count, const std::string& topic, const std::string& style, const std::string& voice);
std::filesystem::path render_story(Story story, const std::filesystem::path& output_dir,
                                   const std::filesystem::path& assets_root = {},
                                   const std::optional<std::string>& voice_override = std::nullopt,
                                   std::uint32_t seed = 41);

} // namespace shorts_factory
