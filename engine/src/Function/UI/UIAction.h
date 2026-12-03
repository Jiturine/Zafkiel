#pragma once

namespace Zafkiel
{

struct UIAction
{
    std::function<void()> execute;
    std::function<bool()> canExecute;
    std::function<bool()> isChecked;

    bool CanExecute() const { return !canExecute || canExecute(); }
    bool IsChecked() const { return isChecked && isChecked(); }

    void Execute() const
    {
        if (execute && CanExecute())
            execute();
    }
};

}
