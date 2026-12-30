#include "shorts_factory/engine.hpp"
#include "shorts_factory/scene3d.hpp"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <cmath>
#include <functional>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace shorts_factory {
namespace {
constexpr int kWidth = 1080;
constexpr int kHeight = 1920;
constexpr int kFps = 30;
constexpr double kSeconds = 15.0;

std::string shell_quote(const std::string& value) {
    std::string out = "'";
    for (char c : value) {
        if (c == '\'') out += "'\\''";
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}

void run(const std::string& command) {
    const int status = std::system(command.c_str());
    if (status != 0) throw std::runtime_error("Falló el comando externo: " + command.substr(0, std::min<std::size_t>(command.size(), 180)));
}

std::string capture(const std::string& command) {
    std::string output;
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) throw std::runtime_error("No se pudo iniciar el comando externo.");
    std::array<char, 512> buffer{};
    while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe)) output += buffer.data();
    const int status = pclose(pipe);
    if (status != 0) throw std::runtime_error("Falló la consulta de duración de audio.");
    return output;
}

double media_seconds(const fs::path& path) {
    const std::string command = "ffprobe -v error -show_entries format=duration -of default=noprint_wrappers=1:nokey=1 " + shell_quote(path.string());
    return std::stod(capture(command));
}

std::string slug(std::string text) {
    const std::array<std::pair<std::string, std::string>, 10> replacements{{
        {"á", "a"}, {"é", "e"}, {"í", "i"}, {"ó", "o"}, {"ú", "u"},
        {"ñ", "n"}, {"ü", "u"}, {"Á", "a"}, {"É", "e"}, {"Í", "i"}
    }};
    for (const auto& [from, to] : replacements) {
        std::size_t at = 0;
        while ((at = text.find(from, at)) != std::string::npos) { text.replace(at, from.size(), to); at += to.size(); }
    }
    std::string out;
    bool dash = false;
    for (unsigned char c : text) {
        if (std::isalnum(c)) { out.push_back(static_cast<char>(std::tolower(c))); dash = false; }
        else if (!dash && !out.empty()) { out.push_back('-'); dash = true; }
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    if (out.empty()) out = "short";
    if (out.size() > 64) out.resize(64);
    return out;
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool has(const std::string& text, std::initializer_list<const char*> terms) {
    const std::string p = lower(text);
    for (const char* term : terms) if (p.find(term) != std::string::npos) return true;
    return false;
}

cv::Vec3b mix(cv::Vec3b a, cv::Vec3b b, double amount) {
    return cv::Vec3b(
        static_cast<unsigned char>(a[0] * (1.0 - amount) + b[0] * amount),
        static_cast<unsigned char>(a[1] * (1.0 - amount) + b[1] * amount),
        static_cast<unsigned char>(a[2] * (1.0 - amount) + b[2] * amount));
}

void generate_scene(const std::string& prompt, const fs::path& output, std::uint32_t seed) {
    cv::Vec3b top(42, 18, 8), bottom(62, 28, 12), glow(177, 168, 104);
    if (has(prompt, {"snow", "ice", "cold", "blue", "winter"})) { top = {48, 21, 12}; bottom = {121, 82, 41}; glow = {232, 208, 143}; }
    else if (has(prompt, {"ocean", "sea", "ship", "island", "lighthouse", "coast", "faro"})) { top = {42, 18, 5}; bottom = {91, 66, 13}; glow = {177, 163, 56}; }
    else if (has(prompt, {"letter", "mailbox", "street", "train", "platform", "buzon"})) { top = {42, 20, 30}; bottom = {62, 46, 105}; glow = {92, 144, 237}; }
    else if (has(prompt, {"sunset", "dusk", "warm", "cottage", "gold"})) { top = {48, 22, 25}; bottom = {63, 60, 125}; glow = {87, 170, 242}; }

    cv::Mat image(kHeight, kWidth, CV_8UC3);
    for (int y = 0; y < kHeight; ++y) {
        const double t = static_cast<double>(y) / (kHeight - 1);
        const cv::Vec3b color = mix(top, bottom, t);
        for (int x = 0; x < kWidth; ++x) image.at<cv::Vec3b>(y, x) = color;
    }
    std::mt19937 rng(seed ^ static_cast<std::uint32_t>(std::hash<std::string>{}(prompt)));
    std::uniform_int_distribution<int> star_x(20, kWidth - 20), star_y(20, static_cast<int>(kHeight * .70)), star_r(1, 4), star_b(150, 255);
    for (int i = 0; i < 105; ++i) {
        const int x = star_x(rng), y = star_y(rng), radius = star_r(rng), b = star_b(rng);
        cv::circle(image, {x, y}, radius, cv::Scalar(b, b, b), cv::FILLED, cv::LINE_AA);
    }
    cv::circle(image, {static_cast<int>(kWidth*.78), static_cast<int>(kHeight*.18)}, 68, cv::Scalar(glow[0], glow[1], glow[2]), cv::FILLED, cv::LINE_AA);
    cv::Mat halo(image.size(), image.type(), cv::Scalar::all(0));
    cv::circle(halo, {static_cast<int>(kWidth*.55), static_cast<int>(kHeight*.44)}, 265,
               cv::Scalar(glow[0], glow[1], glow[2]), cv::FILLED, cv::LINE_AA);
    cv::GaussianBlur(halo, halo, {0, 0}, 105);
    cv::addWeighted(image, 1.0, halo, .20, 0.0, image);

    const int horizon = static_cast<int>(kHeight * .68);
    std::vector<cv::Point> far{{0, horizon}, {0, 1050}, {180, 940}, {360, 1045}, {545, 900}, {760, 1030}, {930, 930}, {kWidth, 1040}, {kWidth, kHeight}, {0, kHeight}};
    cv::fillPoly(image, std::vector<std::vector<cv::Point>>{far}, cv::Scalar(48, 24, 15), cv::LINE_AA);
    std::vector<cv::Point> foreground{{0, 1390}, {230, 1260}, {500, 1370}, {760, 1220}, {kWidth, 1350}, {kWidth, kHeight}, {0, kHeight}};
    cv::fillPoly(image, std::vector<std::vector<cv::Point>>{foreground}, cv::Scalar(25, 15, 8), cv::LINE_AA);

    if (has(prompt, {"lighthouse", "faro"})) {
        const int x = static_cast<int>(kWidth * .55), base = static_cast<int>(kHeight * .76);
        cv::Mat beam(image.size(), image.type(), cv::Scalar::all(0));
        cv::fillPoly(beam, std::vector<std::vector<cv::Point>>{{{x-12, base-520}, {kWidth, base-820}, {kWidth, base-330}, {x+24, base-470}}}, cv::Scalar(105, 205, 245), cv::LINE_AA);
        cv::GaussianBlur(beam, beam, {0, 0}, 22);
        cv::addWeighted(image, 1.0, beam, .26, 0.0, image);
        cv::fillPoly(image, std::vector<std::vector<cv::Point>>{{{x-88, base}, {x-54, base-500}, {x+54, base-500}, {x+88, base}}}, cv::Scalar(197, 199, 207), cv::LINE_AA);
        cv::rectangle(image, {x-75, base-478}, {x+75, base-445}, cv::Scalar(50, 48, 47), cv::FILLED);
        cv::rectangle(image, {x-63, base-405}, {x+63, base-345}, cv::Scalar(94, 209, 255), cv::FILLED);
        cv::fillPoly(image, std::vector<std::vector<cv::Point>>{{{x-110, base-500}, {x, base-590}, {x+110, base-500}}}, cv::Scalar(49, 44, 42), cv::LINE_AA);
        cv::rectangle(image, {x-12, base-242}, {x+12, base-175}, cv::Scalar(85, 220, 255), cv::FILLED);
    } else if (has(prompt, {"elevator", "ascensor", "corridor"})) {
        const int x0 = static_cast<int>(kWidth*.22), x1 = static_cast<int>(kWidth*.78);
        cv::rectangle(image, {x0, 540}, {x1, 1450}, cv::Scalar(64, 43, 34), 9, cv::LINE_AA);
        cv::line(image, {kWidth/2, 550}, {kWidth/2, 1448}, cv::Scalar(161, 148, 132), 5, cv::LINE_AA);
        cv::rectangle(image, {875, 810}, {968, 1180}, cv::Scalar(22, 18, 11), cv::FILLED, cv::LINE_AA);
        for (int i = 0; i < 5; ++i) cv::circle(image, {920, 850 + i*55}, 11, cv::Scalar(145, 199, 255), cv::FILLED, cv::LINE_AA);
    } else if (has(prompt, {"mailbox", "letter", "buzon"})) {
        const int x = 610, y = 1000;
        cv::rectangle(image, {x-160, y-140}, {x+160, y+190}, cv::Scalar(69, 55, 183), cv::FILLED, cv::LINE_AA);
        cv::ellipse(image, {x, y-110}, {160, 48}, 0, 180, 360, cv::Scalar(82, 70, 214), cv::FILLED, cv::LINE_AA);
        cv::rectangle(image, {x-115, y-55}, {x+115, y-20}, cv::Scalar(31, 29, 48), cv::FILLED);
        cv::rectangle(image, {x-18, y+190}, {x+18, y+520}, cv::Scalar(52, 59, 86), cv::FILLED);
        cv::rectangle(image, {x-75, y+65}, {x+130, y+185}, cv::Scalar(179, 219, 246), cv::FILLED, cv::LINE_AA);
        cv::line(image, {x-75, y+65}, {x+30, y+135}, cv::Scalar(129, 169, 203), 5, cv::LINE_AA);
        cv::line(image, {x+130, y+65}, {x+30, y+135}, cv::Scalar(129, 169, 203), 5, cv::LINE_AA);
    } else if (has(prompt, {"ship", "sailor", "ocean", "sea", "island"})) {
        for (int i = 0; i < 12; ++i) cv::ellipse(image, {560, 1400 + i*30}, {250 + i*24, 30}, 0, 180, 360, cv::Scalar(116, 175, 84), 4, cv::LINE_AA);
        cv::fillPoly(image, std::vector<std::vector<cv::Point>>{{{350, 1270}, {790, 1270}, {735, 1365}, {405, 1365}}}, cv::Scalar(26, 23, 18), cv::LINE_AA);
        cv::rectangle(image, {540, 930}, {580, 1270}, cv::Scalar(30, 25, 19), cv::FILLED);
        cv::fillPoly(image, std::vector<std::vector<cv::Point>>{{{535, 950}, {535, 1245}, {390, 1190}}}, cv::Scalar(202, 211, 219), cv::LINE_AA);
        cv::fillPoly(image, std::vector<std::vector<cv::Point>>{{{585, 980}, {585, 1245}, {710, 1190}}}, cv::Scalar(176, 192, 196), cv::LINE_AA);
    } else if (has(prompt, {"train", "platform"})) {
        cv::line(image, {540, 800}, {180, kHeight}, cv::Scalar(136, 153, 189), 10, cv::LINE_AA);
        cv::line(image, {540, 800}, {900, kHeight}, cv::Scalar(136, 153, 189), 10, cv::LINE_AA);
        cv::rectangle(image, {230, 1120}, {850, 1300}, cv::Scalar(42, 36, 26), cv::FILLED);
        for (int i = 0; i < 5; ++i) cv::rectangle(image, {270 + i*112, 1150}, {325 + i*112, 1220}, cv::Scalar(102, 194, 247), cv::FILLED);
    } else {
        const int cx = 560, cy = 1050;
        cv::circle(image, {cx, cy-260}, 130, cv::Scalar(85, 145, 235), cv::FILLED, cv::LINE_AA);
        cv::circle(image, {cx, cy-80}, 55, cv::Scalar(27, 23, 16), cv::FILLED, cv::LINE_AA);
        cv::fillPoly(image, std::vector<std::vector<cv::Point>>{{{cx-105, cy+235}, {cx-70, cy-35}, {cx+70, cy-35}, {cx+110, cy+235}}}, cv::Scalar(23, 19, 14), cv::LINE_AA);
        cv::line(image, {cx-42, cy+10}, {cx-180, cy+95}, cv::Scalar(23, 19, 14), 36, cv::LINE_AA);
        cv::line(image, {cx+42, cy+10}, {cx+175, cy+85}, cv::Scalar(23, 19, 14), 36, cv::LINE_AA);
    }

    cv::Mat shade(image.size(), image.type(), cv::Scalar(0, 0, 0));
    cv::rectangle(shade, {0, 1320}, {kWidth, kHeight}, cv::Scalar(20, 10, 3), cv::FILLED);
    cv::addWeighted(image, 1.0, shade, .44, 0.0, image);
    fs::create_directories(output.parent_path());
    if (!cv::imwrite(output.string(), image)) throw std::runtime_error("No se pudo guardar la imagen de escena: " + output.string());
}

void fit_image(const fs::path& source, const fs::path& output) {
    cv::Mat image = cv::imread(source.string(), cv::IMREAD_COLOR);
    if (image.empty()) throw std::runtime_error("No se pudo abrir imagen: " + source.string());
    const double scale = std::max(static_cast<double>(kWidth) / image.cols, static_cast<double>(kHeight) / image.rows);
    cv::Mat resized;
    cv::resize(image, resized, {static_cast<int>(std::ceil(image.cols*scale)), static_cast<int>(std::ceil(image.rows*scale))}, 0, 0, cv::INTER_LANCZOS4);
    const int left = (resized.cols-kWidth)/2, top = (resized.rows-kHeight)/2;
    cv::Mat cropped = resized(cv::Rect(left, top, kWidth, kHeight));
    fs::create_directories(output.parent_path());
    if (!cv::imwrite(output.string(), cropped)) throw std::runtime_error("No se pudo guardar imagen ajustada.");
}

void render_motion(const fs::path& image, const fs::path& output, double duration, std::size_t index) {
    const int frames = std::max(1, static_cast<int>(std::lround(duration * kFps)));
    const int direction = index % 2 == 0 ? 1 : -1;
    std::ostringstream vf;
    vf << "zoompan=z='1+0.055*on/" << std::max(1, frames-1) << "':x='iw/2-(iw/zoom/2)+" << direction
       << "*10*sin(on/36)':y='ih/2-(ih/zoom/2)+" << -direction << "*12*sin(on/43)':d=" << frames
       << ":s=" << kWidth << "x" << kHeight << ":fps=" << kFps << ",format=yuv420p";
    std::ostringstream cmd;
    cmd << "ffmpeg -hide_banner -loglevel error -y -loop 1 -framerate 1 -i " << shell_quote(image.string())
        << " -vf " << shell_quote(vf.str()) << " -t " << std::fixed << std::setprecision(5) << duration
        << " -an -c:v libx264 -preset ultrafast -crf 20 -pix_fmt yuv420p " << shell_quote(output.string());
    run(cmd.str());
}

std::string ass_time(double seconds) {
    const int cs = std::max(0, static_cast<int>(std::lround(seconds * 100.0)));
    const int h = cs / 360000, m = (cs / 6000) % 60, s = (cs / 100) % 60, c = cs % 100;
    std::ostringstream out;
    out << h << ':' << std::setw(2) << std::setfill('0') << m << ':' << std::setw(2) << s << '.' << std::setw(2) << c;
    return out.str();
}

std::string ass_escape(std::string s) {
    std::string out;
    for (char c : s) {
        if (c == '{' || c == '}') out.push_back(' ');
        else if (c == '\\') out.push_back('/');
        else if (c != '\n' && c != '\r') out.push_back(c);
    }
    return out;
}

void write_ass(const Story& story, const fs::path& path) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("No se pudo crear el archivo ASS.");
    out << "[Script Info]\nScriptType: v4.00+\nPlayResX: 1080\nPlayResY: 1920\nScaledBorderAndShadow: yes\nWrapStyle: 2\n\n"
        << "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
        << "Style: Default,DejaVu Sans,63,&H0000DFFF,&H00FFFFFF,&HCC050914,&H99000000,-1,0,0,0,100,100,0,0,1,5,2,2,70,70,330,1\n\n"
        << "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
    double scene_start = 0.0;
    for (const Scene& scene : story.scenes) {
        std::istringstream words_in(scene.narration);
        std::vector<std::string> words;
        std::string word;
        while (words_in >> word) words.push_back(word);
        std::vector<std::vector<std::string>> groups;
        for (std::size_t i = 0; i < words.size(); i += 5) {
            const std::size_t end = std::min(words.size(), i + 5);
            groups.emplace_back(words.begin()+static_cast<std::ptrdiff_t>(i), words.begin()+static_cast<std::ptrdiff_t>(end));
        }
        std::vector<int> weights;
        int total_weight = 0;
        for (const auto& group : groups) {
            int weight = 0;
            for (const std::string& w : group) {
                const int chars = static_cast<int>(std::count_if(w.begin(), w.end(), [](unsigned char c) { return std::isalnum(c); }));
                weight += std::max(1, chars);
            }
            weights.push_back(weight); total_weight += weight;
        }
        double cursor = scene_start;
        for (std::size_t i = 0; i < groups.size(); ++i) {
            const double span = scene.duration_sec * weights[i] / std::max(1, total_weight);
            const double end = cursor + span;
            int group_chars = 0;
            std::vector<int> char_weights;
            for (const std::string& w : groups[i]) {
                int chars = static_cast<int>(std::count_if(w.begin(), w.end(), [](unsigned char c) { return std::isalnum(c); }));
                chars = std::max(1, chars); char_weights.push_back(chars); group_chars += chars;
            }
            std::ostringstream caption;
            for (std::size_t j = 0; j < groups[i].size(); ++j) {
                if (j) caption << ' ';
                const int kf = std::max(1, static_cast<int>(std::lround(span * 100.0 * char_weights[j] / std::max(1, group_chars))));
                caption << "{\\kf" << kf << "}" << ass_escape(groups[i][j]);
            }
            out << "Dialogue: 0," << ass_time(cursor) << ',' << ass_time(end) << ",Default,,0,0,0,," << caption.str() << '\n';
            cursor = end;
        }
        scene_start += scene.duration_sec;
    }
}

void write_u16(std::ofstream& out, std::uint16_t value) {
    const char bytes[2] = {static_cast<char>(value & 0xff), static_cast<char>((value >> 8) & 0xff)};
    out.write(bytes, 2);
}
void write_u32(std::ofstream& out, std::uint32_t value) {
    const char bytes[4] = {static_cast<char>(value & 0xff), static_cast<char>((value >> 8) & 0xff), static_cast<char>((value >> 16) & 0xff), static_cast<char>((value >> 24) & 0xff)};
    out.write(bytes, 4);
}

void write_music_bed(const fs::path& path, double duration, std::uint32_t seed, std::size_t scene_count) {
    constexpr int rate = 48000;
    const std::uint32_t frames = static_cast<std::uint32_t>(std::lround(duration * rate));
    const std::uint32_t data_bytes = frames * 2U * 2U;
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("No se pudo crear la pista musical.");
    out.write("RIFF", 4); write_u32(out, 36U + data_bytes); out.write("WAVEfmt ", 8);
    write_u32(out, 16); write_u16(out, 1); write_u16(out, 2); write_u32(out, rate);
    write_u32(out, rate * 4); write_u16(out, 4); write_u16(out, 16); out.write("data", 4); write_u32(out, data_bytes);
    const std::array<std::array<double, 3>, 3> chords{{{{110.0, 164.81, 220.0}}, {{98.0, 146.83, 196.0}}, {{130.81, 196.0, 261.63}}}};
    std::mt19937 rng(seed); std::normal_distribution<double> noise(0.0, 1.0);
    for (std::uint32_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / rate;
        const std::size_t bar = static_cast<std::size_t>(t / 3.0) % chords.size();
        double pad = 0.0;
        for (double hz : chords[bar]) pad += std::sin(2.0 * M_PI * hz * t);
        pad /= 3.0;
        const double beat_phase = std::fmod(t, 60.0 / 96.0);
        const double kick_env = std::exp(-beat_phase * 30.0);
        const double kick = std::sin(2.0 * M_PI * (64.0 - 22.0 * beat_phase / (60.0/96.0)) * beat_phase) * kick_env;
        double whoosh = 0.0;
        for (std::size_t s = 1; s < scene_count; ++s) {
            const double boundary = duration * static_cast<double>(s) / scene_count;
            const double delta = std::abs(t-boundary);
            if (delta < .23) whoosh += noise(rng) * .018 * std::pow(std::sin(M_PI * (1.0 - delta/.23)), 2.0);
        }
        const double fade_in = std::min(1.0, t/.35), fade_out = std::min(1.0, (duration-t)/.7);
        const double music = (0.085 * pad * (0.56 + 0.44 * std::pow(std::sin(2*M_PI*.16*t), 2.0)) + .08*kick + whoosh) * fade_in * fade_out;
        const auto sample = static_cast<std::int16_t>(std::clamp(music, -.32, .32) * 32767.0);
        write_u16(out, static_cast<std::uint16_t>(sample));
        write_u16(out, static_cast<std::uint16_t>(static_cast<std::int16_t>(sample * .97)));
    }
}

void make_exact_audio(const fs::path& source, const fs::path& output, double duration) {
    const double actual = std::max(.1, media_seconds(source));
    const double factor = std::clamp(actual / duration, .78, 1.8);
    std::ostringstream cmd;
    cmd << "ffmpeg -hide_banner -loglevel error -y -i " << shell_quote(source.string())
        << " -af " << shell_quote("atempo=" + std::to_string(factor) + ",apad,atrim=duration=" + std::to_string(duration) + ",asetpts=N/SR/TB")
        << " -ar 48000 -ac 2 -c:a pcm_s16le " << shell_quote(output.string());
    run(cmd.str());
}

void write_text(const fs::path& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("No se pudo escribir " + path.string());
    out << content;
}
}

std::filesystem::path render_story(Story story, const fs::path& output_dir, const fs::path& assets_root,
                                   const std::optional<std::string>& voice_override, std::uint32_t seed) {
    story.normalize_durations(kSeconds);
    story.validate_short();
    fs::create_directories(output_dir);
    const std::string name = slug(story.title);
    const fs::path final_path = fs::absolute(output_dir / (name + ".mp4"));
    const fs::path workdir = fs::absolute(output_dir / (".work-" + name));
    std::error_code ec;
    fs::remove_all(workdir, ec);
    fs::create_directories(workdir);
    try {
        std::vector<fs::path> video_parts;
        std::vector<fs::path> audio_parts;
        for (std::size_t i = 0; i < story.scenes.size(); ++i) {
            const Scene& scene = story.scenes[i];
            std::ostringstream stem; stem << "scene_" << std::setw(2) << std::setfill('0') << i+1;
            const fs::path png = workdir / (stem.str() + ".png");
            const fs::path video = workdir / (stem.str() + ".mp4");
            if (scene.image.empty() && story.visual_mode == "3d") {
                render_3d_segment(scene.visual_prompt, video, scene.duration_sec, seed + static_cast<std::uint32_t>(i));
            } else {
                if (scene.image.empty()) generate_scene(scene.visual_prompt, png, seed + static_cast<std::uint32_t>(i));
                else {
                fs::path src(scene.image);
                if (src.is_relative()) src = (assets_root.empty() ? fs::current_path() : assets_root) / src;
                if (!fs::exists(src)) throw std::runtime_error("No existe la imagen de escena: " + src.string());
                fit_image(src, png);
                }
                render_motion(png, video, scene.duration_sec, i);
            }
            video_parts.push_back(video);

            const fs::path tts = workdir / (stem.str() + "_tts.mp3");
            const fs::path voice = workdir / (stem.str() + "_voice.wav");
            std::ostringstream tts_cmd;
            tts_cmd << "edge-tts --text " << shell_quote(scene.narration) << " --voice "
                    << shell_quote(voice_override.value_or(story.voice)) << " --write-media " << shell_quote(tts.string());
            run(tts_cmd.str());
            make_exact_audio(tts, voice, scene.duration_sec);
            audio_parts.push_back(voice);
        }

        const fs::path concat_video_list = workdir / "video_concat.txt";
        std::ostringstream video_list;
        for (const fs::path& part : video_parts) video_list << "file '" << part.filename().string() << "'\n";
        write_text(concat_video_list, video_list.str());
        const fs::path silent_video = workdir / "silent.mp4";
        run("cd " + shell_quote(workdir.string()) + " && ffmpeg -hide_banner -loglevel error -y -f concat -safe 0 -i video_concat.txt -c copy " + shell_quote(silent_video.string()));

        const fs::path concat_audio_list = workdir / "audio_concat.txt";
        std::ostringstream audio_list;
        for (const fs::path& part : audio_parts) audio_list << "file '" << part.filename().string() << "'\n";
        write_text(concat_audio_list, audio_list.str());
        const fs::path voice_audio = workdir / "voice.wav";
        run("cd " + shell_quote(workdir.string()) + " && ffmpeg -hide_banner -loglevel error -y -f concat -safe 0 -i audio_concat.txt -c copy " + shell_quote(voice_audio.string()));

        const fs::path music = workdir / "music_sfx.wav";
        write_music_bed(music, kSeconds, seed, story.scenes.size());
        const fs::path mixed = workdir / "mix.m4a";
        run("ffmpeg -hide_banner -loglevel error -y -i " + shell_quote(voice_audio.string()) + " -i " + shell_quote(music.string()) +
            " -filter_complex '[0:a]volume=1.0[v];[1:a]volume=0.70[m];[v][m]amix=inputs=2:duration=first:dropout_transition=0,alimiter=limit=0.94[a]' -map '[a]' -t 15 -c:a aac -b:a 192k " + shell_quote(mixed.string()));

        const fs::path ass = workdir / "captions.ass";
        write_ass(story, ass);
        const fs::path temp = workdir / "final.mp4";
        run("cd " + shell_quote(workdir.string()) + " && ffmpeg -hide_banner -loglevel error -y -i " + shell_quote(silent_video.string()) + " -i " + shell_quote(mixed.string()) +
            " -vf 'ass=captions.ass' -map 0:v:0 -map 1:a:0 -t 15 -c:v libx264 -preset medium -crf 19 -pix_fmt yuv420p -c:a copy -movflags +faststart " + shell_quote(temp.string()));
        fs::copy_file(temp, final_path, fs::copy_options::overwrite_existing);
        write_text(output_dir / (name + ".json"), story.to_json().dump(2) + "\n");
        fs::copy_file(ass, output_dir / (name + ".ass"), fs::copy_options::overwrite_existing);
        fs::remove_all(workdir, ec);
        return final_path;
    } catch (...) {
        fs::remove_all(workdir, ec);
        throw;
    }
}

} // namespace shorts_factory
