#include "Resource/AssetLoaders/Texture2DLoader.h"
#include "Platform/Filesystem/Filesystem.h"
#include <stb_image.h>
#include <glm/gtc/packing.hpp>
#include <limits>

namespace Zafkiel
{

Ref<Asset> Texture2DLoader::Load(const Ref<FileAssetMetadata> &textureMetadata, const Path &assetDirectory)
{
    int width = 0, height = 0, channels = 0;
    Path texturePath = assetDirectory / textureMetadata->filePath;

    const auto format = textureMetadata->detail.As<Texture2DMetadata>().format;
    const bool halfFloat = format == ImageFormat::RGB16F || format == ImageFormat::RGBA16F;
    const bool fullFloat = format == ImageFormat::RGB32F || format == ImageFormat::RGBA32F || format == ImageFormat::R32F;
    const bool bgr = format == ImageFormat::BGR8 || format == ImageFormat::BGRA8 ||
        format == ImageFormat::BGR8_sRGB || format == ImageFormat::BGRA8_sRGB;
    if (format == ImageFormat::None || format == ImageFormat::R32UI ||
        format == ImageFormat::DEPTH24STENCIL8 || format == ImageFormat::DEPTH32F)
    {
        Log::Error("Image file cannot be loaded as texture format {}", static_cast<int>(format));
        return nullptr;
    }
    const auto desiredChannels = ImageFormatToChannels(format);
    void *pixels = halfFloat || fullFloat
        ? static_cast<void *>(stbi_loadf(texturePath.string().c_str(), &width, &height, &channels, desiredChannels))
        : static_cast<void *>(stbi_load(texturePath.string().c_str(), &width, &height, &channels, desiredChannels));
    if (!pixels)
    {
        Log::Error("Failed to load image '{}': {}", texturePath.string(), stbi_failure_reason());
        return nullptr;
    }
    const uint64 size = static_cast<uint64>(width) * height * ImageFormatToBytes(format);
    if (width <= 0 || height <= 0 || size > std::numeric_limits<uint32>::max())
    {
        stbi_image_free(pixels);
        Log::Error("Texture dimensions exceed the supported buffer size: {}", texturePath.string());
        return nullptr;
    }
    Texture2DDesc desc
    {
        .width = static_cast<uint32>(width),
        .height = static_cast<uint32>(height),
        .format = format,
    };

    ScopedBuffer buffer(static_cast<uint32>(size));
    if (halfFloat)
    {
        auto *output = buffer.Data<uint16>();
        const auto *input = static_cast<const float *>(pixels);
        for (uint64 i = 0; i < size / sizeof(uint16); ++i) output[i] = glm::packHalf1x16(input[i]);
    }
    else
    {
        memcpy(buffer.Data<uint8>(), pixels, size);
        // stb_image 输出 RGB 顺序，BGR 格式必须实际交换分量。
        if (bgr)
            for (uint64 i = 0; i < size; i += desiredChannels)
                std::swap(buffer.Data<uint8>()[i], buffer.Data<uint8>()[i + 2]);
    }
    Ref<Texture2DAsset> texture = CreateRef<Texture2DAsset>(textureMetadata->handle, desc, MoveTemp(buffer));

    stbi_image_free(pixels);

    return texture;
}

}
