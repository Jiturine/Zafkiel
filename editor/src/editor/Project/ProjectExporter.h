#pragma once
#include "Core/Project/Project.h"
#include "Core/Base/GraphicsAPI.h"

namespace Zafkiel
{
// 当前平台的松散文件发布；与控件、原生文件对话框无关，便于独立验证。
bool ExportProject(const Project &project, const Path &runtimeTemplate, const Path &destination,
                   GraphicsAPI api, std::string &message);
}
