#include "Function/Render/RenderTarget.h"
#include "Function/RHI/RHICommandList.h"

namespace Zafkiel
{
bool RenderTarget::Update(const RHITextureDesc &desc)
{
    if (texture)
    {
        const auto &old = texture->GetDesc();
        if (old.width == desc.width && old.height == desc.height && old.format == desc.format &&
            old.usages == desc.usages && old.wrap == desc.wrap && old.filter == desc.filter &&
            old.sampleCount == desc.sampleCount && old.mipLevels == desc.mipLevels &&
            old.arrayLayers == desc.arrayLayers && old.dimension == desc.dimension &&
            old.initialState == desc.initialState)
            return false;
    }
    auto replacement = GlobalRHICmdList->CreateTexture(desc);
    // 同时保护已经录制命令、但尚未 Submit 时就替换纹理的情况。
    if (texture)
        GlobalRHICmdList->RetainForSubmission(texture);
    for (auto &view : views)
        GlobalRHICmdList->RetainForSubmission(view.texture);
    views.clear();
    texture = MoveTemp(replacement);
    return true;
}
Ref<RHITexture> RenderTarget::GetView(const RHITextureViewDesc &desc)
{
    if (!texture)
        Log::Fatal("RenderTarget view requires allocated storage");
    auto normalized = desc;
    normalized.subresources = ResolveTextureSubresourceRange(texture->GetDesc(), desc);
    const auto &r = normalized.subresources;
    for (const auto &entry : views)
    {
        const auto &e = entry.desc.subresources;
        if (entry.desc.dimension == desc.dimension && e.baseMipLevel == r.baseMipLevel &&
            e.mipLevelCount == r.mipLevelCount && e.baseArrayLayer == r.baseArrayLayer &&
            e.arrayLayerCount == r.arrayLayerCount)
            return entry.texture;
    }
    auto view = GlobalRHICmdList->CreateTextureView(texture.get(), normalized);
    views.push_back({normalized, view});
    return view;
}
}
