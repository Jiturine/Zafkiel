#pragma once

namespace Zafkiel
{
class ScriptGlue
{
  public:
    static void AddInternalCalls();
    static void RegisterComponents();
    // 宿主决定脚本是否接收输入，独立 Runtime 默认开放；不影响编辑器自身的原生输入查询。
    static void SetInputEnabled(bool enabled);
};
}
