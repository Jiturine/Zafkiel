#include "Core/Meta/Serializer/BinarySerializer.h"
#include "Resource/MeshAsset.h"
#include "Resource/AssetLoaders/MeshLoader.h"
#include "Platform/Filesystem/Filesystem.h"
#include <span>

namespace Zafkiel
{

Ref<Asset> MeshLoader::Load(const Ref<FileAssetMetadata> &metadata, const Path &assetDirectory)
{
    ScopedBuffer data = FileSystem::ReadBytes(assetDirectory / metadata->filePath);
    // 磁盘数据可能被截断；按现有 mesh 格式做有边界的读取，避免通用解析器越界。
    std::span<const uint8> remaining(data.Data<uint8>(), data.Size<uint8>());
    auto tag = [&](BinaryTag expected) {
        if (remaining.empty() || remaining.front() != static_cast<uint8>(expected)) return false;
        remaining = remaining.subspan(1);
        return true;
    };
    auto readSize = [&](uint32 &size) {
        if (remaining.size() < sizeof(size)) return false;
        memcpy(&size, remaining.data(), sizeof(size));
        remaining = remaining.subspan(sizeof(size));
        return size <= remaining.size();
    };
    std::span<const uint8> vertexBytes, indexBytes;
    bool valid = tag(BinaryTag::MapBegin);
    while (valid && !remaining.empty() && remaining.front() != static_cast<uint8>(BinaryTag::MapEnd))
    {
        uint32 nameSize = 0, byteSize = 0;
        valid = tag(BinaryTag::String) && readSize(nameSize);
        if (!valid) break;
        const std::string_view name(reinterpret_cast<const char *>(remaining.data()), nameSize);
        remaining = remaining.subspan(nameSize);
        valid = tag(BinaryTag::Pack) && readSize(byteSize);
        if (!valid) break;
        const auto bytes = remaining.first(byteSize);
        remaining = remaining.subspan(byteSize);
        if (name == "Vertices" && vertexBytes.empty()) vertexBytes = bytes;
        else if (name == "Indices" && indexBytes.empty()) indexBytes = bytes;
        else valid = false;
    }
    if (!valid || !tag(BinaryTag::MapEnd) || !remaining.empty() ||
        vertexBytes.empty() || vertexBytes.size() % sizeof(MeshVertex) != 0 ||
        indexBytes.empty() || indexBytes.size() % sizeof(uint32) != 0)
    {
        Log::Error("Invalid mesh data: {}", metadata->filePath.string());
        return nullptr;
    }
    // 紧凑数据不保证满足顶点结构体的对齐要求，不能直接转换指针读取。
    std::vector<MeshVertex> vertices(vertexBytes.size() / sizeof(MeshVertex));
    std::vector<uint32> indices(indexBytes.size() / sizeof(uint32));
    memcpy(vertices.data(), vertexBytes.data(), vertexBytes.size());
    memcpy(indices.data(), indexBytes.data(), indexBytes.size());
    if (indices.size() % 3 != 0 ||
        std::ranges::any_of(indices, [&](uint32 index) { return index >= vertices.size(); }))
    {
        Log::Error("Mesh contains invalid triangle indices: {}", metadata->filePath.string());
        return nullptr;
    }

    Ref<MeshAsset> meshAsset = CreateRef<MeshAsset>(metadata->handle, MoveTemp(vertices), MoveTemp(indices));
    return meshAsset;
}

}
