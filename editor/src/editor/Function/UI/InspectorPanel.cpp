#include "editor/Function/UI/InspectorPanel.h"
#include "editor/Function/UI/EditorTheme.h"
#include "Function/Scene/World.h"
#include "Function/UI/ExpandableArea.h"
#include "Function/UI/StyledBox.h"
#include "Function/UI/UISystem.h"
#include <unicode/unistr.h>

namespace Zafkiel
{
namespace
{
template <typename T> std::string VectorText(const T &value, size_t count)
{
    std::string text = "(";
    for (size_t i = 0; i < count; ++i)
    {
        if (i) text += ", ";
        text += std::format("{:g}", static_cast<double>(value[i]));
    }
    return text + ")";
}

std::string DisplayString(std::string_view value)
{
    std::string text;
    for (const char ch : value)
    {
        if (ch == '\n') text += "\\n";
        else if (ch == '\r') text += "\\r";
        else if (ch == '\t') text += "\\t";
        else if (ch == '\0') text += "\\0";
        else text += ch;
    }
    if (text.size() > 512)
    {
        size_t end = 512;
        while (end && (static_cast<uint8>(text[end]) & 0xc0) == 0x80) --end;
        text = text.substr(0, end) + "…";
    }
    return text;
}

std::string ReflectValue(const Type *type, const AnyRef &value, uint32 depth = 0)
{
    if (depth > 4) return "…";
    if (type == GetType<UUID>()) return std::to_string(static_cast<uint64>(value.As<UUID>()));
    if (type == GetType<vec2>()) return VectorText(value.As<vec2>(), 2);
    if (type == GetType<vec3>()) return VectorText(value.As<vec3>(), 3);
    if (type == GetType<vec4>()) return VectorText(value.As<vec4>(), 4);
    if (type == GetType<quat>()) return VectorText(value.As<quat>(), 4);
    switch (type->GetCategory())
    {
    case TypeCategory::String: return DisplayString(value.As<std::string>());
    case TypeCategory::Enum: return type->As<Enum>()->GetValueName(value);
    case TypeCategory::Fundamental:
        switch (type->As<Fundamental>()->GetKind())
        {
            using enum FundamentalKind;
        case Bool: return value.As<bool>() ? "true" : "false";
        case Char: return std::string(1, value.As<char>());
        case Int8: return std::to_string(value.As<int8_t>());
        case Int16: return std::to_string(value.As<int16_t>());
        case Int32: return std::to_string(value.As<int32_t>());
        case Int64: return std::to_string(value.As<int64_t>());
        case UInt8: return std::to_string(value.As<uint8>());
        case UInt16: return std::to_string(value.As<uint16>());
        case UInt32: return std::to_string(value.As<uint32>());
        case UInt64: return std::to_string(value.As<uint64>());
        case Float: return std::format("{:g}", value.As<float>());
        case Double: return std::format("{:g}", value.As<double>());
        default: break;
        }
        break;
    case TypeCategory::Class:
    {
        std::string text = "{";
        for (const auto &property : type->As<Class>()->GetProperties())
        {
            if (text.size() > 1) text += ", ";
            const auto member = property->Call(value);
            text += property->GetName() + ": " + ReflectValue(property->GetTypeInfo(), member, depth + 1);
        }
        return text + "}";
    }
    case TypeCategory::List:
    {
        auto *list = type->As<List>();
        std::string text = "[";
        const auto count = list->GetSize(value);
        for (size_t i = 0; i < std::min<size_t>(count, 8); ++i)
        {
            if (i) text += ", ";
            const auto element = list->GetElem(i, value);
            text += ReflectValue(list->GetElemType(), element, depth + 1);
        }
        return text + (count > 8 ? ", …]" : "]");
    }
    case TypeCategory::Dict: return std::format("{} 项", type->As<Dict>()->GetSize(value));
    default: break;
    }
    return "未支持的类型：" + type->GetName();
}

std::string ScriptText(const ScriptValue &value)
{
    return std::visit([](const auto &item) -> std::string {
        using T = std::decay_t<decltype(item)>;
        if constexpr (std::is_same_v<T, std::monostate>) return "null";
        else if constexpr (std::is_same_v<T, ScriptEntityReference>) return "实体 " + std::to_string(static_cast<uint64>(item.uuid));
        else if constexpr (std::is_same_v<T, ScriptEnumValue>) return item.name.empty() ? std::to_string(item.value) : item.name;
        else if constexpr (std::is_same_v<T, char16_t>)
        {
            std::string text;
            icu::UnicodeString(static_cast<UChar>(item)).toUTF8String(text);
            return DisplayString(text);
        }
        else if constexpr (std::is_same_v<T, std::vector<ScriptValue>>)
        {
            std::string text = "[";
            for (size_t i = 0; i < std::min<size_t>(item.size(), 8); ++i)
            {
                if (i) text += ", ";
                text += ScriptText(item[i]);
            }
            return text + (item.size() > 8 ? ", …]" : "]");
        }
        else return ReflectValue(GetType<T>(), item);
    }, value);
}

// 仅 Inspector 使用的两列属性行；没有反射、对象绑定或属性编辑职责。
Ref<Widget> MakePropertyRow(const InspectorProperty &property, Ref<StyledText> &value)
{
    auto row = CreateWidget<Panel>();
    row->SetLayoutRule(LayoutRule::Horizontal)->SetSpace({.horizontal = 8});
    auto name = CreateWidget<StyledText>(property.name, EditorStyleNames::InspectorName);
    name->SetClipping(WidgetClipping::ClipToBounds);
    value = CreateWidget<StyledText>(property.value, EditorStyleNames::InspectorValue);
    value->SetClipping(WidgetClipping::ClipToBounds);
    row->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow).SetGrowFactor(0.45f)[name]);
    row->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow).SetGrowFactor(0.55f)[value]);
    auto box = CreateWidget<StyledBox>(EditorStyleNames::InspectorRow);
    box->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[row]);
    return box;
}
}

void InspectorPanel::Construct()
{
    title = CreateWidget<StyledText>("未选择节点", EditorStyleNames::PanelText);
    identity = CreateWidget<StyledText>("", EditorStyleNames::Placeholder);
    properties = CreateWidget<Panel>();
    properties->SetLayoutRule(LayoutRule::Vertical)->SetSpace({.vertical = 6});
    scroll = CreateWidget<ScrollView>();
    scroll->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[properties]);
    auto layout = CreateWidget<Panel>();
    layout->SetLayoutRule(LayoutRule::Vertical)->SetPadding({.left = 6, .right = 6, .top = 8, .bottom = 6})
        ->SetSpace({.vertical = 6});
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[title]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[identity]);
    layout->AddChild(Panel::Slot().SetSizeRule(SizeRule::Grow)[scroll]);
    SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[layout]);
}

void InspectorPanel::SetSelection(UUID uuid)
{
    if (selected == uuid) return;
    selected = uuid;
    selectionChanged = true;
    expansion.clear();
    scroll->SetScrollOffset(0);
}

void InspectorPanel::Update(World *world)
{
    std::vector<InspectorSection> snapshot;
    if (world && static_cast<uint64>(selected) != 0 && world->HasEntity(selected))
    {
        const auto entity = world->GetEntityByUUID(selected);
        title->SetText(entity.HasComponent<TagComponent>() ? entity.GetComponent<TagComponent>().name : "场景节点");
        identity->SetText("UUID: " + std::to_string(static_cast<uint64>(selected)));
        [&]<typename... T>(std::tuple<T...> *) {
            ([&] {
                using Component = T;
                if (!entity.HasComponent<Component>()) return;
                const auto *type = GetType<Component>()->template As<Class>();
                InspectorSection section{type->GetName(), {}};
                const AnyRef component = entity.GetComponent<Component>();
                for (const auto &property : type->GetProperties())
                {
                    const auto member = property->Call(component);
                    section.properties.push_back({property->GetName(), ReflectValue(property->GetTypeInfo(), member)});
                }
                snapshot.push_back(MoveTemp(section));
            }(), ...);
        }(static_cast<ComponentList *>(nullptr));
        for (const auto &script : world->GetScriptSystem().GetScripts(selected))
        {
            if (!script.instance) continue;
            InspectorSection section{script.className + "（脚本）", {}};
            for (const auto &field : script.instance->GetFields())
                if (field.IsVisible())
                    section.properties.push_back({field.name + (field.isReadOnly ? "（只读）" : ""),
                        field.type == ScriptFieldType::Unknown ? "未支持的类型：" + field.typeName
                            : ScriptText(script.instance->GetFieldValue(field.name))});
            snapshot.push_back(MoveTemp(section));
        }
    }
    else
    {
        title->SetText(static_cast<uint64>(selected) == 0 ? "未选择节点" : "节点已不存在");
        identity->SetText("");
    }
    if (snapshot == sections && !selectionChanged) return;
    bool sameShape = !selectionChanged && snapshot.size() == sections.size();
    selectionChanged = false;
    for (size_t i = 0; sameShape && i < snapshot.size(); ++i)
    {
        sameShape = snapshot[i].name == sections[i].name && snapshot[i].properties.size() == sections[i].properties.size();
        for (size_t j = 0; sameShape && j < snapshot[i].properties.size(); ++j)
            sameShape = snapshot[i].properties[j].name == sections[i].properties[j].name;
    }
    sections = MoveTemp(snapshot);
    if (!sameShape) Rebuild();
    else
    {
        size_t index = 0;
        for (const auto &section : sections)
            for (const auto &property : section.properties) values[index++]->SetText(property.value);
    }
}

void InspectorPanel::Rebuild()
{
    if (UISystem::IsInitialized()) UISystem::Instance().ClearWidgetInteraction(properties);
    properties->children.clear();
    values.clear();
    for (const auto &section : sections)
    {
        auto rows = CreateWidget<Panel>();
        rows->SetLayoutRule(LayoutRule::Vertical);
        for (const auto &property : section.properties)
        {
            Ref<StyledText> value;
            rows->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[MakePropertyRow(property, value)]);
            values.push_back(value);
        }
        auto body = CreateWidget<StyledBox>(EditorStyleNames::InspectorBody);
        body->SetContent(SingleWidgetSlot().SetSizeRule(SizeRule::Grow)[rows]);
        const bool expanded = !expansion.contains(section.name) || expansion.at(section.name);
        auto area = CreateWidget<ExpandableArea>(CreateWidget<StyledText>(section.name, EditorStyleNames::PanelText),
            body, expanded, EditorStyleNames::InspectorHeader);
        area->SetOnExpansionChanged([this, name = section.name](bool open) { expansion[name] = open; });
        properties->AddChild(Panel::Slot().SetSizeRule(SizeRule::Auto)[area]);
    }
}
}
