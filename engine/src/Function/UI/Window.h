#pragma once
#include "Function/UI/Panel.h"
#include "Platform/PlatformWindow/PlatformWindow.h"
#include "Function/RHI/RHIResources.h"
#include "Function/UI/CompoundWidget.h"
#include "Function/UI/WidgetGeometryList.h"
#include "Function/UI/PopupLayer.h"

namespace Zafkiel
{

class Window : public CompoundWidget
{
  public:
    void Construct(PlatformWindow *nativeWindow)
    {
        this->nativeWindow = nativeWindow;
        width = nativeWindow->GetWidth();
        height = nativeWindow->GetHeight();
        clipping = WidgetClipping::ClipToBounds;
    }

    virtual uint32 GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId) override;

    void DrawWindow(std::vector<DrawElementList> &lists);

    virtual vec2 GetDesiredSize() const override { return vec2(width, height); }

    void SetSize(uint32 width, uint32 height) { this->width = width, this->height = height; }

    uint32 GetWidth() { return width; }

    uint32 GetHeight() { return height; }

    void SetViewport(RHIViewport *viewport) { this->viewport = viewport; }

    RHIViewport *GetViewport() { return viewport; }

    WidgetGeometryList &GetWidgetGeometryList() { return widgetGeometryList; }

    void OnWindowResize(uint32 width, uint32 height);

    PlatformWindow *GetNativeWindow() { return nativeWindow; }

    Ref<PopupLayer> GetPopupLayer() const { return popupLayer; }

    Ref<Widget> GetContentWidget() const { return content.IsValid() ? content.widget : nullptr; }

    void RegisterPaintedWidget(Widget *widget) { paintedWidgets.insert(widget); }

    bool WasWidgetPainted(const Ref<Widget> &widget) const { return paintedWidgets.contains(widget.get()); }

  private:
    std::vector<Ref<Window>> children;

    WidgetGeometryList widgetGeometryList;

    std::unordered_set<Widget *> paintedWidgets;

    Ref<PopupLayer> popupLayer = CreateWidget<PopupLayer>();

    PlatformWindow *nativeWindow = nullptr;

    RHIViewport *viewport = nullptr;

    uint32 width = 0, height = 0;

    vec2 position = vec2(0.0f);
};

}
