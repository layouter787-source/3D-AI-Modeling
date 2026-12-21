cmake_minimum_required(VERSION 3.20)
project(AIModeling3DEngine VERSION 0.1.0 LANGUAGES CXX)

option(A3D_BUILD_TESTS "Build the engine core tests" ON)

add_library(a3d_engine STATIC
    engine/src/scene/scene.cpp
    engine/src/geometry/mesh.cpp
    engine/src/project/project_document.cpp
    engine/src/editor/editor_session.cpp
    engine/src/editor/scene_commands.cpp
    engine/src/math/geometry.cpp
    engine/src/physics/physics_world.cpp
    engine/src/physics/scene_simulation.cpp
    engine/src/runtime/engine.cpp
    engine/src/serialization/binary_io.cpp
    engine/src/serialization/scene_serializer.cpp
)
add_library(A3D::Engine ALIAS a3d_engine)

target_include_directories(a3d_engine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/engine/include>
)
target_compile_features(a3d_engine PUBLIC cxx_std_17)
set_target_properties(a3d_engine PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

if(MSVC)
    target_compile_options(a3d_engine PRIVATE /W4 /permissive-)
else()
    target_compile_options(a3d_engine PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()

if(ANDROID)
    add_library(a3d_android SHARED
        android/app/src/main/cpp/jni_bridge.cpp
        android/app/src/main/cpp/gles3_render_device.cpp
    )
    target_include_directories(a3d_android PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
        ${CMAKE_CURRENT_SOURCE_DIR}/android/app/src/main/cpp
    )
    target_compile_features(a3d_android PRIVATE cxx_std_17)
    target_compile_options(a3d_android PRIVATE -Wall -Wextra -Wpedantic)
    find_library(A3D_LOG_LIBRARY log REQUIRED)
    find_library(A3D_GLES_LIBRARY GLESv3 REQUIRED)
    find_library(A3D_ANDROID_LIBRARY android REQUIRED)
    target_link_libraries(a3d_android PRIVATE
        A3D::Engine ${A3D_GLES_LIBRARY} ${A3D_LOG_LIBRARY} ${A3D_ANDROID_LIBRARY}
    )
endif()

if(A3D_BUILD_TESTS AND NOT ANDROID)
    enable_testing()
    add_executable(a3d_core_tests tests/core_tests.cpp)
    target_link_libraries(a3d_core_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_core_tests COMMAND a3d_core_tests)

    add_executable(a3d_project_tests tests/project_tests.cpp)
    target_link_libraries(a3d_project_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_project_tests COMMAND a3d_project_tests)

    add_executable(a3d_interaction_tests tests/interaction_tests.cpp)
    target_link_libraries(a3d_interaction_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_interaction_tests COMMAND a3d_interaction_tests)

    add_executable(a3d_scene_serialization_tests tests/scene_serialization_tests.cpp)
    target_link_libraries(a3d_scene_serialization_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_scene_serialization_tests COMMAND a3d_scene_serialization_tests)

    add_executable(a3d_scene_command_tests tests/scene_command_tests.cpp)
    target_link_libraries(a3d_scene_command_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_scene_command_tests COMMAND a3d_scene_command_tests)

    add_executable(a3d_math_geometry_tests tests/math_geometry_tests.cpp)
    target_link_libraries(a3d_math_geometry_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_math_geometry_tests COMMAND a3d_math_geometry_tests)

    add_executable(a3d_editor_session_tests tests/editor_session_tests.cpp)
    target_link_libraries(a3d_editor_session_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_editor_session_tests COMMAND a3d_editor_session_tests)

    add_executable(a3d_gizmo_tests tests/gizmo_tests.cpp)
    target_link_libraries(a3d_gizmo_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_gizmo_tests COMMAND a3d_gizmo_tests)

    add_executable(a3d_physics_tests tests/physics_tests.cpp)
    target_link_libraries(a3d_physics_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_physics_tests COMMAND a3d_physics_tests)

    add_executable(a3d_simulation_tests tests/simulation_tests.cpp)
    target_link_libraries(a3d_simulation_tests PRIVATE A3D::Engine)
    add_test(NAME a3d_simulation_tests COMMAND a3d_simulation_tests)
endif()
