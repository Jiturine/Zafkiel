#include "Function/UI/SearchBox.h"

namespace Zafkiel
{

void SearchBox::Construct(std::string text, std::string styleName, Ref<Theme> theme)
{
    EditableTextBox::Construct(MoveTemp(text), MoveTemp(styleName), MoveTemp(theme));
    SetOnTextChanged([this](const std::string &value) {
        if (onSearchTextChanged.IsBound())
            onSearchTextChanged.Execute(value);
    });
}

SearchBox *SearchBox::SetOnSearchTextChanged(Delegate<void(const std::string &)> delegate)
{
    onSearchTextChanged = MoveTemp(delegate);
    return this;
}

SearchBox *SearchBox::ClearSearch()
{
    SetText({});
    if (onSearchTextChanged.IsBound())
        onSearchTextChanged.Execute(GetText());
    return this;
}

}
