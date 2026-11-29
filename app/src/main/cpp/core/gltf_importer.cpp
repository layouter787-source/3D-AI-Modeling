#define CGLTF_IMPLEMENTATION
#include "third_party/cgltf.h"

#include "core/gltf_importer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <vector>

namespace core {
namespace {

constexpr size_t kMaxFileBytes = 150u * 1024u * 1024u;
constexpr size_t kMaxVertices = 500000;
constexpr size_t kMaxTriangles = 300000;

bool finite3(const Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

Vec3 transformPoint(const cgltf_float m[16], const Vec3& p) {
    const float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
    const float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
    const float z = m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14];
    const float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    if (std::isfinite(w) && std::fabs(w) > 1e-7f && std::fabs(w - 1.0f) > 1e-7f) {
        return {x / w, y / w, z / w};
    }
    return {x, y, z};
}

float linearDeterminant(const cgltf_float m[16]) {
    return m[0] * (m[5] * m[10] - m[9] * m[6])
         - m[4] * (m[1] * m[10] - m[9] * m[2])
         + m[8] * (m[1] * m[6] - m[5] * m[2]);
}

std::string resultMessage(cgltf_result result) {
    switch (result) {
        case cgltf_result_data_too_short: return "ficheiro GLB incompleto";
        case cgltf_result_unknown_format: return "formato 3D não reconhecido";
        case cgltf_result_invalid_json: return "JSON interno do GLB inválido";
        case cgltf_result_invalid_gltf: return "estrutura glTF inválida";
        case cgltf_result_invalid_options: return "opções do importador inválidas";
        case cgltf_result_file_not_found: return "ficheiro GLB não encontrado";
        case cgltf_result_io_error: return "erro ao ler o ficheiro GLB";
        case cgltf_result_out_of_memory: return "memória insuficiente para importar o modelo";
        case cgltf_result_legacy_gltf: return "formato glTF antigo não suportado";
        default: return "erro desconhecido ao ler o GLB";
    }
}

bool unpackFloats(const cgltf_accessor* accessor, std::vector<float>& values) {
    if (accessor == nullptr) return false;
    const cgltf_size components = cgltf_num_components(accessor->type);
    if (components == 0 || accessor->count == 0 ||
        accessor->count > std::numeric_limits<size_t>::max() / components) return false;
    values.resize(static_cast<size_t>(accessor->count * components));
    const cgltf_size written = cgltf_accessor_unpack_floats(
        accessor, values.data(), static_cast<cgltf_size>(values.size()));
    return written == values.size();
}

bool appendPrimitive(const cgltf_primitive& primitive, const cgltf_float world[16],
                     ImportedGltfMesh& output, std::string& error) {
    if (primitive.type != cgltf_primitive_type_triangles &&
        primitive.type != cgltf_primitive_type_triangle_strip &&
        primitive.type != cgltf_primitive_type_triangle_fan) {
        // Lines and points are not surface geometry and are intentionally ignored.
        return true;
    }

    const cgltf_accessor* positions = cgltf_find_accessor(
        &primitive, cgltf_attribute_type_position, 0);
    if (positions == nullptr || positions->type != cgltf_type_vec3 || positions->count < 3) {
        error = "Uma parte do modelo não contém posições 3D válidas.";
        return false;
    }
    if (positions->count > kMaxVertices ||
        output.topology.verts.size() > kMaxVertices - positions->count) {
        error = "O modelo excede o limite de 500 mil vértices suportado no telemóvel.";
        return false;
    }

    std::vector<float> positionData;
    if (!unpackFloats(positions, positionData)) {
        error = "Não foi possível descodificar os vértices do GLB.";
        return false;
    }

    const cgltf_accessor* colorAccessor = cgltf_find_accessor(
        &primitive, cgltf_attribute_type_color, 0);
    std::vector<float> colorData;
    cgltf_size colorComponents = 0;
    if (colorAccessor != nullptr &&
        (colorAccessor->type == cgltf_type_vec3 || colorAccessor->type == cgltf_type_vec4) &&
        colorAccessor->count == positions->count &&
        unpackFloats(colorAccessor, colorData)) {
        colorComponents = cgltf_num_components(colorAccessor->type);
    }

    float baseColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float metallic = 0.0f;
    float roughness = 0.48f;
    if (primitive.material != nullptr && primitive.material->has_pbr_metallic_roughness) {
        const auto& pbr = primitive.material->pbr_metallic_roughness;
        for (int c = 0; c < 4; ++c) baseColor[c] = pbr.base_color_factor[c];
        metallic = pbr.metallic_factor;
        roughness = pbr.roughness_factor;
    }
    if (output.topology.faces.empty()) {
        output.material.metallic = std::clamp(metallic, 0.0f, 1.0f);
        output.material.roughness = std::clamp(roughness, 0.02f, 1.0f);
    }

    const uint32_t baseVertex = static_cast<uint32_t>(output.topology.verts.size());
    for (cgltf_size i = 0; i < positions->count; ++i) {
        const size_t offset = static_cast<size_t>(i * 3);
        Vec3 point = transformPoint(world, Vec3{
            positionData[offset], positionData[offset + 1], positionData[offset + 2]
        });
        if (!finite3(point)) {
            error = "O GLB contém coordenadas inválidas.";
            return false;
        }
        output.topology.verts.push_back(point);

        Vec3 color{baseColor[0], baseColor[1], baseColor[2]};
        if (colorComponents >= 3) {
            const size_t c = static_cast<size_t>(i * colorComponents);
            color.x *= colorData[c];
            color.y *= colorData[c + 1];
            color.z *= colorData[c + 2];
        }
        if (!finite3(color)) color = {1.0f, 1.0f, 1.0f};
        output.vertexColors.push_back({
            std::clamp(color.x, 0.0f, 1.0f),
            std::clamp(color.y, 0.0f, 1.0f),
            std::clamp(color.z, 0.0f, 1.0f)
        });
    }

    std::vector<uint32_t> indices;
    if (primitive.indices != nullptr) {
        if (primitive.indices->count < 3 ||
            primitive.indices->count > kMaxTriangles * 3u) {
            error = "A parte do modelo contém uma quantidade de índices inválida.";
            return false;
        }
        indices.reserve(static_cast<size_t>(primitive.indices->count));
        for (cgltf_size i = 0; i < primitive.indices->count; ++i) {
            const cgltf_size value = cgltf_accessor_read_index(primitive.indices, i);
            if (value >= positions->count) {
                error = "O GLB contém um índice de vértice fora dos limites.";
                return false;
            }
            indices.push_back(static_cast<uint32_t>(value));
        }
    } else {
        indices.reserve(static_cast<size_t>(positions->count));
        for (cgltf_size i = 0; i < positions->count; ++i) {
            indices.push_back(static_cast<uint32_t>(i));
        }
    }

    const bool reverse = linearDeterminant(world) < 0.0f;
    auto addTriangle = [&](uint32_t a, uint32_t b, uint32_t c) -> bool {
        if (a >= positions->count || b >= positions->count || c >= positions->count) return false;
        if (reverse) std::swap(b, c);
        const Vec3& pa = output.topology.verts[baseVertex + a];
        const Vec3& pb = output.topology.verts[baseVertex + b];
        const Vec3& pc = output.topology.verts[baseVertex + c];
        if (length(cross(pb - pa, pc - pa)) < 1e-10f) return true;
        if (output.topology.faces.size() >= kMaxTriangles) return false;
        output.topology.faces.push_back({
            baseVertex + a, baseVertex + b, baseVertex + c
        });
        return true;
    };

    if (primitive.type == cgltf_primitive_type_triangles) {
        if (indices.size() % 3 != 0) {
            error = "A malha GLB tem uma lista de triângulos incompleta.";
            return false;
        }
        for (size_t i = 0; i < indices.size(); i += 3) {
            if (!addTriangle(indices[i], indices[i + 1], indices[i + 2])) {
                error = "A malha GLB excede o limite de 300 mil triângulos.";
                return false;
            }
        }
    } else if (primitive.type == cgltf_primitive_type_triangle_strip) {
        for (size_t i = 0; i + 2 < indices.size(); ++i) {
            const uint32_t a = indices[i];
            const uint32_t b = indices[i + 1];
            const uint32_t c = indices[i + 2];
            const bool ok = (i & 1u) == 0u
                ? addTriangle(a, b, c) : addTriangle(b, a, c);
            if (!ok) {
                error = "O triangle strip excede o limite de triângulos suportado.";
                return false;
            }
        }
    } else {
        for (size_t i = 1; i + 1 < indices.size(); ++i) {
            if (!addTriangle(indices[0], indices[i], indices[i + 1])) {
                error = "O triangle fan excede o limite de triângulos suportado.";
                return false;
            }
        }
    }
    return true;
}

bool appendMesh(const cgltf_mesh& mesh, const cgltf_float world[16],
                ImportedGltfMesh& output, std::string& error) {
    if (output.name.empty() && mesh.name != nullptr && mesh.name[0] != '\0') {
        output.name = mesh.name;
    }
    for (cgltf_size i = 0; i < mesh.primitives_count; ++i) {
        if (!appendPrimitive(mesh.primitives[i], world, output, error)) return false;
    }
    return true;
}

void normalizeToEditorGrid(ImportedGltfMesh& output) {
    Vec3 minimum{
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max()
    };
    Vec3 maximum{
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest()
    };
    for (const Vec3& v : output.topology.verts) {
        minimum.x = std::min(minimum.x, v.x);
        minimum.y = std::min(minimum.y, v.y);
        minimum.z = std::min(minimum.z, v.z);
        maximum.x = std::max(maximum.x, v.x);
        maximum.y = std::max(maximum.y, v.y);
        maximum.z = std::max(maximum.z, v.z);
    }
    const float extent = std::max({
        maximum.x - minimum.x,
        maximum.y - minimum.y,
        maximum.z - minimum.z
    });
    const float scale = extent > 1e-6f ? 2.5f / extent : 1.0f;
    const float centerX = (minimum.x + maximum.x) * 0.5f;
    const float centerZ = (minimum.z + maximum.z) * 0.5f;
    for (Vec3& v : output.topology.verts) {
        v.x = (v.x - centerX) * scale;
        v.y = (v.y - minimum.y) * scale;
        v.z = (v.z - centerZ) * scale;
    }
}

}  // namespace

bool importGlb(const std::string& path, ImportedGltfMesh& output, std::string& error) {
    output = ImportedGltfMesh{};
    error.clear();

    if (path.empty()) {
        error = "Caminho do ficheiro GLB vazio.";
        return false;
    }
    std::error_code fsError;
    const std::uintmax_t fileSize = std::filesystem::file_size(path, fsError);
    if (fsError || fileSize < 20 || fileSize > kMaxFileBytes) {
        error = fsError ? "Não foi possível abrir o ficheiro GLB."
                        : "O ficheiro GLB está vazio ou excede 150 MB.";
        return false;
    }

    cgltf_options options{};
    cgltf_data* data = nullptr;
    cgltf_result result = cgltf_parse_file(&options, path.c_str(), &data);
    if (result != cgltf_result_success || data == nullptr) {
        error = "Falha ao analisar GLB: " + resultMessage(result);
        if (data != nullptr) cgltf_free(data);
        return false;
    }

    result = cgltf_load_buffers(&options, data, path.c_str());
    if (result != cgltf_result_success) {
        error = "Falha ao carregar os dados binários: " + resultMessage(result);
        cgltf_free(data);
        return false;
    }

    bool success = true;
    for (cgltf_size i = 0; i < data->nodes_count && success; ++i) {
        const cgltf_node& node = data->nodes[i];
        if (node.mesh == nullptr) continue;
        cgltf_float world[16];
        cgltf_node_transform_world(&node, world);
        success = appendMesh(*node.mesh, world, output, error);
    }

    // Some simple GLBs contain mesh data without a node hierarchy.
    if (success && output.topology.faces.empty()) {
        const cgltf_float identity[16] = {
            1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1
        };
        for (cgltf_size i = 0; i < data->meshes_count && success; ++i) {
            success = appendMesh(data->meshes[i], identity, output, error);
        }
    }
    cgltf_free(data);

    if (!success) return false;
    if (output.topology.verts.empty() || output.topology.faces.empty()) {
        error = "O GLB não contém malha triangular que possa ser importada.";
        return false;
    }
    if (output.vertexColors.size() != output.topology.verts.size()) {
        error = "Falha interna ao preparar as cores dos vértices.";
        return false;
    }

    normalizeToEditorGrid(output);
    if (output.name.empty()) output.name = "Tripo AI Model";
    if (output.name.size() > 72) output.name.resize(72);
    return true;
}

}  // namespace core
