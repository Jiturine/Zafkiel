#pragma once

#include "Function/UI/Image.h"

namespace Zafkiel
{

enum class TransformGizmoOperation
{
    Translate,
    Rotate,
    Scale,
};

class TransformGizmo final : public Image
{
  public:
    using MatrixGetter = std::function<std::optional<mat4>()>;
    using MatrixSetter = std::function<void(const mat4 &)>;

    void Construct(std::function<void(vec2)> onSceneClicked,
                   MatrixGetter matrixGetter,
                   MatrixSetter matrixSetter,
                   std::function<mat4()> viewGetter,
                   std::function<mat4()> projectionGetter);

    uint32 GenerateDrawElements(WidgetGeometry geometry, DrawElementList &drawElementList,
                                WidgetGeometryList &widgetGeometryList, uint32 layerId) override;
    Reply OnMouseButtonDown(WidgetGeometry geometry, PointerEvent &event) override;
    Reply OnMouseMove(WidgetGeometry geometry, PointerEvent &event) override;
    Reply OnMouseButtonUp(WidgetGeometry geometry, PointerEvent &event) override;
    void OnMouseCaptureLost() override;
    Reply OnKeyDown(WidgetGeometry geometry, KeyEvent &event) override;

    [[nodiscard]] bool IsManipulating() const { return activeAxis >= 0; }
    [[nodiscard]] TransformGizmoOperation GetOperation() const { return operation; }
    void SetOperation(TransformGizmoOperation value) { operation = value; }

  private:
    struct ProjectedAxis
    {
        vec2 origin;
        vec2 end;
        vec3 worldDirection;
        bool visible = false;
    };

    struct DragState
    {
        mat4 initialMatrix = mat4(1.0f);
        vec2 initialPointer = vec2(0.0f);
        vec2 projectedOrigin = vec2(0.0f);
        vec2 projectedDirection = vec2(0.0f);
        vec3 worldAxis = vec3(1.0f, 0.0f, 0.0f);
        vec3 initialRotationVector = vec3(1.0f, 0.0f, 0.0f);
        float pixelsPerWorldUnit = 1.0f;
    };

    [[nodiscard]] std::optional<vec2> Project(const vec3 &worldPosition, WidgetGeometry geometry) const;
    [[nodiscard]] std::array<vec3, 3> GetOrthonormalAxes(const mat4 &matrix) const;
    [[nodiscard]] float GetWorldHandleRadius(const mat4 &matrix, WidgetGeometry geometry) const;
    [[nodiscard]] std::optional<vec3> PointerOnPlane(vec2 pointer, WidgetGeometry geometry,
                                                     vec3 planeOrigin, vec3 planeNormal) const;
    [[nodiscard]] std::array<ProjectedAxis, 3> ProjectAxes(const mat4 &matrix, WidgetGeometry geometry) const;
    [[nodiscard]] int HitTestAxis(const mat4 &matrix, WidgetGeometry geometry, vec2 pointer) const;
    [[nodiscard]] int HitTestRotation(const mat4 &matrix, WidgetGeometry geometry, vec2 pointer) const;
    [[nodiscard]] int HitTestToolbar(WidgetGeometry geometry, vec2 pointer) const;
    void ApplyDrag(vec2 pointer);
    void DrawToolbar(WidgetGeometry geometry, DrawElementList &drawElementList, uint32 layerId) const;
    void DrawAxes(const mat4 &matrix, WidgetGeometry geometry, DrawElementList &drawElementList,
                  uint32 layerId) const;
    void DrawRotation(const mat4 &matrix, WidgetGeometry geometry, DrawElementList &drawElementList,
                      uint32 layerId) const;

    std::function<void(vec2)> onSceneClicked;
    MatrixGetter matrixGetter;
    MatrixSetter matrixSetter;
    std::function<mat4()> viewGetter;
    std::function<mat4()> projectionGetter;
    TransformGizmoOperation operation = TransformGizmoOperation::Translate;
    DragState drag;
    int activeAxis = -1;
    int hoveredAxis = -1;
};

}
