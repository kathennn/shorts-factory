#include "shorts_factory/engine.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using shorts_factory::Json;
using shorts_factory::Story;

namespace {
struct Options {
    std::string command;
    std::vector<std::string> positional;
    std::string output = "output";
    std::string queue = "queue";
    std::string topic = "microficción";
    std::string style = "cinematográfico, vertical, alto contraste";
    std::optional<std::string> voice;
    int count = 1;
    int poll_seconds = 30;
    unsigned seed = 41;
    bool once = false;
};

std::string read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("No se pudo leer el manifiesto: " + path.string());
    std::ostringstream content; content << in.rdbuf(); return content.str();
}
std::string shell_quote(const std::string& value) {
    std::string out = "'";
    for (char c : value) {
        if (c == '\'') out += "'\\''";
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}
int relaunch_headless(int argc, char** argv) {
    const char* display = std::getenv("DISPLAY");
    if (argc < 2 || (display && *display) || std::getenv("SHORTS_FACTORY_XVFB_ACTIVE")) return -1;
    const std::string command = argv[1];
    if (command == "--help" || command == "-h" || command == "--self-test" || command == "voices") return -1;
    if (std::system("command -v xvfb-run >/dev/null 2>&1") != 0) return -1;
    std::ostringstream wrapped;
    wrapped << "env SHORTS_FACTORY_XVFB_ACTIVE=1 LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a";
    for (int i=0; i<argc; ++i) wrapped << ' ' << shell_quote(argv[i]);
    return std::system(wrapped.str().c_str()) == 0 ? 0 : 1;
}
void write_file(const fs::path& path, const std::string& content) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("No se pudo escribir: " + path.string());
    out << content;
}
std::string slug(std::string text) {
    const std::vector<std::pair<std::string, std::string>> repl{{"á","a"},{"é","e"},{"í","i"},{"ó","o"},{"ú","u"},{"ñ","n"},{"ü","u"},{"Á","a"},{"É","e"},{"Í","i"},{"Ó","o"},{"Ú","u"},{"Ñ","n"}};
    for (const auto& [from,to] : repl) {
        std::size_t at=0; while ((at=text.find(from,at))!=std::string::npos) { text.replace(at,from.size(),to); at+=to.size(); }
    }
    std::string out; bool dash=false;
    for (unsigned char c : text) {
        if (std::isalnum(c)) { out.push_back(static_cast<char>(std::tolower(c))); dash=false; }
        else if (!dash && !out.empty()) { out.push_back('-'); dash=true; }
    }
    while (!out.empty() && out.back()=='-') out.pop_back();
    return out.empty() ? "short" : out.substr(0,64);
}

std::vector<Story> parse_stories(const Json& payload) {
    std::vector<Story> stories;
    const Json* rows = payload.find("stories");
    if (rows && rows->is_array()) {
        for (const Json& row : rows->as_array()) stories.push_back(Story::from_json(row));
    } else if (payload.is_array()) {
        for (const Json& row : payload.as_array()) stories.push_back(Story::from_json(row));
    } else stories.push_back(Story::from_json(payload));
    return stories;
}

std::vector<fs::path> manifest_paths(const fs::path& source) {
    std::vector<fs::path> paths;
    if (fs::is_regular_file(source)) {
        if (source.extension() != ".json") throw std::runtime_error("El manifiesto debe tener extensión .json.");
        paths.push_back(source);
    } else if (fs::is_directory(source)) {
        for (const auto& item : fs::directory_iterator(source)) {
            if (item.is_regular_file() && item.path().extension() == ".json") paths.push_back(item.path());
        }
        std::sort(paths.begin(), paths.end());
    } else throw std::runtime_error("No existe el origen: " + source.string());
    return paths;
}

int render_manifest(const fs::path& path, const fs::path& output, const std::optional<std::string>& voice, unsigned seed) {
    auto stories = parse_stories(Json::parse(read_file(path)));
    std::set<std::string> names;
    for (std::size_t i=0; i<stories.size(); ++i) {
        std::string name = slug(stories[i].title);
        if (!names.insert(name).second) stories[i].title += " — variante " + std::to_string(i+1);
        const auto result = shorts_factory::render_story(stories[i], output, path.parent_path(), voice, seed + static_cast<unsigned>(i));
        std::cout << "MP4 listo: " << result << '\n';
    }
    return static_cast<int>(stories.size());
}

int cmd_generate(const Options& options) {
    const std::string voice = options.voice.value_or("es-ES-ElviraNeural");
    const auto generated = shorts_factory::generate_stories(options.count, options.topic, options.style, voice);
    std::cout << "Generación: " << generated.provider << '\n';
    fs::create_directories(options.output);
    std::set<std::string> names;
    for (std::size_t i=0; i<generated.stories.size(); ++i) {
        Story story = generated.stories[i];
        if (!names.insert(slug(story.title)).second) {
            story.title += " — variante " + std::to_string(i+1);
            names.insert(slug(story.title));
        }
        const fs::path manifest = fs::path(options.output) / (slug(story.title) + ".json");
        write_file(manifest, story.to_json().dump(2) + "\n");
        const auto result = shorts_factory::render_story(story, options.output, fs::path(options.output), voice, options.seed + static_cast<unsigned>(i));
        std::cout << "MP4 listo: " << result << '\n';
    }
    return 0;
}
int cmd_render(const Options& options) {
    if (options.positional.empty()) throw std::runtime_error("Uso: shorts-factory render MANIFEST.json [--output DIR]");
    render_manifest(fs::absolute(options.positional.front()), options.output, options.voice, options.seed);
    return 0;
}
int cmd_batch(const Options& options) {
    if (options.positional.empty()) throw std::runtime_error("Uso: shorts-factory batch PATH [--output DIR]");
    const fs::path source = fs::absolute(options.positional.front());
    const auto paths = manifest_paths(source);
    int good=0, bad=0;
    for (std::size_t i=0; i<paths.size(); ++i) {
        try { good += render_manifest(paths[i], fs::absolute(options.output), options.voice, options.seed + static_cast<unsigned>(i)); }
        catch (const std::exception& error) { ++bad; std::cerr << "ERROR " << paths[i].filename().string() << ": " << error.what() << '\n'; }
    }
    std::cout << "Lote terminado: " << good << " correcto(s), " << bad << " manifiesto(s) con error.\n";
    return bad ? 1 : 0;
}
std::pair<int,int> process_queue(const Options& options) {
    const fs::path queue = fs::absolute(options.queue);
    const fs::path output = fs::absolute(options.output);
    const fs::path processed = queue / "processed", failed = queue / "failed";
    fs::create_directories(processed); fs::create_directories(failed);
    std::vector<fs::path> files;
    for (const auto& item : fs::directory_iterator(queue)) if (item.is_regular_file() && item.path().extension()==".json") files.push_back(item.path());
    std::sort(files.begin(), files.end());
    int good=0, errors=0;
    for (std::size_t i=0; i<files.size(); ++i) {
        const fs::path src = files[i];
        try {
            render_manifest(src, output, options.voice, options.seed + static_cast<unsigned>(i));
            fs::path dst = processed / src.filename();
            if (fs::exists(dst)) dst = processed / (src.stem().string()+"-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".json");
            fs::rename(src, dst); ++good;
        } catch (const std::exception& error) {
            std::cerr << "ERROR " << src.filename().string() << ": " << error.what() << '\n';
            fs::path dst = failed / src.filename();
            if (fs::exists(dst)) dst = failed / (src.stem().string()+"-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".json");
            std::error_code ec; fs::rename(src, dst, ec);
            write_file(failed / (dst.stem().string()+".error.txt"), std::string(error.what())+"\n"); ++errors;
        }
    }
    return {good, errors};
}
int cmd_worker(const Options& options) {
    fs::create_directories(options.queue);
    std::cout << "Worker activo. Cola: " << fs::absolute(options.queue) << " | salida: " << fs::absolute(options.output) << '\n';
    while (true) {
        const auto [good, errors] = process_queue(options);
        if (good || errors) std::cout << "Ciclo: " << good << " terminado(s), " << errors << " fallido(s).\n";
        else if (options.once) std::cout << "Cola vacía.\n";
        if (options.once) return errors ? 1 : 0;
        std::this_thread::sleep_for(std::chrono::seconds(std::max(2, options.poll_seconds)));
    }
}
void usage() {
    std::cout << "Shorts Factory C++20\n\n"
              << "  shorts-factory generate [--count N] [--topic TEXTO] [--style TEXTO] [--voice ID] [--output DIR]\n"
              << "  shorts-factory render MANIFEST.json [--output DIR] [--voice ID]\n"
              << "  shorts-factory batch PATH [--output DIR] [--voice ID]\n"
              << "  shorts-factory worker [--queue DIR] [--output DIR] [--poll-seconds N] [--once]\n"
              << "  shorts-factory voices | --self-test | --help\n";
}
Options parse_args(int argc, char** argv) {
    if (argc < 2) { usage(); std::exit(0); }
    Options options; options.command = argv[1];
    for (int i=2; i<argc; ++i) {
        const std::string arg = argv[i];
        auto take = [&](const char* flag) -> std::string {
            if (i+1 >= argc) throw std::runtime_error(std::string("Falta valor para ")+flag);
            return argv[++i];
        };
        if (arg=="--help" || arg=="-h") { usage(); std::exit(0); }
        else if (arg=="--count") options.count = std::stoi(take("--count"));
        else if (arg=="--topic") options.topic = take("--topic");
        else if (arg=="--style") options.style = take("--style");
        else if (arg=="--voice") options.voice = take("--voice");
        else if (arg=="--output" || arg=="--out") options.output = take(arg.c_str());
        else if (arg=="--queue") options.queue = take("--queue");
        else if (arg=="--poll-seconds") options.poll_seconds = std::stoi(take("--poll-seconds"));
        else if (arg=="--seed") options.seed = static_cast<unsigned>(std::stoul(take("--seed")));
        else if (arg=="--once") options.once = true;
        else if (!arg.empty() && arg[0]=='-') throw std::runtime_error("Opción desconocida: " + arg);
        else options.positional.push_back(arg);
    }
    return options;
}
}

int main(int argc, char** argv) {
    try {
        const int headless_result = relaunch_headless(argc, argv);
        if (headless_result >= 0) return headless_result;
        if (argc >= 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h")) { usage(); return 0; }
        if (argc >= 2 && std::string(argv[1]) == "--self-test") {
            const Json json = Json::parse("{\"mensaje\":\"hola\",\"numero\":15,\"ok\":true}");
            if (json.at("mensaje").string_value() != "hola" || json.at("numero").number_value() != 15 || !json.at("ok").bool_value()) return 2;
            const Json sample = Json::parse(R"({"title":"Prueba","idea":"Idea","scenes":[{"narration":"Una luz aparece.","visual_prompt":"lighthouse","duration_sec":5},{"narration":"El valle responde.","visual_prompt":"valley","duration_sec":5},{"narration":"Y alguien vuelve a casa.","visual_prompt":"cottage","duration_sec":5}]})");
            const Story story = Story::from_json(sample);
            if (story.scenes.size()!=3 || std::abs(story.scenes[0].duration_sec+story.scenes[1].duration_sec+story.scenes[2].duration_sec-15.0)>1e-6) return 3;
            std::cout << "Self-test C++ correcto.\n";
            return 0;
        }
        if (argc >= 2 && std::string(argv[1]) == "voices") {
            std::cout << "Voces gratuitas de Edge TTS (requieren conexión a Internet):\n"
                      << "  es-ES-ElviraNeural\n  es-ES-AlvaroNeural\n  es-ES-DaliaNeural\n  es-MX-DaliaNeural\n  es-MX-JorgeNeural\n";
            return 0;
        }
        Options options = parse_args(argc, argv);
        if (options.command=="generate") return cmd_generate(options);
        if (options.command=="render") return cmd_render(options);
        if (options.command=="batch") return cmd_batch(options);
        if (options.command=="worker") return cmd_worker(options);
        if (options.command=="voices") { std::cout << "Voces españolas gratuitas: es-ES-ElviraNeural, es-ES-AlvaroNeural, es-ES-DaliaNeural, es-MX-DaliaNeural, es-MX-JorgeNeural\n"; return 0; }
        usage(); return 2;
    } catch (const std::exception& error) {
        std::cerr << "ERROR: " << error.what() << '\n';
        return 1;
    }
}
