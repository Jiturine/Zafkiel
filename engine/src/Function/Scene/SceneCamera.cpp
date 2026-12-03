#include "Function/Scene/SceneCamera.h"

namespace Zafkiel
{
MainCameraStatus UpdateSceneMainCamera(World &world, Camera &camera, UUID &previousEntity,
                                      uint32 width, uint32 height)
{
    Entity selected = Entity::null;
    uint32 count = 0;
    world.Each<CameraComponent>([&](Entity entity, CameraComponent &component) {
        if (component.isMainCamera) { selected = entity; ++count; }
    });
    if (!count) return MainCameraStatus::Missing;
    if (count > 1) return MainCameraStatus::Multiple;
    if (!selected.GetComponent<CameraComponent>().UpdateCamera(camera, selected.GetWorldMatrix(), width, height))
        return MainCameraStatus::Invalid;
    if (previousEntity != selected.GetUUID())
    {
        previousEntity = selected.GetUUID();
        camera.MarkCut();
    }
    return MainCameraStatus::Ready;
}

const char *DescribeMainCameraStatus(MainCameraStatus status)
{
    switch (status)
    {
    case MainCameraStatus::Ready: return "";
    case MainCameraStatus::Missing: return "场景没有主相机";
    case MainCameraStatus::Multiple: return "场景存在多个主相机";
    case MainCameraStatus::Invalid: return "主相机的投影或变换无效";
    }
    return "主相机状态无效";
}
}
