#pragma once

#include "Function/Scene/World.h"

namespace Zafkiel
{
enum class MainCameraStatus { Ready, Missing, Multiple, Invalid };

// 宿主保存上一次的实体 UUID；主相机改变时只通知 Camera 跳切，不保存渲染算法状态。
MainCameraStatus UpdateSceneMainCamera(World &world, Camera &camera, UUID &previousEntity,
                                      uint32 width, uint32 height);
const char *DescribeMainCameraStatus(MainCameraStatus status);
}
