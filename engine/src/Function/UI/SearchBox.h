#pragma once

#include "Function/UI/EditableTextBox.h"

namespace Zafkiel
{

class SearchBox : public EditableTextBox
{
  public:
    void Construct(std::string text = {}, std::string styleName = "SearchBox",
                   Ref<Theme> theme = nullptr);

    SearchBox *SetOnSearchTextChanged(Delegate<void(const std::string &)> delegate);
    SearchBox *ClearSearch();

  private:
    Delegate<void(const std::string &)> onSearchTextChanged;
};

}
