#include "shorts_factory/scene3d.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <GL/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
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
constexpr int kRenderWidth = 540;
constexpr int kRenderHeight = 960;
constexpr int kFps = 30;
constexpr float kPi = 3.14159265358979323846f;

std::string shell_quote(const std::string& value) {
    std::string out = "'";
    for (char c : value) {
        if (c == '\'') out += "'\\''";
        else out.push_back(c);
    }
    out.push_back('\'');
    return out;
}
void run_command(const std::string& command) {
    if (std::system(command.c_str()) != 0) throw std::runtime_error("Falló la codificación del segmento OpenGL con FFmpeg.");
}
std::string lower_ascii(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}
bool has(const std::string& text, std::initializer_list<const char*> words) {
    const std::string p = lower_ascii(text);
    for (const char* word : words) if (p.find(word) != std::string::npos) return true;
    return false;
}

glm::vec3 scale_color(const glm::vec3& c, float s) { return glm::clamp(c * s, glm::vec3(0), glm::vec3(1)); }
void color(const glm::vec3& c) { glColor3f(c.r, c.g, c.b); }
void vertex(const glm::vec3& p) { glVertex3f(p.x, p.y, p.z); }

void draw_box(const glm::vec3& center, const glm::vec3& size, const glm::vec3& base) {
    const glm::vec3 h = size * .5f;
    const std::array<glm::vec3, 8> p{{
        center + glm::vec3(-h.x,-h.y,-h.z), center + glm::vec3(h.x,-h.y,-h.z),
        center + glm::vec3(h.x,h.y,-h.z), center + glm::vec3(-h.x,h.y,-h.z),
        center + glm::vec3(-h.x,-h.y,h.z), center + glm::vec3(h.x,-h.y,h.z),
        center + glm::vec3(h.x,h.y,h.z), center + glm::vec3(-h.x,h.y,h.z)
    }};
    const std::array<std::array<int,4>,6> faces{{{{0,1,2,3}},{{5,4,7,6}},{{4,0,3,7}},{{1,5,6,2}},{{3,2,6,7}},{{4,5,1,0}}}};
    const std::array<float,6> shade{{.82f,.65f,.72f,.95f,1.12f,.55f}};
    glBegin(GL_QUADS);
    for (std::size_t f=0; f<faces.size(); ++f) {
        color(scale_color(base, shade[f]));
        for (int idx : faces[f]) vertex(p[static_cast<std::size_t>(idx)]);
    }
    glEnd();
}

void draw_cylinder(const glm::vec3& origin, float bottom_radius, float top_radius, float height,
                   const glm::vec3& base, int segments = 32) {
    glBegin(GL_QUAD_STRIP);
    for (int i=0; i<=segments; ++i) {
        const float a = 2.0f*kPi*static_cast<float>(i)/segments;
        const float x = std::cos(a), z = std::sin(a);
        color(scale_color(base, .70f + .30f*(x*.5f+.5f)));
        vertex(origin + glm::vec3(x*bottom_radius, 0, z*bottom_radius));
        vertex(origin + glm::vec3(x*top_radius, height, z*top_radius));
    }
    glEnd();
    glBegin(GL_TRIANGLE_FAN);
    color(scale_color(base,.78f)); vertex(origin);
    for (int i=0; i<=segments; ++i) {
        const float a = -2.0f*kPi*static_cast<float>(i)/segments;
        vertex(origin + glm::vec3(std::cos(a)*bottom_radius,0,std::sin(a)*bottom_radius));
    }
    glEnd();
    glBegin(GL_TRIANGLE_FAN);
    color(scale_color(base,1.15f)); vertex(origin + glm::vec3(0,height,0));
    for (int i=0; i<=segments; ++i) {
        const float a = 2.0f*kPi*static_cast<float>(i)/segments;
        vertex(origin + glm::vec3(std::cos(a)*top_radius,height,std::sin(a)*top_radius));
    }
    glEnd();
}

void draw_sphere(const glm::vec3& center, float radius, const glm::vec3& base, int slices=24, int stacks=16) {
    for (int stack=0; stack<stacks; ++stack) {
        const float lat0 = -kPi/2 + kPi*static_cast<float>(stack)/stacks;
        const float lat1 = -kPi/2 + kPi*static_cast<float>(stack+1)/stacks;
        glBegin(GL_QUAD_STRIP);
        for (int slice=0; slice<=slices; ++slice) {
            const float lon=2*kPi*static_cast<float>(slice)/slices;
            for (float lat : {lat0,lat1}) {
                const glm::vec3 n(std::cos(lat)*std::cos(lon),std::sin(lat),std::cos(lat)*std::sin(lon));
                color(scale_color(base,.62f+.38f*std::max(0.0f,n.y*.7f+n.z*.3f)));
                vertex(center+n*radius);
            }
        }
        glEnd();
    }
}

void draw_ground(bool water, float time) {
    if (water) {
        glBegin(GL_QUADS);
        color({.035f,.17f,.24f}); vertex({-35,.03f,-30}); vertex({35,.03f,-30});
        color({.035f,.10f,.17f}); vertex({35,.03f,22}); vertex({-35,.03f,22});
        glEnd();
        glLineWidth(1.2f);
        for (int row=0; row<14; ++row) {
            const float z=-18.0f+row*2.8f;
            glBegin(GL_LINE_STRIP);
            glColor4f(.18f,.62f,.70f,.38f);
            for (int col=0; col<=32; ++col) {
                const float x=-18.0f+col*1.125f;
                const float y=.07f + .045f*std::sin(x*.45f+time*1.8f+row*.7f);
                glVertex3f(x,y,z);
            }
            glEnd();
        }
    } else {
        glBegin(GL_QUADS);
        color({.08f,.12f,.10f}); vertex({-35,-.12f,-30}); vertex({35,-.12f,-30});
        color({.035f,.055f,.06f}); vertex({35,-.12f,22}); vertex({-35,-.12f,22});
        glEnd();
    }
    // Distant mountain ridges add scale and a stable horizon.
    const std::array<glm::vec3,8> peaks{{{-14,2.4f,-9},{-10,4.1f,-10},{-6,2.8f,-9},{-2,4.8f,-11},{2,3.2f,-10},{7,5.0f,-12},{11,2.7f,-10},{15,4.2f,-11}}};
    glBegin(GL_TRIANGLE_STRIP);
    for (const auto& peak : peaks) {
        color({.045f,.075f,.12f}); vertex({peak.x,-.1f,peak.z});
        color({.075f,.12f,.19f}); vertex(peak);
    }
    glEnd();
}

void draw_lighthouse(float time) {
    draw_cylinder({0,0,0}, .84f,.49f,4.65f,{.78f,.78f,.72f},40);
    draw_cylinder({0,.45f,0}, .775f,.72f,.45f,{.80f,.18f,.15f},40);
    draw_cylinder({0,1.65f,0}, .68f,.62f,.48f,{.82f,.82f,.76f},40);
    draw_cylinder({0,2.80f,0}, .57f,.53f,.42f,{.80f,.18f,.15f},40);
    draw_box({0,4.55f,0},{1.02f,.76f,1.02f},{.31f,.39f,.48f});
    draw_box({0,4.54f,.52f},{.68f,.48f,.06f},{.95f,.68f,.18f});
    // Roof cone in a separate local transform.
    glPushMatrix(); glTranslatef(0,4.97f,0);
    glBegin(GL_TRIANGLES);
    color({.18f,.15f,.15f});
    for (int i=0;i<32;++i) {
        const float a=2*kPi*i/32, b=2*kPi*(i+1)/32;
        glVertex3f(0,.75f,0); glVertex3f(.74f*std::cos(a),0,.74f*std::sin(a)); glVertex3f(.74f*std::cos(b),0,.74f*std::sin(b));
    }
    glEnd(); glPopMatrix();
    draw_sphere({0,4.55f,0},.18f,{1.0f,.82f,.36f},16,10);
    // Animated translucent beacon cone.
    const float angle=time*.72f;
    const glm::vec3 dir(std::cos(angle),.02f,std::sin(angle));
    const glm::vec3 side(-dir.z,0,dir.x);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    glBegin(GL_TRIANGLES); glColor4f(1.0f,.82f,.37f,.18f);
    const glm::vec3 origin(0,4.55f,0);
    vertex(origin); vertex(origin+dir*12.0f+side*2.0f+glm::vec3(0,-1.0f,0)); vertex(origin+dir*12.0f-side*2.0f+glm::vec3(0,-1.0f,0));
    glEnd(); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
}

void draw_ship(float time) {
    const float bob=.17f*std::sin(time*2.2f);
    glPushMatrix(); glTranslatef(0,bob,0);
    glBegin(GL_TRIANGLES);
    color({.22f,.11f,.075f}); vertex({-2.3f,.65f,.2f}); vertex({2.3f,.65f,.2f}); vertex({1.65f,-.05f,.2f});
    color({.12f,.06f,.04f}); vertex({-2.3f,.65f,.2f}); vertex({1.65f,-.05f,.2f}); vertex({-1.65f,-.05f,.2f});
    glEnd();
    draw_box({0,.86f,.1f},{3.8f,.25f,1.3f},{.28f,.16f,.09f});
    draw_cylinder({-.05f,1.0f,0},.055f,.055f,3.4f,{.22f,.12f,.08f},12);
    glBegin(GL_TRIANGLES);
    color({.89f,.84f,.69f}); vertex({-.12f,4.22f,0}); vertex({-.12f,1.25f,0}); vertex({-1.55f,1.35f,0});
    color({.72f,.79f,.83f}); vertex({0,3.9f,0}); vertex({0,1.32f,0}); vertex({1.38f,1.40f,0});
    glEnd(); glPopMatrix();
}

void draw_mailbox(float time) {
    draw_box({0,1.65f,0},{1.75f,2.25f,1.1f},{.68f,.12f,.14f});
    draw_cylinder({0,2.76f,-.55f},.55f,.55f,.12f,{.77f,.16f,.16f},32);
    draw_box({0,1.72f,.57f},{1.22f,.18f,.07f},{.12f,.07f,.06f});
    draw_cylinder({0,0,0},.12f,.12f,2.0f,{.29f,.24f,.18f},16);
    glPushMatrix(); glTranslatef(.12f+0.15f*std::sin(time*1.5f),1.15f,.70f); glRotatef(-12.0f,0,0,1);
    draw_box({0,0,0},{1.1f,.74f,.06f},{.92f,.82f,.62f});
    glPopMatrix();
}

void draw_elevator(float time) {
    const glm::vec3 frame(.26f,.31f,.42f);
    draw_box({-1.2f,2.7f,-.3f},{.42f,5.4f,.6f},frame);
    draw_box({1.2f,2.7f,-.3f},{.42f,5.4f,.6f},frame);
    draw_box({0,5.25f,-.3f},{2.75f,.4f,.6f},frame);
    draw_box({0,2.65f,-.2f},{2.15f,4.85f,.10f},{.055f,.18f,.24f});
    draw_box({0,2.65f,-.12f},{.08f,4.75f,.08f},{.21f,.42f,.52f});
    draw_sphere({.95f,3.7f,.45f},.11f,{1.0f,.72f,.25f},12,8);
    // Snow-like glowing points float beyond the portal.
    for (int i=0;i<12;++i) {
        const float x=-.9f+((i*37)%17)*.11f;
        const float y=.4f+((i*29)%31)*.12f + .1f*std::sin(time*1.8f+i);
        glPointSize(4.0f); glBegin(GL_POINTS); glColor3f(.75f,.88f,1.0f); glVertex3f(x,y,-.04f); glEnd();
    }
}

void draw_train(float time) {
    const float z=-.15f + .1f*std::sin(time*.5f);
    draw_box({0,1.65f,z},{4.3f,2.5f,2.6f},{.12f,.35f,.66f});
    draw_box({0,.72f,z+1.35f},{3.9f,.45f,.24f},{.10f,.12f,.16f});
    draw_box({0,2.25f,z+1.33f},{3.45f,.84f,.08f},{.58f,.82f,.91f});
    draw_box({0,.32f,z},{4.0f,.18f,2.8f},{.07f,.08f,.10f});
    for (float x : {-1.45f,1.45f}) draw_cylinder({x,.05f,z+.25f},.42f,.42f,.16f,{.06f,.07f,.08f},24);
    draw_box({0,1.58f,z+1.45f},{.42f,.48f,.08f},{1.0f,.86f,.49f});
}

void draw_cottage(float time) {
    const float glow=.78f+.16f*(.5f+.5f*std::sin(time*2.0f));
    draw_box({0,1.15f,0},{3.1f,2.3f,2.3f},{.58f,.39f,.24f});
    glBegin(GL_TRIANGLES);
    color({.22f,.10f,.09f});
    vertex({-1.9f,2.2f,1.32f}); vertex({0,4.05f,1.32f}); vertex({1.9f,2.2f,1.32f});
    color({.27f,.12f,.10f});
    vertex({-1.9f,2.2f,-1.1f}); vertex({0,4.05f,-1.1f}); vertex({1.9f,2.2f,-1.1f});
    glEnd();
    draw_box({0,.73f,1.18f},{.72f,1.46f,.12f},{.22f,.12f,.10f});
    for (float x : {-1.0f,1.0f}) {
        draw_box({x,1.68f,1.20f},{.52f,.62f,.08f},{glow,.61f,.23f});
        draw_box({x,1.68f,1.25f},{.06f,.68f,.04f},{.20f,.14f,.11f});
        draw_box({x,1.68f,1.25f},{.58f,.06f,.04f},{.20f,.14f,.11f});
    }
    draw_cylinder({-1.55f,0,-.8f},.12f,.05f,3.2f,{.31f,.27f,.22f},12);
}

void draw_generic(float time, std::uint32_t seed) {
    draw_cylinder({0,0,0},1.1f,.82f,.65f,{.26f,.32f,.38f},40);
    draw_sphere({0,2.3f+.12f*std::sin(time*1.3f),0},1.1f,{.22f,.72f,.83f},32,20);
    std::mt19937 rng(seed); std::uniform_real_distribution<float> angle(0,2*kPi);
    for (int i=0;i<5;++i) {
        const float a=angle(rng)+time*.22f;
        const glm::vec3 p(std::cos(a)*1.8f,2.3f+std::sin(a*1.3f)*.5f,std::sin(a)*1.8f);
        draw_sphere(p,.10f,{.98f,.75f,.32f},10,6);
    }
}

void draw_scene(const std::string& prompt, float time, std::uint32_t seed) {
    const bool water=has(prompt,{"ocean","sea","ship","island","lighthouse","coast","mar"});
    glClearColor(.018f,.035f,.085f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION);
    const glm::mat4 projection=glm::perspective(glm::radians(53.0f),static_cast<float>(kRenderWidth)/kRenderHeight,.1f,100.0f);
    glLoadMatrixf(glm::value_ptr(projection));
    glMatrixMode(GL_MODELVIEW);
    const glm::vec3 eye(std::sin(time*.22f)*.8f,4.2f+std::sin(time*.31f)*.08f,11.4f);
    const glm::mat4 view=glm::lookAt(eye,glm::vec3(0,2.05f,0),glm::vec3(0,1,0));
    glLoadMatrixf(glm::value_ptr(view));
    draw_ground(water,time);

    std::mt19937 rng(seed); std::uniform_real_distribution<float> star_x(-11,11), star_y(5.4f,12.0f), star_z(-12,-8);
    glPointSize(2.4f); glBegin(GL_POINTS);
    for (int i=0;i<75;++i) { const float b=.58f+static_cast<float>((i*17)%40)/100.0f; glColor3f(b,b,b); glVertex3f(star_x(rng),star_y(rng),star_z(rng)); }
    glEnd();
    draw_sphere({3.3f,7.4f,-8.5f},.58f,{.54f,.78f,.95f},20,12);

    if (has(prompt,{"lighthouse","faro"})) draw_lighthouse(time);
    else if (has(prompt,{"ship","sailor","marinero","barco","ocean","sea"})) draw_ship(time);
    else if (has(prompt,{"mailbox","letter","buzon","buzón","carta"})) draw_mailbox(time);
    else if (has(prompt,{"elevator","ascensor","corridor","pasillo"})) draw_elevator(time);
    else if (has(prompt,{"train","platform","tren","estacion","estación"})) draw_train(time);
    else if (has(prompt,{"cottage","house","home","casa","hogar"})) draw_cottage(time);
    else draw_generic(time,seed);
}

struct GlfwGuard {
    GLFWwindow* window = nullptr;
    ~GlfwGuard() { if (window) glfwDestroyWindow(window); glfwTerminate(); }
};
}

void render_3d_segment(const std::string& visual_prompt, const fs::path& output_video,
                       double duration_seconds, std::uint32_t seed) {
    if (duration_seconds <= 0.0) throw std::runtime_error("Duración 3D no válida.");
    const fs::path output_parent=output_video.parent_path().empty() ? fs::current_path() : output_video.parent_path();
    fs::create_directories(output_parent);
    glfwSetErrorCallback([](int code,const char* message){ std::cerr << "GLFW " << code << ": " << message << '\n'; });
    if (!glfwInit()) throw std::runtime_error("No se pudo inicializar GLFW. En un servidor sin pantalla, instala/activa Xvfb.");
    GlfwGuard guard;
    glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
    guard.window=glfwCreateWindow(kRenderWidth,kRenderHeight,"Shorts Factory 3D",nullptr,nullptr);
    if (!guard.window) throw std::runtime_error("GLFW no pudo crear el contexto OpenGL 2.1.");
    glfwMakeContextCurrent(guard.window);
    glfwSwapInterval(0);
    glViewport(0,0,kRenderWidth,kRenderHeight);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    const auto* renderer=glGetString(GL_RENDERER);
    std::cout << "OpenGL 3D: " << (renderer ? reinterpret_cast<const char*>(renderer) : "renderer desconocido") << '\n';

    const int frame_count=std::max(1,static_cast<int>(std::lround(duration_seconds*kFps)));
    const fs::path frames_dir=output_parent/(output_video.stem().string()+"_frames");
    std::error_code ec; fs::remove_all(frames_dir,ec); fs::create_directories(frames_dir);
    cv::Mat first;
    for (int frame=0; frame<frame_count; ++frame) {
        const float t=static_cast<float>(frame)/kFps;
        draw_scene(visual_prompt,t,seed);
        glFinish();
        cv::Mat pixels(kRenderHeight,kRenderWidth,CV_8UC3);
        glReadBuffer(GL_BACK);
        glReadPixels(0,0,kRenderWidth,kRenderHeight,GL_BGR,GL_UNSIGNED_BYTE,pixels.data);
        cv::flip(pixels,pixels,0);
        if (frame==0) first=pixels.clone();
        if (frame==frame_count-1 && cv::norm(first,pixels,cv::NORM_L1)/(pixels.total()*3.0)<.001 && frame_count>1) {
            fs::remove_all(frames_dir,ec);
            throw std::runtime_error("La escena OpenGL no produjo movimiento visible entre fotogramas.");
        }
        std::ostringstream filename; filename << "frame_" << std::setw(5) << std::setfill('0') << frame+1 << ".png";
        if (!cv::imwrite((frames_dir/filename.str()).string(),pixels,{cv::IMWRITE_PNG_COMPRESSION,2})) {
            fs::remove_all(frames_dir,ec);
            throw std::runtime_error("No se pudo capturar un fotograma OpenGL.");
        }
        glfwSwapBuffers(guard.window); glfwPollEvents();
    }
    const std::string input=(frames_dir/"frame_%05d.png").string();
    std::ostringstream command;
    command << "ffmpeg -hide_banner -loglevel error -y -framerate " << kFps << " -i " << shell_quote(input)
            << " -vf scale=1080:1920:flags=lanczos,format=yuv420p -frames:v " << frame_count
            << " -c:v libx264 -preset ultrafast -crf 20 -an " << shell_quote(output_video.string());
    try { run_command(command.str()); }
    catch (...) { fs::remove_all(frames_dir,ec); throw; }
    fs::remove_all(frames_dir,ec);
}

} // namespace shorts_factory
