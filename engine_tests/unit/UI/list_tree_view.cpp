#include <catch2/catch_test_macros.hpp>

#include <Function/UI/ListView.h>
#include <Function/UI/TreeView.h>

using namespace Zafkiel;

namespace
{

class FixedWidget : public Widget
{
  public:
    vec2 GetDesiredSize() const override { return vec2(100.0f, 20.0f); }
};

}

TEST_CASE("SelectionModel keeps selection state outside generated rows")
{
    SelectionModel<int> selection;
    int changes = 0;
    selection.SetOnSelectionChanged([&changes](const auto &) { ++changes; });

    selection.Select(2);
    selection.Select(2);
    REQUIRE(selection.IsSelected(2));
    REQUIRE(changes == 1);

    selection.RetainOnly({1, 3});
    REQUIRE(selection.GetSelectedItems().empty());
    REQUIRE(changes == 2);
}

TEST_CASE("ListView rebuilds generated rows and preserves valid selection")
{
    auto list = CreateWidget<ListView<int>>();
    list->SetRowContentFactory([](const int &) -> Ref<Widget> { return CreateRef<FixedWidget>(); });
    list->SetItems({1, 2, 3});
    list->SelectItem(2);

    REQUIRE(list->GetRows().size() == 3);
    REQUIRE(list->GetRows()[1]->IsSelected());

    list->SetItems({2, 4});
    REQUIRE(list->GetRows().size() == 2);
    REQUIRE(list->GetRows()[0]->IsSelected());

    list->SetItems({4});
    REQUIRE(list->GetSelectionModel().GetSelectedItems().empty());
}

TEST_CASE("ListView reflects direct selection model changes in generated rows")
{
    auto list = CreateWidget<ListView<int>>();
    list->SetItems({1, 2});
    list->GetSelectionModel().Select(2);
    REQUIRE(list->GetRows()[1]->IsSelected());
}

TEST_CASE("ListView keyboard navigation follows visible order")
{
    auto list = CreateWidget<ListView<int>>();
    list->SetItems({10, 20, 30});

    KeyEvent down(KeyCode::Down, Scancode::Down, KeyModifier::None, false);
    REQUIRE(list->OnKeyDown({}, down).IsHandled());
    REQUIRE(list->GetSelectionModel().IsSelected(10));
    list->OnKeyDown({}, down);
    REQUIRE(list->GetSelectionModel().IsSelected(20));

    KeyEvent end(KeyCode::End, Scancode::End, KeyModifier::None, false);
    list->OnKeyDown({}, end);
    REQUIRE(list->GetSelectionModel().IsSelected(30));
}

TEST_CASE("TreeView flattens only expanded branches")
{
    auto tree = CreateWidget<TreeView<int>>();
    tree->SetChildrenProvider([](const int &item) {
        if (item == 1) return std::vector{2, 3};
        if (item == 2) return std::vector{4};
        return std::vector<int>{};
    });
    tree->SetRootItems({1, 5});
    REQUIRE(tree->GetVisibleItems() == std::vector{1, 5});

    tree->SetItemExpanded(1, true);
    REQUIRE(tree->GetVisibleItems() == std::vector{1, 2, 3, 5});
    REQUIRE(tree->GetVisibleRowInfo()[1].depth == 1);

    tree->SetItemExpanded(2, true);
    REQUIRE(tree->GetVisibleItems() == std::vector{1, 2, 4, 3, 5});
    REQUIRE(tree->GetVisibleRowInfo()[2].depth == 2);

    tree->SetItemExpanded(1, false);
    REQUIRE(tree->GetVisibleItems() == std::vector{1, 5});
    tree->SetItemExpanded(1, true);
    REQUIRE(tree->GetVisibleItems() == std::vector{1, 2, 4, 3, 5});
}

TEST_CASE("TreeView left and right keys navigate hierarchy")
{
    auto tree = CreateWidget<TreeView<int>>();
    tree->SetChildrenProvider([](const int &item) {
        return item == 1 ? std::vector{2} : std::vector<int>{};
    });
    tree->SetRootItems({1});
    tree->SelectItem(1);

    KeyEvent right(KeyCode::Right, Scancode::Right, KeyModifier::None, false);
    tree->OnKeyDown({}, right);
    REQUIRE(tree->IsItemExpanded(1));
    tree->OnKeyDown({}, right);
    REQUIRE(tree->GetSelectionModel().IsSelected(2));

    KeyEvent left(KeyCode::Left, Scancode::Left, KeyModifier::None, false);
    tree->OnKeyDown({}, left);
    REQUIRE(tree->GetSelectionModel().IsSelected(1));
    tree->OnKeyDown({}, left);
    REQUIRE_FALSE(tree->IsItemExpanded(1));
}

TEST_CASE("TreeView filtering retains matching ancestors and reveals matching descendants")
{
    auto tree = CreateWidget<TreeView<int>>();
    tree->SetChildrenProvider([](const int &item) {
        if (item == 1) return std::vector{2, 3};
        if (item == 2) return std::vector{4};
        return std::vector<int>{};
    });
    tree->SetRootItems({1, 5});

    tree->SetItemFilter([](const int &item) { return item == 4; });
    REQUIRE(tree->GetVisibleItems() == std::vector{1, 2, 4});
    REQUIRE(tree->GetVisibleRowInfo()[0].isExpanded);
    REQUIRE(tree->GetVisibleRowInfo()[1].isExpanded);

    tree->SetItemFilter({});
    REQUIRE(tree->GetVisibleItems() == std::vector{1, 5});
}
