#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace shorts_factory {

// Render a real-time 3D scene to an H.264 segment using an offscreen GLFW context.
// If no display is available, the CLI launches itself under xvfb-run.
void render_3d_segment(const std::string& visual_prompt,
                       const std::filesystem::path& output_video,
                       double duration_seconds,
                       std::uint32_t seed = 1);

} // namespace shorts_factory
