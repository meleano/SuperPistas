cmake_minimum_required(VERSION 3.22.1)
project(superpistas LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Export ANativeActivity_onCreate so android_native_app_glue entry point is visible
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -u ANativeActivity_onCreate -Wl,-z,max-page-size=16384")

# Build android_native_app_glue as a static library
add_library(native_app_glue STATIC
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c
)
target_include_directories(native_app_glue PUBLIC
    ${ANDROID_NDK}/sources/android/native_app_glue
)

add_library(superpistas SHARED
    main.cpp
    audio/audio_engine.cpp
    gfx/gl_utils.cpp
    gfx/pbr_textures.cpp
    gfx/mesh.cpp
    gfx/shaders.cpp
    gfx/particles.cpp
    gfx/renderer.cpp
    world/track_mesh_gen.cpp
    world/car_mesh_gen.cpp
    world/stadium.cpp
    physics/collision.cpp
    physics/vehicle.cpp
    ui/ui_renderer.cpp
    ui/hud.cpp
    game/camera.cpp
    game/game_engine.cpp
)

target_include_directories(superpistas PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(superpistas
    native_app_glue
    android
    aaudio
    EGL
    GLESv3
    log
    m
)
