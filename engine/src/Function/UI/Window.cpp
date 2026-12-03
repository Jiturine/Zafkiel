#include "Function/UI/Window.h"
#include "Core/Async/TaskGraph.h"
#include "Function/UI/UISystem.h"
#include "Function/RHI/RHI.h"
#include "Function/UI/DrawElementList.h"
#include "Function/UI/WidgetGeometryList.h"
#include "Function/Render/Renderer.h"

namespace Zafkiel
{

void Window::DrawWindow(std::vector<DrawElementList> &lists)
{
    DrawElementList selfDrawElementList;
    widgetGeometryList.Clear();
    paintedWidgets.clear();
    Widget::SetCurrentPaintWindow(this);

    const WidgetGeometry rootGeometry{vec2(width, height), position};
    selfDrawElementList.ResetClipping(ClipRect::FromGeometry(rootGeometry.position, rootGeometry.size));
    uint32 maxLayerId = Draw(rootGeometry, selfDrawElementList, widgetGeometryList, nullptr, 0);
    UISystem::Instance().PrepareWindowForDraw(this);
    if (popupLayer)
        popupLayer->Draw(rootGeometry, selfDrawElementList, widgetGeometryList, this, maxLayerId + 1);
    Widget::SetCurrentPaintWindow(nullptr);
    lists.push_back(MoveTemp(selfDrawElementList));
    widgetGeometryList.Sort();

    for (auto childWindow : children)
    {
        childWindow->DrawWindow(lists);
    }
}

uint32 Window::GenerateDrawElements(WidgetGeometry allocatedGeometry, DrawElementList &drawElementList, WidgetGeometryList &widgetGeometryList, uint32 layerId)
{
    if (!content.IsValid())
        return layerId;

    std::vector<ArrangedWidget> output;
    ArrangeChildren(allocatedGeometry, output);

    if (output.empty())
        return layerId;

    return content.widget->Draw(output.front().widgetGeometry, drawElementList, widgetGeometryList, this, layerId);
}

void Window::OnWindowResize(uint32 width, uint32 height) 
{
    this->width = width;
    this->height = height;
    TaskGraph::Instance().EnqueueTask(NamedThreadType::RenderThread, [this, width, height]() {
        viewport->Resize(width, height);
    });
}

}
