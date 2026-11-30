#include "gles3_render_device.hpp"

#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <cstddef>
#include <limits>
#include <string>
#include <type_traits>

namespace a3d::android {
namespace {
constexpr const char* kLogTag = "A3D-GLES3";
constexpr const char* kVertexShader = R"glsl(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;
uniform mat4 uView;
uniform mat4 uProjection;
uniform mat4 uModel;
out vec3 vNormal;
out vec2 vUv;
void main() {
    gl_Position = uProjection * uView * uModel * vec4(aPosition, 1.0);
    vNormal = mat3(uModel) * aNormal;
    vUv = aUv;
}
)glsl";
constexpr const char* kFragmentShader = R"glsl(#version 300 es
precision highp float;
in vec3 vNormal;
in vec2 vUv;
uniform vec3 uBaseColor;
out vec4 fragmentColor;
void main() {
    vec3 normal = normalize(vNormal);
    vec3 lightDirection = normalize(vec3(-0.45, 0.78, 0.42));
    float diffuse = max(dot(normal, lightDirection), 0.0);
    float lighting = 0.22 + diffuse * 0.78;
    fragmentColor = vec4(uBaseColor * lighting, 1.0);
}
)glsl";

GLuint compile_shader(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    if (shader == 0) return 0;
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<std::size_t>(length > 1 ? length : 1), '\0');
        glGetShaderInfoLog(shader, length, nullptr, log.data());
        __android_log_print(ANDROID_LOG_ERROR, kLogTag, "Shader compile failed: %s", log.c_str());
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
} // namespace

Result<std::uint32_t> Gles3RenderDevice::create_program() {
    const GLuint vertex = compile_shader(GL_VERTEX_SHADER, kVertexShader);
    if (vertex == 0)
        return Result<std::uint32_t>::failure(ErrorCode::InternalError, "OpenGL ES vertex shader failed to compile");
    const GLuint fragment = compile_shader(GL_FRAGMENT_SHADER, kFragmentShader);
    if (fragment == 0) {
        glDeleteShader(vertex);
        return Result<std::uint32_t>::failure(ErrorCode::InternalError, "OpenGL ES fragment shader failed to compile");
    }
    const GLuint program = glCreateProgram();
    if (program == 0) {
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        return Result<std::uint32_t>::failure(ErrorCode::InternalError, "OpenGL ES program allocation failed");
    }
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        GLint length = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        std::string log(static_cast<std::size_t>(length > 1 ? length : 1), '\0');
        glGetProgramInfoLog(program, length, nullptr, log.data());
        __android_log_print(ANDROID_LOG_ERROR, kLogTag, "Program link failed: %s", log.c_str());
        glDeleteProgram(program);
        return Result<std::uint32_t>::failure(ErrorCode::InternalError, "OpenGL ES shader program could not link");
    }
    return Result<std::uint32_t>::success(program);
}

Result<RenderDeviceInfo> Gles3RenderDevice::initialize(const RenderDeviceConfig&) {
    if (initialized_) return Result<RenderDeviceInfo>::success({"OpenGL ES 3", 0, false, false});
    const auto program = create_program();
    if (!program) return Result<RenderDeviceInfo>::failure(program.error().code, program.error().message);
    program_ = program.value();
    view_location_ = glGetUniformLocation(program_, "uView");
    projection_location_ = glGetUniformLocation(program_, "uProjection");
    model_location_ = glGetUniformLocation(program_, "uModel");
    color_location_ = glGetUniformLocation(program_, "uBaseColor");
    if (view_location_ < 0 || projection_location_ < 0 || model_location_ < 0 || color_location_ < 0) {
        glDeleteProgram(program_);
        program_ = 0;
        return Result<RenderDeviceInfo>::failure(ErrorCode::InternalError, "Renderer shader uniforms are incomplete");
    }
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    GLint maximum_texture_dimension = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximum_texture_dimension);
    initialized_ = true;
    return Result<RenderDeviceInfo>::success({
        "OpenGL ES 3.0", maximum_texture_dimension > 0
            ? static_cast<std::uint32_t>(maximum_texture_dimension) : 0U, false, false});
}

void Gles3RenderDevice::destroy_mesh(GpuMesh& mesh) noexcept {
    if (mesh.index_buffer != 0) glDeleteBuffers(1, &mesh.index_buffer);
    if (mesh.vertex_buffer != 0) glDeleteBuffers(1, &mesh.vertex_buffer);
    if (mesh.vertex_array != 0) glDeleteVertexArrays(1, &mesh.vertex_array);
    mesh = GpuMesh{};
}

void Gles3RenderDevice::shutdown() noexcept {
    for (const GpuMeshHandle handle : live_handles_) {
        if (GpuMesh* mesh = meshes_.get(handle)) destroy_mesh(*mesh);
        (void)meshes_.erase(handle);
    }
    live_handles_.clear();
    if (program_ != 0) glDeleteProgram(program_);
    program_ = 0;
    initialized_ = false;
}

Result<GpuMeshHandle> Gles3RenderDevice::upload_mesh(const MeshData& mesh) {
    if (!initialized_)
        return Result<GpuMeshHandle>::failure(ErrorCode::InvalidState, "Renderer is not initialized");
    const auto valid = mesh.validate();
    if (!valid) return Result<GpuMeshHandle>::failure(valid.error().code, valid.error().message);
    if (mesh.indices.size() > static_cast<std::size_t>(std::numeric_limits<GLsizei>::max()))
        return Result<GpuMeshHandle>::failure(ErrorCode::CapacityExceeded, "Mesh index count exceeds OpenGL limits");
    static_assert(std::is_standard_layout<MeshVertex>::value, "MeshVertex must have a stable vertex layout");

    GpuMesh gpu;
    glGenVertexArrays(1, &gpu.vertex_array);
    glGenBuffers(1, &gpu.vertex_buffer);
    glGenBuffers(1, &gpu.index_buffer);
    if (gpu.vertex_array == 0 || gpu.vertex_buffer == 0 || gpu.index_buffer == 0) {
        destroy_mesh(gpu);
        return Result<GpuMeshHandle>::failure(ErrorCode::InternalError, "OpenGL could not allocate mesh buffers");
    }
    glBindVertexArray(gpu.vertex_array);
    glBindBuffer(GL_ARRAY_BUFFER, gpu.vertex_buffer);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(MeshVertex)),
                 mesh.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.index_buffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(std::uint32_t)),
                 mesh.indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(MeshVertex)),
                          reinterpret_cast<const void*>(offsetof(MeshVertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(MeshVertex)),
                          reinterpret_cast<const void*>(offsetof(MeshVertex, normal)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(sizeof(MeshVertex)),
                          reinterpret_cast<const void*>(offsetof(MeshVertex, uv)));
    glBindVertexArray(0);
    gpu.index_count = static_cast<std::uint32_t>(mesh.indices.size());

    const GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        destroy_mesh(gpu);
        return Result<GpuMeshHandle>::failure(ErrorCode::InternalError, "OpenGL rejected mesh buffer upload");
    }
    auto stored = meshes_.insert(gpu);
    if (!stored) {
        destroy_mesh(gpu);
        return Result<GpuMeshHandle>::failure(stored.error().code, stored.error().message);
    }
    live_handles_.push_back(stored.value());
    return stored;
}

Result<void> Gles3RenderDevice::release_mesh(GpuMeshHandle handle) {
    GpuMesh* mesh = meshes_.get(handle);
    if (mesh == nullptr)
        return Result<void>::failure(ErrorCode::InvalidHandle, "GPU mesh handle is stale or invalid");
    destroy_mesh(*mesh);
    const auto erased = meshes_.erase(handle);
    live_handles_.erase(std::remove(live_handles_.begin(), live_handles_.end(), handle), live_handles_.end());
    return erased;
}

Result<void> Gles3RenderDevice::render(const RenderFramePacket& frame) {
    if (!initialized_ || program_ == 0)
        return Result<void>::failure(ErrorCode::InvalidState, "Renderer is not initialized");
    if (frame.width == 0 || frame.height == 0)
        return Result<void>::failure(ErrorCode::InvalidArgument, "Render surface dimensions must be positive");
    glViewport(0, 0, static_cast<GLsizei>(frame.width), static_cast<GLsizei>(frame.height));
    glClearColor(frame.clear_color.x, frame.clear_color.y, frame.clear_color.z, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(program_);
    glUniformMatrix4fv(view_location_, 1, GL_FALSE, frame.camera.view.values.data());
    glUniformMatrix4fv(projection_location_, 1, GL_FALSE, frame.camera.projection.values.data());
    for (const RenderDrawPacket& draw : frame.draws) {
        const GpuMesh* mesh = meshes_.get(draw.mesh);
        if (mesh == nullptr)
            return Result<void>::failure(ErrorCode::InvalidHandle, "Frame references a stale GPU mesh handle");
        glUniformMatrix4fv(model_location_, 1, GL_FALSE, draw.world.values.data());
        glUniform3f(color_location_, draw.base_color.x, draw.base_color.y, draw.base_color.z);
        glBindVertexArray(mesh->vertex_array);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh->index_count), GL_UNSIGNED_INT, nullptr);
    }
    glBindVertexArray(0);
    glUseProgram(0);
    const GLenum error = glGetError();
    if (error != GL_NO_ERROR)
        return Result<void>::failure(ErrorCode::InternalError, "OpenGL ES reported a rendering error");
    return Result<void>::success();
}
} // namespace a3d::android
