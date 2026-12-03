#include "editor/Function/UI/EditorTheme.h"

#include "Function/UI/Style.h"

namespace Zafkiel
{

Ref<Theme> EditorTheme::Create(const Ref<Font> &font)
{
    auto theme = CreateRef<Theme>();

    theme->SetStyle<BoxStyle>(EditorStyleNames::Workspace, {
        .background = Brush::Solid(vec4(0.045f, 0.05f, 0.065f, 1.0f)),
    });
    theme->SetStyle<BoxStyle>(EditorStyleNames::StatusBar, {
        .background = Brush::Solid(vec4(0.075f, 0.082f, 0.105f, 1.0f)),
        .contentPadding = {.top = 3, .bottom = 3, .left = 8, .right = 8},
    });
    theme->SetStyle<TextStyle>(EditorStyleNames::PanelText, {.font = font, .fontSize = 16, .color = vec3(0.90f)});
    theme->SetStyle<TextStyle>(EditorStyleNames::Placeholder, {.font = font, .fontSize = 16, .color = vec3(0.58f, 0.62f, 0.70f)});
    ButtonStyle toolbar{
        .normal = Brush::Solid(vec4(0.15f, 0.17f, 0.21f, 1)),
        .hovered = Brush::Solid(vec4(0.22f, 0.26f, 0.33f, 1)),
        .pressed = Brush::Solid(vec4(0.10f, 0.28f, 0.44f, 1)),
        .disabled = Brush::Solid(vec4(0.085f, 0.09f, 0.11f, 1)),
        .contentPadding = {.top = 3, .bottom = 3, .left = 10, .right = 10},
        .pressedContentPadding = {.top = 4, .bottom = 2, .left = 10, .right = 10},
        .minimumSize = vec2(56, 30),
    };
    theme->SetStyle<ButtonStyle>(EditorStyleNames::ToolbarButton, toolbar);
    auto play = toolbar;
    play.normal = Brush::Solid(vec4(0.10f, 0.30f, 0.23f, 1));
    play.hovered = Brush::Solid(vec4(0.12f, 0.41f, 0.30f, 1));
    theme->SetStyle<ButtonStyle>(EditorStyleNames::PlayButton, play);
    auto stop = toolbar;
    stop.normal = Brush::Solid(vec4(0.34f, 0.15f, 0.17f, 1));
    stop.hovered = Brush::Solid(vec4(0.48f, 0.19f, 0.22f, 1));
    theme->SetStyle<ButtonStyle>(EditorStyleNames::StopButton, stop);
    ButtonStyle row{
        .normal = Brush::None(),
        .hovered = Brush::Solid(vec4(0.15f, 0.18f, 0.23f, 1)),
        .pressed = Brush::Solid(vec4(0.10f, 0.27f, 0.43f, 1)),
        .disabled = Brush::None(),
        .contentPadding = {.top = 3, .bottom = 3, .left = 6, .right = 6},
        .pressedContentPadding = {.top = 3, .bottom = 3, .left = 6, .right = 6},
        .minimumSize = vec2(0, 28),
    };
    theme->SetStyle<ButtonStyle>(EditorStyleNames::AssetRow, row);
    row.normal = Brush::Solid(vec4(0.10f, 0.30f, 0.49f, 1));
    theme->SetStyle<ButtonStyle>(EditorStyleNames::AssetRowSelected, row);
    theme->SetStyle<ExpandableAreaStyle>("ExpandableArea", {.indicatorColor = vec4(0.48f, 0.65f, 0.86f, 1)});
    auto inspectorHeader = row;
    inspectorHeader.normal = Brush::Solid(vec4(0.14f, 0.16f, 0.20f, 1));
    inspectorHeader.contentPadding = {.top = 4, .bottom = 4, .left = 6, .right = 6};
    theme->SetStyle<ButtonStyle>(EditorStyleNames::InspectorHeader, inspectorHeader);
    theme->SetStyle<BoxStyle>(EditorStyleNames::InspectorBody, {
        .background = Brush::Solid(vec4(0.075f, 0.085f, 0.11f, 1)),
        .contentPadding = {.top = 4, .bottom = 4, .left = 8, .right = 4},
    });
    theme->SetStyle<BoxStyle>(EditorStyleNames::InspectorRow, {
        .contentPadding = {.top = 3, .bottom = 3, .left = 2, .right = 2},
        .minimumSize = vec2(0, 26),
    });
    theme->SetStyle<TextStyle>(EditorStyleNames::InspectorName, {.font = font, .fontSize = 14, .color = vec3(0.65f, 0.70f, 0.79f)});
    theme->SetStyle<TextStyle>(EditorStyleNames::InspectorValue, {.font = font, .fontSize = 14, .color = vec3(0.92f)});
    theme->SetStyle<ButtonStyle>(EditorStyleNames::DockTabClose, {
        .normal = Brush::None(),
        .hovered = Brush::Solid(vec4(0.46f, 0.19f, 0.22f, 1)),
        .pressed = Brush::Solid(vec4(0.30f, 0.10f, 0.13f, 1)),
        .minimumSize = vec2(20, 20),
    });

    theme->SetStyle<BoxStyle>(EditorStyleNames::MenuBar, {
        .background = Brush::Solid(vec4(0.10f, 0.11f, 0.14f, 1.0f)),
        .contentPadding = {.top = 2.0f, .bottom = 2.0f, .left = 6.0f, .right = 6.0f},
    });
    theme->SetStyle<ButtonStyle>(EditorStyleNames::MenuBarButton, {
        .normal = Brush::None(),
        .hovered = Brush::Solid(vec4(0.20f, 0.22f, 0.28f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.13f, 0.30f, 0.46f, 1.0f)),
        .disabled = Brush::None(),
        .contentPadding = {.top = 4.0f, .bottom = 4.0f, .left = 8.0f, .right = 8.0f},
        .pressedContentPadding = {.top = 5.0f, .bottom = 3.0f, .left = 8.0f, .right = 8.0f},
    });
    theme->SetStyle<TextStyle>(EditorStyleNames::MenuBarText, {
        .font = font,
        .fontSize = 18.0f,
        .color = vec3(0.94f),
    });

    theme->SetStyle<BoxStyle>(EditorStyleNames::MenuPopup, {
        .background = Brush::Solid(vec4(0.075f, 0.082f, 0.105f, 1.0f)),
        .contentPadding = {.top = 3.0f, .bottom = 3.0f, .left = 3.0f, .right = 3.0f},
        .minimumSize = vec2(150.0f, 0.0f),
    });
    theme->SetStyle<ButtonStyle>(EditorStyleNames::MenuItem, {
        .normal = Brush::None(),
        .hovered = Brush::Solid(vec4(0.12f, 0.32f, 0.52f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.09f, 0.24f, 0.40f, 1.0f)),
        .disabled = Brush::None(),
        .contentPadding = {.top = 5.0f, .bottom = 5.0f, .left = 10.0f, .right = 24.0f},
        .pressedContentPadding = {.top = 6.0f, .bottom = 4.0f, .left = 10.0f, .right = 24.0f},
        .minimumSize = vec2(144.0f, 0.0f),
    });
    theme->SetStyle<TextStyle>(EditorStyleNames::MenuText, {
        .font = font,
        .fontSize = 17.0f,
        .color = vec3(0.94f),
    });
    theme->SetStyle<TextStyle>(EditorStyleNames::MenuTextDisabled, {
        .font = font,
        .fontSize = 17.0f,
        .color = vec3(0.42f),
    });

    theme->SetStyle<BoxStyle>(EditorStyleNames::DockPanel, {
        .background = Brush::Solid(vec4(0.10f, 0.11f, 0.14f, 1.0f)),
        .border = Brush::Solid(vec4(0.34f, 0.38f, 0.46f, 1.0f)),
        .borderWidth = 1.0f,
    });
    auto focusedPanel = *theme->FindStyle<BoxStyle>(EditorStyleNames::DockPanel);
    focusedPanel.border = Brush::Solid(vec4(0.18f, 0.48f, 0.74f, 1));
    theme->SetStyle<BoxStyle>(EditorStyleNames::DockPanelFocused, focusedPanel);
    theme->SetStyle<SplitterStyle>(EditorStyleNames::DockSplitter, {
        .normal = Brush::Solid(vec4(0.045f, 0.05f, 0.065f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.28f, 0.34f, 0.43f, 1.0f)),
        .resizing = Brush::Solid(vec4(0.12f, 0.42f, 0.68f, 1.0f)),
        .handleSize = 5.0f,
        .hitDetectionSize = 10.0f,
    });
    theme->SetStyle<BoxStyle>(EditorStyleNames::DockTabBar, {
        .background = Brush::Solid(vec4(0.075f, 0.082f, 0.105f, 1.0f)),
        .minimumSize = vec2(0.0f, 34.0f),
    });
    theme->SetStyle<ButtonStyle>(EditorStyleNames::DockTabActive, {
        .normal = Brush::Solid(vec4(0.16f, 0.18f, 0.23f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.19f, 0.22f, 0.28f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.12f, 0.14f, 0.18f, 1.0f)),
        .disabled = Brush::Solid(vec4(0.12f, 0.13f, 0.16f, 1.0f)),
        .contentPadding = {.top = 6.0f, .bottom = 6.0f, .left = 12.0f, .right = 12.0f},
        .pressedContentPadding = {.top = 7.0f, .bottom = 5.0f, .left = 12.0f, .right = 12.0f},
        .minimumSize = vec2(90.0f, 34.0f),
    });
    theme->SetStyle<ButtonStyle>(EditorStyleNames::DockTabInactive, {
        .normal = Brush::Solid(vec4(0.10f, 0.11f, 0.14f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.15f, 0.17f, 0.21f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.12f, 0.14f, 0.18f, 1.0f)),
        .disabled = Brush::Solid(vec4(0.09f, 0.10f, 0.12f, 1.0f)),
        .contentPadding = {.top = 6.0f, .bottom = 6.0f, .left = 12.0f, .right = 12.0f},
        .pressedContentPadding = {.top = 7.0f, .bottom = 5.0f, .left = 12.0f, .right = 12.0f},
        .minimumSize = vec2(90.0f, 34.0f),
    });
    theme->SetStyle<TextStyle>(EditorStyleNames::DockTabText, {
        .font = font,
        .fontSize = 17.0f,
        .color = vec3(0.90f),
    });
    theme->SetStyle<EditorDockingStyle>(EditorStyleNames::Docking, {});
    theme->SetStyle<EditorHierarchyStyle>("Editor.Hierarchy", {});

    theme->SetStyle<ButtonStyle>(EditorStyleNames::HierarchyRow, {
        .normal = Brush::None(),
        .hovered = Brush::Solid(vec4(0.15f, 0.17f, 0.21f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.10f, 0.27f, 0.43f, 1.0f)),
        .disabled = Brush::None(),
        .contentPadding = {.top = 3.0f, .bottom = 3.0f, .left = 4.0f, .right = 4.0f},
        .pressedContentPadding = {.top = 3.0f, .bottom = 3.0f, .left = 4.0f, .right = 4.0f},
        .minimumSize = vec2(0.0f, 26.0f),
    });
    theme->SetStyle<ButtonStyle>(EditorStyleNames::HierarchyRowSelected, {
        .normal = Brush::Solid(vec4(0.10f, 0.30f, 0.49f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.12f, 0.35f, 0.56f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.08f, 0.25f, 0.41f, 1.0f)),
        .disabled = Brush::Solid(vec4(0.10f, 0.21f, 0.31f, 1.0f)),
        .contentPadding = {.top = 3.0f, .bottom = 3.0f, .left = 4.0f, .right = 4.0f},
        .pressedContentPadding = {.top = 3.0f, .bottom = 3.0f, .left = 4.0f, .right = 4.0f},
        .minimumSize = vec2(0.0f, 26.0f),
    });
    theme->SetStyle<ButtonStyle>(EditorStyleNames::HierarchyExpander, {
        .normal = Brush::None(),
        .hovered = Brush::Solid(vec4(0.23f, 0.25f, 0.30f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.12f, 0.14f, 0.18f, 1.0f)),
        .disabled = Brush::None(),
        .minimumSize = vec2(18.0f, 18.0f),
    });
    theme->SetStyle<TextStyle>(EditorStyleNames::HierarchyText, {
        .font = font,
        .fontSize = 16.0f,
        .color = vec3(0.90f),
    });
    theme->SetStyle<EditableTextBoxStyle>(EditorStyleNames::HierarchySearchBox, {
        .normal = Brush::Solid(vec4(0.075f, 0.082f, 0.105f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.10f, 0.11f, 0.14f, 1.0f)),
        .focused = Brush::Solid(vec4(0.10f, 0.16f, 0.22f, 1.0f)),
        .disabled = Brush::Solid(vec4(0.06f, 0.065f, 0.08f, 1.0f)),
        .text = {
            .font = font,
            .fontSize = 16.0f,
            .color = vec3(0.90f),
        },
        .contentPadding = {.top = 5.0f, .bottom = 5.0f, .left = 8.0f, .right = 8.0f},
        .minimumSize = vec2(120.0f, 30.0f),
    });
    theme->SetStyle<BoxStyle>(EditorStyleNames::SceneViewport, {
        .background = Brush::Solid(vec4(0.025f, 0.028f, 0.035f, 1.0f)),
    });
    theme->SetStyle<CheckBoxStyle>(EditorStyleNames::CheckBox, {
        .unchecked = {
            .normal = Brush::Solid(vec4(0.10f, 0.11f, 0.14f, 1.0f)),
            .hovered = Brush::Solid(vec4(0.18f, 0.20f, 0.25f, 1.0f)),
            .pressed = Brush::Solid(vec4(0.08f, 0.09f, 0.12f, 1.0f)),
            .disabled = Brush::Solid(vec4(0.08f, 0.08f, 0.10f, 1.0f)),
        },
        .checked = {
            .normal = Brush::Solid(vec4(0.10f, 0.42f, 0.68f, 1.0f)),
            .hovered = Brush::Solid(vec4(0.14f, 0.50f, 0.78f, 1.0f)),
            .pressed = Brush::Solid(vec4(0.07f, 0.32f, 0.54f, 1.0f)),
            .disabled = Brush::Solid(vec4(0.10f, 0.22f, 0.31f, 1.0f)),
        },
        .undetermined = {
            .normal = Brush::Solid(vec4(0.55f, 0.39f, 0.10f, 1.0f)),
            .hovered = Brush::Solid(vec4(0.66f, 0.47f, 0.12f, 1.0f)),
            .pressed = Brush::Solid(vec4(0.42f, 0.29f, 0.07f, 1.0f)),
            .disabled = Brush::Solid(vec4(0.25f, 0.20f, 0.12f, 1.0f)),
        },
        .contentPadding = {.top = 3.0f, .bottom = 3.0f, .left = 3.0f, .right = 3.0f},
        .indicatorSize = vec2(16.0f),
        .indicatorContentSpacing = 7.0f,
        .minimumSize = vec2(0.0f, 24.0f),
    });
    theme->SetStyle<ButtonStyle>(EditorStyleNames::ComboButton, {
        .normal = Brush::Solid(vec4(0.10f, 0.11f, 0.14f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.15f, 0.17f, 0.21f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.09f, 0.24f, 0.40f, 1.0f)),
        .disabled = Brush::Solid(vec4(0.07f, 0.075f, 0.09f, 1.0f)),
        .contentPadding = {.top = 5.0f, .bottom = 5.0f, .left = 8.0f, .right = 8.0f},
        .pressedContentPadding = {.top = 6.0f, .bottom = 4.0f, .left = 8.0f, .right = 8.0f},
        .minimumSize = vec2(100.0f, 30.0f),
    });
    theme->SetStyle<BoxStyle>(EditorStyleNames::ComboPopup, {
        .background = Brush::Solid(vec4(0.075f, 0.082f, 0.105f, 1.0f)),
        .contentPadding = {.top = 3.0f, .bottom = 3.0f, .left = 3.0f, .right = 3.0f},
        .minimumSize = vec2(100.0f, 0.0f),
    });
    theme->SetStyle<ButtonStyle>(EditorStyleNames::ComboRow, {
        .normal = Brush::None(),
        .hovered = Brush::Solid(vec4(0.15f, 0.17f, 0.21f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.09f, 0.24f, 0.40f, 1.0f)),
        .disabled = Brush::None(),
        .contentPadding = {.top = 5.0f, .bottom = 5.0f, .left = 8.0f, .right = 8.0f},
        .pressedContentPadding = {.top = 6.0f, .bottom = 4.0f, .left = 8.0f, .right = 8.0f},
        .minimumSize = vec2(100.0f, 28.0f),
    });
    theme->SetStyle<ButtonStyle>(EditorStyleNames::ComboRowSelected, {
        .normal = Brush::Solid(vec4(0.10f, 0.30f, 0.49f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.12f, 0.35f, 0.56f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.08f, 0.25f, 0.41f, 1.0f)),
        .disabled = Brush::Solid(vec4(0.10f, 0.21f, 0.31f, 1.0f)),
        .contentPadding = {.top = 5.0f, .bottom = 5.0f, .left = 8.0f, .right = 8.0f},
        .pressedContentPadding = {.top = 6.0f, .bottom = 4.0f, .left = 8.0f, .right = 8.0f},
        .minimumSize = vec2(100.0f, 28.0f),
    });
    theme->SetStyle<TextStyle>(EditorStyleNames::ComboText, {
        .font = font,
        .fontSize = 16.0f,
        .color = vec3(0.90f),
    });

    theme->SetStyle<ButtonStyle>(EditorStyleNames::DemoPopupButton, {
        .normal = Brush::Solid(vec4(0.06f, 0.25f, 0.38f, 1.0f)),
        .hovered = Brush::Solid(vec4(0.08f, 0.39f, 0.58f, 1.0f)),
        .pressed = Brush::Solid(vec4(0.04f, 0.18f, 0.28f, 1.0f)),
        .disabled = Brush::Solid(vec4(0.12f, 0.12f, 0.14f, 1.0f)),
        .contentPadding = {.top = 10.0f, .bottom = 10.0f, .left = 14.0f, .right = 14.0f},
        .pressedContentPadding = {.top = 11.0f, .bottom = 9.0f, .left = 14.0f, .right = 14.0f},
        .minimumSize = vec2(180.0f, 44.0f),
    });
    theme->SetStyle<BoxStyle>(EditorStyleNames::DemoPopup, {
        .background = Brush::Solid(vec4(0.08f, 0.09f, 0.12f, 1.0f)),
        .contentPadding = {.top = 10.0f, .bottom = 10.0f, .left = 12.0f, .right = 12.0f},
    });
    theme->SetStyle<TextStyle>(EditorStyleNames::DemoPopupText, {
        .font = font,
        .fontSize = 18.0f,
        .color = vec3(1.0f),
    });

    return theme;
}

}
