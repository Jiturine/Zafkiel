#pragma once
#include "Core/Meta/Reflection/Refl.h"

namespace Zafkiel::Reflection
{
template <typename T>
    requires std::derived_from<T, Type>
const T *Type::As() const
{
    return static_cast<const T *>(this);
}

Enum &Enum::Add(auto value, const std::string &name)
{
    const auto found = std::ranges::find(items, name, &Item::name);
    if (found == items.end()) items.emplace_back(name, static_cast<int>(value));
    else found->value = static_cast<int>(value);
    return *this;
}

}
