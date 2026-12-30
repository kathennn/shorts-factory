cmake_minimum_required(VERSION 3.24)
project(ShortsFactory VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenCV 4.6 REQUIRED COMPONENTS core imgproc imgcodecs)
find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(Threads REQUIRED)
find_program(FFMPEG_EXECUTABLE ffmpeg REQUIRED)
find_program(FFPROBE_EXECUTABLE ffprobe REQUIRED)
find_program(CURL_EXECUTABLE curl)
find_program(EDGE_TTS_EXECUTABLE edge-tts)
find_program(XVFB_RUN_EXECUTABLE xvfb-run)

add_library(shorts_factory_core
    src/story.cpp
    src/ideation.cpp
    src/pipeline.cpp
    src/scene3d.cpp
)
target_include_directories(shorts_factory_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include ${OpenCV_INCLUDE_DIRS})
target_link_libraries(shorts_factory_core PUBLIC ${OpenCV_LIBS} Threads::Threads OpenGL::GL glfw glm::glm)
target_compile_options(shorts_factory_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(shorts-factory src/main.cpp)
target_link_libraries(shorts-factory PRIVATE shorts_factory_core)
target_compile_options(shorts-factory PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
    add_executable(shorts_factory_tests tests/test_core.cpp)
    target_link_libraries(shorts_factory_tests PRIVATE shorts_factory_core)
    add_test(NAME shorts_factory_core_tests COMMAND shorts_factory_tests ${CMAKE_CURRENT_SOURCE_DIR}/examples/starter.json)

    add_executable(shorts_factory_3d_tests tests/test_3d.cpp)
    target_link_libraries(shorts_factory_3d_tests PRIVATE shorts_factory_core)
    if(XVFB_RUN_EXECUTABLE)
        add_test(NAME shorts_factory_opengl_3d_smoke
            COMMAND ${XVFB_RUN_EXECUTABLE} -a ${CMAKE_COMMAND} -E env LIBGL_ALWAYS_SOFTWARE=1
                    $<TARGET_FILE:shorts_factory_3d_tests> ${CMAKE_CURRENT_BINARY_DIR}/3d-smoke.mp4)
    else()
        add_test(NAME shorts_factory_opengl_3d_smoke
            COMMAND shorts_factory_3d_tests ${CMAKE_CURRENT_BINARY_DIR}/3d-smoke.mp4)
    endif()
endif()

install(TARGETS shorts-factory RUNTIME DESTINATION bin)
install(TARGETS shorts_factory_core ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include)
install(DIRECTORY examples/ DESTINATION share/shorts-factory/examples)
install(FILES README.md AGENTS.md DESTINATION share/doc/shorts-factory)

message(STATUS "FFmpeg: ${FFMPEG_EXECUTABLE}")
message(STATUS "ffprobe: ${FFPROBE_EXECUTABLE}")
message(STATUS "OpenGL/GLFW/GLM: enabled")
message(STATUS "xvfb-run: ${XVFB_RUN_EXECUTABLE}")
message(STATUS "curl (LLM opcional): ${CURL_EXECUTABLE}")
message(STATUS "edge-tts: ${EDGE_TTS_EXECUTABLE}")
