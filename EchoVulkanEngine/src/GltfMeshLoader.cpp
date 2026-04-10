#define _CRT_SECURE_NO_WARNINGS
#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <tiny_gltf.h>

#include "GltfMeshLoader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace
{
    struct Float3
    {
        float x;
        float y;
        float z;
    };

    const unsigned char* GetAccessorData(
        const tinygltf::Model& model,
        const tinygltf::Accessor& accessor,
        const tinygltf::BufferView& bufferView)
    {
        const tinygltf::Buffer& buffer = model.buffers[bufferView.buffer];
        return buffer.data.data() + bufferView.byteOffset + accessor.byteOffset;
    }

    size_t GetAccessorStride(
        const tinygltf::Accessor& accessor,
        const tinygltf::BufferView& bufferView)
    {
        const int byteStride = accessor.ByteStride(bufferView);
        if (byteStride > 0)
        {
            return static_cast<size_t>(byteStride);
        }

        const size_t componentSize = tinygltf::GetComponentSizeInBytes(accessor.componentType);
        const size_t componentCount = tinygltf::GetNumComponentsInType(accessor.type);
        return componentSize * componentCount;
    }

    Float3 ReadFloat3(
        const unsigned char* baseData,
        size_t stride,
        size_t index)
    {
        const float* values = reinterpret_cast<const float*>(baseData + stride * index);
        return Float3{ values[0], values[1], values[2] };
    }

    uint32_t ReadIndex(
        const unsigned char* baseData,
        size_t stride,
        size_t index,
        int componentType)
    {
        const unsigned char* element = baseData + stride * index;

        switch (componentType)
        {
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
            return *reinterpret_cast<const uint8_t*>(element);
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
            return *reinterpret_cast<const uint16_t*>(element);
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
            return *reinterpret_cast<const uint32_t*>(element);
        default:
            throw std::runtime_error("Tipo de indice glTF no soportado.");
        }
    }

    void RotateX(float& y, float& z, float angle)
    {
        const float cosAngle = std::cos(angle);
        const float sinAngle = std::sin(angle);
        const float rotatedY = y * cosAngle - z * sinAngle;
        const float rotatedZ = y * sinAngle + z * cosAngle;
        y = rotatedY;
        z = rotatedZ;
    }

    void RotateY(float& x, float& z, float angle)
    {
        const float cosAngle = std::cos(angle);
        const float sinAngle = std::sin(angle);
        const float rotatedX = x * cosAngle + z * sinAngle;
        const float rotatedZ = -x * sinAngle + z * cosAngle;
        x = rotatedX;
        z = rotatedZ;
    }
}

std::filesystem::path GltfMeshLoader::ResolveAssetPath(const std::filesystem::path& relativeAssetPath)
{
    if (relativeAssetPath.is_absolute() && std::filesystem::exists(relativeAssetPath))
    {
        return relativeAssetPath;
    }

    std::filesystem::path current = std::filesystem::current_path();
    for (int depth = 0; depth < 6; ++depth)
    {
        const std::filesystem::path candidate = current / relativeAssetPath;
        if (std::filesystem::exists(candidate))
        {
            return std::filesystem::weakly_canonical(candidate);
        }

        if (!current.has_parent_path())
        {
            break;
        }

        current = current.parent_path();
    }

    throw std::runtime_error("No se encontro el asset glTF: " + relativeAssetPath.string());
}

MeshData GltfMeshLoader::LoadFirstMesh(const std::filesystem::path& assetPath)
{
    tinygltf::TinyGLTF loader;
    tinygltf::Model model;
    std::string warnings;
    std::string errors;

    const bool loaded = loader.LoadBinaryFromFile(&model, &errors, &warnings, assetPath.string());
    if (!loaded)
    {
        throw std::runtime_error("No se pudo cargar el glTF: " + errors);
    }

    if (model.meshes.empty())
    {
        throw std::runtime_error("El glTF no contiene meshes.");
    }

    const tinygltf::Mesh& mesh = model.meshes.front();
    if (mesh.primitives.empty())
    {
        throw std::runtime_error("La mesh glTF no contiene primitives.");
    }

    const tinygltf::Primitive& primitive = mesh.primitives.front();
    if (primitive.mode != TINYGLTF_MODE_TRIANGLES)
    {
        throw std::runtime_error("Solo se soportan primitives trianguladas.");
    }

    const auto positionAttributeIt = primitive.attributes.find("POSITION");
    if (positionAttributeIt == primitive.attributes.end())
    {
        throw std::runtime_error("La mesh glTF no contiene POSITION.");
    }

    const tinygltf::Accessor& positionAccessor = model.accessors[positionAttributeIt->second];
    const tinygltf::BufferView& positionBufferView = model.bufferViews[positionAccessor.bufferView];
    const unsigned char* positionData = GetAccessorData(model, positionAccessor, positionBufferView);
    const size_t positionStride = GetAccessorStride(positionAccessor, positionBufferView);

    MeshData meshData;
    meshData.vertices.reserve(positionAccessor.count);

    for (size_t vertexIndex = 0; vertexIndex < positionAccessor.count; ++vertexIndex)
    {
        const Float3 position = ReadFloat3(positionData, positionStride, vertexIndex);
        meshData.vertices.push_back(Vertex{
            { position.x, position.y, position.z },
            { 0.85f, 0.85f, 0.9f }
        });
    }

    if (primitive.indices >= 0)
    {
        const tinygltf::Accessor& indexAccessor = model.accessors[primitive.indices];
        const tinygltf::BufferView& indexBufferView = model.bufferViews[indexAccessor.bufferView];
        const unsigned char* indexData = GetAccessorData(model, indexAccessor, indexBufferView);
        const size_t indexStride = GetAccessorStride(indexAccessor, indexBufferView);

        meshData.indices.reserve(indexAccessor.count);
        for (size_t index = 0; index < indexAccessor.count; ++index)
        {
            meshData.indices.push_back(ReadIndex(indexData, indexStride, index, indexAccessor.componentType));
        }
    }
    else
    {
        meshData.indices.resize(meshData.vertices.size());
        for (uint32_t index = 0; index < meshData.indices.size(); ++index)
        {
            meshData.indices[index] = index;
        }
    }

    NormalizeForCurrentRenderer(meshData);
    return meshData;
}

void GltfMeshLoader::NormalizeForCurrentRenderer(MeshData& meshData)
{
    if (meshData.vertices.empty())
    {
        throw std::runtime_error("La mesh importada no contiene vertices.");
    }

    std::array<float, 3> minPosition = {
        meshData.vertices[0].position[0],
        meshData.vertices[0].position[1],
        meshData.vertices[0].position[2]
    };
    std::array<float, 3> maxPosition = minPosition;

    for (const Vertex& vertex : meshData.vertices)
    {
        for (size_t component = 0; component < 3; ++component)
        {
            minPosition[component] = std::min(minPosition[component], vertex.position[component]);
            maxPosition[component] = std::max(maxPosition[component], vertex.position[component]);
        }
    }

    const std::array<float, 3> center = {
        (minPosition[0] + maxPosition[0]) * 0.5f,
        (minPosition[1] + maxPosition[1]) * 0.5f,
        (minPosition[2] + maxPosition[2]) * 0.5f
    };
    const float extentX = maxPosition[0] - minPosition[0];
    const float extentY = maxPosition[1] - minPosition[1];
    const float extentZ = maxPosition[2] - minPosition[2];
    const float maxExtent = std::max({ extentX, extentY, extentZ, 1.0e-5f });
    const float scale = 0.8f / maxExtent;

    // Esta normalizacion es temporal y pedagogica: encaja la mesh en el clip
    // space actual hasta que añadamos camara y una proyeccion real.
    constexpr float rotationX = -0.55f;
    constexpr float rotationY = 0.75f;

    for (Vertex& vertex : meshData.vertices)
    {
        float x = (vertex.position[0] - center[0]) * scale;
        float y = (vertex.position[1] - center[1]) * scale;
        float z = (vertex.position[2] - center[2]) * scale;

        RotateY(x, z, rotationY);
        RotateX(y, z, rotationX);

        vertex.position[0] = x;
        vertex.position[1] = y;
        vertex.position[2] = z;

        vertex.color[0] = std::clamp(0.5f + x, 0.1f, 1.0f);
        vertex.color[1] = std::clamp(0.5f + y, 0.1f, 1.0f);
        vertex.color[2] = std::clamp(0.7f + z, 0.1f, 1.0f);
    }
}
