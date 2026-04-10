#pragma once

#include "Vertex.h"

#include <cstdint>
#include <filesystem>
#include <vector>

struct MeshData
{
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};

class GltfMeshLoader
{
public:
    static std::filesystem::path ResolveAssetPath(const std::filesystem::path& relativeAssetPath);
    static MeshData LoadFirstMesh(const std::filesystem::path& assetPath);

private:
    static void NormalizeForCurrentRenderer(MeshData& meshData);
};
