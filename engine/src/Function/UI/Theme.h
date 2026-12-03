#pragma once

#include <any>
#include <typeindex>

#include "Core/Base/Memory.h"

namespace Zafkiel
{

class Theme : public RefCounted
{
  public:
    explicit Theme(Ref<Theme> parent = nullptr) : parent(MoveTemp(parent)) {}

    template <typename StyleType>
    Theme *SetStyle(std::string name, StyleType style)
    {
        styles[typeid(StyleType)].insert_or_assign(MoveTemp(name), MoveTemp(style));
        return this;
    }

    template <typename StyleType>
    const StyleType *FindStyle(const std::string &name) const
    {
        auto typeIterator = styles.find(typeid(StyleType));
        if (typeIterator != styles.end())
        {
            auto styleIterator = typeIterator->second.find(name);
            if (styleIterator != typeIterator->second.end())
                return std::any_cast<StyleType>(&styleIterator->second);
        }
        return parent ? parent->FindStyle<StyleType>(name) : nullptr;
    }

    Ref<Theme> GetParent() const { return parent; }

  private:
    using NamedStyles = std::unordered_map<std::string, std::any>;

    Ref<Theme> parent;
    std::unordered_map<std::type_index, NamedStyles> styles;
};

}
