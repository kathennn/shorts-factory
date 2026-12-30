#include "shorts_factory/scene3d.hpp"
#include <filesystem>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
    try {
        const std::filesystem::path output = argc > 1 ? argv[1] : "shorts-factory-3d-test.mp4";
        shorts_factory::render_3d_segment("lighthouse over ocean, glowing rotating beacon", output, 1.0, 17);
        if (!std::filesystem::exists(output) || std::filesystem::file_size(output) < 10000) {
            throw std::runtime_error("El segmento MP4 OpenGL no se creó o es demasiado pequeño.");
        }
        std::cout << "Prueba OpenGL 3D correcta: " << output << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FALLO 3D: " << error.what() << '\n';
        return 1;
    }
}
