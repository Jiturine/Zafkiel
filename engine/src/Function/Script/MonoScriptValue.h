#pragma once

#include "Function/Script/ScriptLanguage.h"
#include <mono/metadata/object.h>

namespace Zafkiel
{
// Mono 类型只在后端中出现；外层只接触字段描述和按值保存的 ScriptValue。
ScriptFieldInfo DescribeMonoScriptField(MonoClassField *field);
ScriptValue ReadMonoScriptValue(MonoType *type, MonoObject *value, uint32 depth = 0);
bool WriteMonoScriptField(MonoObject *instance, MonoClassField *field, const ScriptValue &value);
}
