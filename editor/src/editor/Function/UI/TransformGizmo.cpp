#include "editor/Function/UI/TransformGizmo.h"

#include "Function/UI/DrawElementList.h"
#include "Function/UI/WidgetGeometryList.h"

namespace Zafkiel
{
namespace
{
constexpr float HandleLength = 82.0f;
constexpr float HandleThickness = 4.0f;
constexpr float HitRadius = 9.0f;
constexpr float RotationRadius = 66.0f;
constexpr float ToolbarButtonSize = 28.0f;
constexpr float ToolbarMargin = 8.0f;
constexpr float Epsilon = 0.0001f;

constexpr std::array<vec4, 3> AxisColors{
    vec4(0.92f, 0.20f, 0.20f, 1.0f),
    vec4(0.28f, 0.86f, 0.32f, 1.0f),
    vec4(0.22f, 0.48f, 1.00f, 1.0f),
};

float Dot(vec2 lhs, vec2 rhs) { return lhs.x * rhs.x + lhs.y * rhs.y; }
float Dot(vec3 lhs, vec3 rhs) { return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z; }
float Length(vec2 value) { return std::sqrt(Dot(value, value)); }
float Length(vec3 value) { return std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z); }
vec2 Normalized(vec2 value) { return value / std::max(Length(value), Epsilon); }
vec3 Normalized(vec3 value) { return value / std::max(Length(value), Epsilon); }

float DistanceToSegment(vec2 point, vec2 start, vec2 end)
{
    const vec2 segment = end - start;
    const float lengthSquared = Dot(segment, segment);
    if (lengthSquared <= Epsilon)
        return Length(point - start);
    const float t = glm::clamp(Dot(point - start, segment) / lengthSquared, 0.0f, 1.0f);
    return Length(point - (start + segment * t));
}

void AddLine(DrawElementList &list, uint32 layerId, vec2 start, vec2 end, float thickness, vec4 color)
{
    const vec2 delta = end - start;
    const float length = Length(delta);
    if (length <= Epsilon)
        return;
    const vec2 center = (start + end) * 0.5f;
    list.AddQuad(layerId, center - vec2(length, thickness) * 0.5f,
                 center + vec2(length, thickness) * 0.5f, color, nullptr, nullptr, false,
                 std::atan2(delta.y, delta.x));
}

}

void TransformGizmo::Construct(std::function<void(vec2)> inOnSceneClicked,
                               MatrixGetter inMatrixGetter, MatrixSetter inMatrixSetter,
                               std::function<mat4()> inViewGetter,
                               std::function<mat4()> inProjectionGetter)
{
    Image::Construct();
    onSceneClicked = MoveTemp(inOnSceneClicked);
    matrixGetter = MoveTemp(inMatrixGetter);
    matrixSetter = MoveTemp(inMatrixSetter);
    viewGetter = MoveTemp(inViewGetter);
    projectionGetter = MoveTemp(inProjectionGetter);
    SetClipping(WidgetClipping::ClipToBounds);
}

std::optional<vec2> TransformGizmo::Project(const vec3 &worldPosition, WidgetGeometry geometry) const
{
    const vec4 clip = projectionGetter() * viewGetter() * vec4(worldPosition, 1.0f);
    if (clip.w <= Epsilon)
        return std::nullopt;
    const vec3 ndc = vec3(clip) / clip.w;
    if (ndc.z < -1.0f || ndc.z > 1.0f)
        return std::nullopt;
    return geometry.position + vec2((ndc.x * 0.5f + 0.5f) * geometry.size.x,
                                    (0.5f - ndc.y * 0.5f) * geometry.size.y);
}

std::array<vec3, 3> TransformGizmo::GetOrthonormalAxes(const mat4 &matrix) const
{
    // The world matrix may contain shear when a rotated child inherits non-uniform
    // parent scale. Gizmo orientation must not inherit that shear.
    vec3 x = Normalized(vec3(matrix[0]));
    vec3 y = vec3(matrix[1]) - x * Dot(vec3(matrix[1]), x);
    if (Length(y) <= Epsilon)
    {
        const vec3 fallback = std::abs(x.y) < 0.9f ? vec3(0.0f, 1.0f, 0.0f)
                                                   : vec3(0.0f, 0.0f, 1.0f);
        y = fallback - x * Dot(fallback, x);
    }
    y = Normalized(y);
    vec3 z = Normalized(vec3::cross(x, y));
    if (Dot(z, vec3(matrix[2])) < 0.0f)
    {
        z = -z;
        y = -y;
    }
    return {x, y, z};
}

float TransformGizmo::GetWorldHandleRadius(const mat4 &matrix, WidgetGeometry geometry) const
{
    const vec3 origin = vec3(matrix[3]);
    const mat4 inverseView = glm::inverse(viewGetter());
    const vec3 cameraRight = Normalized(vec3(inverseView[0]));
    const auto center = Project(origin, geometry);
    const auto oneWorldUnitRight = Project(origin + cameraRight, geometry);
    if (!center || !oneWorldUnitRight)
        return 0.0f;
    const float pixelsPerWorldUnit = Length(*oneWorldUnitRight - *center);
    return pixelsPerWorldUnit > Epsilon ? RotationRadius / pixelsPerWorldUnit : 0.0f;
}

std::optional<vec3> TransformGizmo::PointerOnPlane(vec2 pointer, WidgetGeometry geometry,
                                                   vec3 planeOrigin, vec3 planeNormal) const
{
    if (geometry.size.x <= 0.0f || geometry.size.y <= 0.0f)
        return std::nullopt;
    const vec2 local = (pointer - geometry.position) / geometry.size;
    const float ndcX = local.x * 2.0f - 1.0f;
    const float ndcY = 1.0f - local.y * 2.0f;
    const float nearZ = Maths::GetAPI() == GraphicsAPI::Vulkan ? 0.0f : -1.0f;
    const mat4 inverseViewProjection = glm::inverse(projectionGetter() * viewGetter());
    vec4 nearPoint = inverseViewProjection * vec4(ndcX, ndcY, nearZ, 1.0f);
    vec4 farPoint = inverseViewProjection * vec4(ndcX, ndcY, 1.0f, 1.0f);
    if (std::abs(nearPoint.w) <= Epsilon || std::abs(farPoint.w) <= Epsilon)
        return std::nullopt;
    const vec3 rayOrigin = vec3(nearPoint) / nearPoint.w;
    const vec3 rayEnd = vec3(farPoint) / farPoint.w;
    const vec3 rayDirection = Normalized(vec3(rayEnd - rayOrigin));
    const float denominator = Dot(rayDirection, planeNormal);
    if (std::abs(denominator) <= Epsilon)
        return std::nullopt;
    const float distance = Dot(planeOrigin - rayOrigin, planeNormal) / denominator;
    if (distance < 0.0f)
        return std::nullopt;
    return rayOrigin + rayDirection * distance;
}

std::array<TransformGizmo::ProjectedAxis, 3> TransformGizmo::ProjectAxes(
    const mat4 &matrix, WidgetGeometry geometry) const
{
    std::array<ProjectedAxis, 3> result{};
    const vec3 origin = vec3(matrix[3]);
    const std::optional<vec2> projectedOrigin = Project(origin, geometry);
    if (!projectedOrigin)
        return result;

    const auto worldAxes = GetOrthonormalAxes(matrix);
    for (int axis = 0; axis < 3; ++axis)
    {
        const vec3 worldDirection = worldAxes[axis];
        const std::optional<vec2> unitEnd = Project(origin + worldDirection, geometry);
        if (!unitEnd)
            continue;
        vec2 screenDirection = *unitEnd - *projectedOrigin;
        const float screenLength = Length(screenDirection);
        if (screenLength <= Epsilon)
            continue;
        result[axis] = {
            .origin = *projectedOrigin,
            .end = *projectedOrigin + screenDirection / screenLength * HandleLength,
            .worldDirection = worldDirection,
            .visible = true,
        };
    }
    return result;
}

int TransformGizmo::HitTestAxis(const mat4 &matrix, WidgetGeometry geometry, vec2 pointer) const
{
    const auto axes = ProjectAxes(matrix, geometry);
    int closestAxis = -1;
    float closestDistance = HitRadius;
    for (int axis = 0; axis < 3; ++axis)
    {
        if (!axes[axis].visible)
            continue;
        const float distance = DistanceToSegment(pointer, axes[axis].origin +
            Normalized(axes[axis].end - axes[axis].origin) * 12.0f, axes[axis].end);
        if (distance < closestDistance)
        {
            closestDistance = distance;
            closestAxis = axis;
        }
    }
    return closestAxis;
}

int TransformGizmo::HitTestRotation(const mat4 &matrix, WidgetGeometry geometry, vec2 pointer) const
{
    const vec3 origin = vec3(matrix[3]);
    const float worldRadius = GetWorldHandleRadius(matrix, geometry);
    if (worldRadius <= Epsilon)
        return -1;
    const auto axes = GetOrthonormalAxes(matrix);
    int closestAxis = -1;
    float closestDistance = HitRadius;
    constexpr int Segments = 64;
    for (int axis = 0; axis < 3; ++axis)
    {
        const vec3 normal = axes[axis];
        const vec3 tangent = axes[(axis + 1) % 3];
        const vec3 bitangent = Normalized(vec3::cross(normal, tangent));
        std::optional<vec2> previous;
        for (int segment = 0; segment <= Segments; ++segment)
        {
            const float angle = glm::two_pi<float>() * static_cast<float>(segment) / Segments;
            const auto current = Project(origin + worldRadius *
                (std::cos(angle) * tangent + std::sin(angle) * bitangent), geometry);
            if (previous && current)
            {
                const float distance = DistanceToSegment(pointer, *previous, *current);
                if (distance < closestDistance)
                {
                    closestDistance = distance;
                    closestAxis = axis;
                }
            }
            previous = current;
        }
    }
    return closestAxis;
}

int TransformGizmo::HitTestToolbar(WidgetGeometry geometry, vec2 pointer) const
{
    const vec2 origin = geometry.position + vec2(ToolbarMargin);
    for (int button = 0; button < 3; ++button)
    {
        const vec2 minimum = origin + vec2(button * (ToolbarButtonSize + 4.0f), 0.0f);
        const vec2 maximum = minimum + vec2(ToolbarButtonSize);
        if (pointer.x >= minimum.x && pointer.x <= maximum.x &&
            pointer.y >= minimum.y && pointer.y <= maximum.y)
            return button;
    }
    return -1;
}

Reply TransformGizmo::OnMouseButtonDown(WidgetGeometry geometry, PointerEvent &event)
{
    if (event.GetEffectingButton() != MouseButton::Left)
        return Reply::Unhandled();

    const int toolbarButton = HitTestToolbar(geometry, event.GetPosition());
    if (toolbarButton >= 0)
    {
        operation = static_cast<TransformGizmoOperation>(toolbarButton);
        return Reply::Handled().SetKeyboardFocus(this);
    }

    const std::optional<mat4> matrix = matrixGetter ? matrixGetter() : std::nullopt;
    if (matrix)
    {
        const int hitAxis = operation == TransformGizmoOperation::Rotate
            ? HitTestRotation(*matrix, geometry, event.GetPosition())
            : HitTestAxis(*matrix, geometry, event.GetPosition());
        if (hitAxis >= 0)
        {
            const auto axes = ProjectAxes(*matrix, geometry);
            if (!axes[hitAxis].visible)
                return Reply::Handled();
            activeAxis = hitAxis;
            drag.initialMatrix = *matrix;
            drag.initialPointer = event.GetPosition();
            drag.projectedOrigin = axes[hitAxis].origin;
            drag.projectedDirection = Normalized(axes[hitAxis].end - axes[hitAxis].origin);
            drag.worldAxis = axes[hitAxis].worldDirection;
            const auto unitEnd = Project(vec3((*matrix)[3]) + drag.worldAxis, geometry);
            drag.pixelsPerWorldUnit = unitEnd
                ? std::max(Length(*unitEnd - drag.projectedOrigin), Epsilon)
                : 1.0f;
            if (operation == TransformGizmoOperation::Rotate)
            {
                const auto planePoint = PointerOnPlane(
                    event.GetPosition(), geometry, vec3((*matrix)[3]), drag.worldAxis);
                if (!planePoint || Length(vec3(*planePoint - vec3((*matrix)[3]))) <= Epsilon)
                {
                    activeAxis = -1;
                    return Reply::Handled();
                }
                drag.initialRotationVector = Normalized(vec3(*planePoint - vec3((*matrix)[3])));
            }
            return Reply::Handled().SetKeyboardFocus(this).CaptureMouse(this);
        }
    }

    if (geometry.size.x > 0.0f && geometry.size.y > 0.0f && onSceneClicked)
    {
        const vec2 displayUV = glm::clamp(
            (event.GetPosition() - geometry.position) / geometry.size, vec2(0.0f), vec2(1.0f));
        onSceneClicked(MapDisplayUVToTextureUV(displayUV));
    }
    return Reply::Handled().SetKeyboardFocus(this);
}

Reply TransformGizmo::OnMouseMove(WidgetGeometry geometry, PointerEvent &event)
{
    if (activeAxis >= 0)
    {
        ApplyDrag(event.GetPosition());
        return Reply::Handled();
    }
    const std::optional<mat4> matrix = matrixGetter ? matrixGetter() : std::nullopt;
    hoveredAxis = matrix ? (operation == TransformGizmoOperation::Rotate
        ? HitTestRotation(*matrix, geometry, event.GetPosition())
        : HitTestAxis(*matrix, geometry, event.GetPosition())) : -1;
    return hoveredAxis >= 0 ? Reply::Handled() : Reply::Unhandled();
}

Reply TransformGizmo::OnMouseButtonUp(WidgetGeometry, PointerEvent &event)
{
    if (event.GetEffectingButton() != MouseButton::Left || activeAxis < 0)
        return Reply::Unhandled();
    activeAxis = -1;
    return Reply::Handled().ReleaseMouseCapture();
}

void TransformGizmo::OnMouseCaptureLost()
{
    activeAxis = -1;
}

Reply TransformGizmo::OnKeyDown(WidgetGeometry, KeyEvent &event)
{
    if (event.GetKeyCode() == KeyCode::One)
        operation = TransformGizmoOperation::Translate;
    else if (event.GetKeyCode() == KeyCode::Two)
        operation = TransformGizmoOperation::Rotate;
    else if (event.GetKeyCode() == KeyCode::Three)
        operation = TransformGizmoOperation::Scale;
    else
        return Reply::Unhandled();
    return Reply::Handled();
}

void TransformGizmo::ApplyDrag(vec2 pointer)
{
    if (!matrixSetter || activeAxis < 0)
        return;

    mat4 result = drag.initialMatrix;
    if (operation == TransformGizmoOperation::Translate)
    {
        const float pixels = Dot(pointer - drag.initialPointer, drag.projectedDirection);
        const vec3 offset = drag.worldAxis * (pixels / drag.pixelsPerWorldUnit);
        result[3] = vec4(vec3(drag.initialMatrix[3]) + offset, 1.0f);
    }
    else if (operation == TransformGizmoOperation::Rotate)
    {
        const vec3 origin = vec3(drag.initialMatrix[3]);
        const auto planePoint = PointerOnPlane(pointer, GetPaintGeometry(), origin, drag.worldAxis);
        if (!planePoint || Length(vec3(*planePoint - origin)) <= Epsilon)
            return;
        const vec3 currentVector = Normalized(vec3(*planePoint - origin));
        const float angle = std::atan2(
            Dot(drag.worldAxis, vec3::cross(drag.initialRotationVector, currentVector)),
            glm::clamp(Dot(drag.initialRotationVector, currentVector), -1.0f, 1.0f));
        result = glm::translate(mat4(1.0f), origin) *
                 glm::rotate(mat4(1.0f), angle, drag.worldAxis) *
                 glm::translate(mat4(1.0f), -origin) * drag.initialMatrix;
    }
    else
    {
        const float pixels = Dot(pointer - drag.initialPointer, drag.projectedDirection);
        const float factor = std::max(0.01f, 1.0f + pixels / HandleLength);
        vec3 factors(1.0f);
        factors[activeAxis] = factor;
        result = drag.initialMatrix * glm::scale(mat4(1.0f), factors);
    }
    matrixSetter(result);
}

void TransformGizmo::DrawToolbar(WidgetGeometry geometry, DrawElementList &list, uint32 layerId) const
{
    const vec2 origin = geometry.position + vec2(ToolbarMargin);
    for (int button = 0; button < 3; ++button)
    {
        const vec2 minimum = origin + vec2(button * (ToolbarButtonSize + 4.0f), 0.0f);
        const bool selected = static_cast<int>(operation) == button;
        list.AddQuad(layerId, minimum, minimum + vec2(ToolbarButtonSize),
                     selected ? vec4(0.22f, 0.42f, 0.78f, 0.95f) : vec4(0.08f, 0.09f, 0.12f, 0.86f));

        const vec2 center = minimum + vec2(ToolbarButtonSize * 0.5f);
        if (button == 0)
        {
            AddLine(list, layerId + 1, center - vec2(7.0f, 0.0f), center + vec2(7.0f, 0.0f), 2.0f, vec4(1.0f));
            AddLine(list, layerId + 1, center - vec2(0.0f, 7.0f), center + vec2(0.0f, 7.0f), 2.0f, vec4(1.0f));
        }
        else if (button == 1)
        {
            constexpr int Segments = 16;
            for (int segment = 0; segment < Segments; ++segment)
            {
                const float a = glm::two_pi<float>() * segment / Segments;
                const float b = glm::two_pi<float>() * (segment + 1) / Segments;
                AddLine(list, layerId + 1, center + 7.0f * vec2(std::cos(a), std::sin(a)),
                        center + 7.0f * vec2(std::cos(b), std::sin(b)), 2.0f, vec4(1.0f));
            }
        }
        else
        {
            AddLine(list, layerId + 1, center - vec2(6.0f), center + vec2(6.0f), 2.0f, vec4(1.0f));
            list.AddQuad(layerId + 1, center + vec2(3.0f), center + vec2(8.0f), vec4(1.0f));
        }
    }
}

void TransformGizmo::DrawAxes(const mat4 &matrix, WidgetGeometry geometry, DrawElementList &list,
                              uint32 layerId) const
{
    const auto axes = ProjectAxes(matrix, geometry);
    for (int axis = 0; axis < 3; ++axis)
    {
        if (!axes[axis].visible)
            continue;
        const bool highlighted = axis == activeAxis || axis == hoveredAxis;
        const vec4 color = highlighted ? vec4(1.0f, 0.86f, 0.18f, 1.0f) : AxisColors[axis];
        AddLine(list, layerId, axes[axis].origin, axes[axis].end,
                highlighted ? HandleThickness + 2.0f : HandleThickness, color);
        if (operation == TransformGizmoOperation::Scale)
            list.AddQuad(layerId + 1, axes[axis].end - vec2(5.0f), axes[axis].end + vec2(5.0f), color);
        else
        {
            const vec2 direction = Normalized(axes[axis].end - axes[axis].origin);
            const vec2 normal(-direction.y, direction.x);
            AddLine(list, layerId + 1, axes[axis].end, axes[axis].end - direction * 11.0f + normal * 6.0f, 3.0f, color);
            AddLine(list, layerId + 1, axes[axis].end, axes[axis].end - direction * 11.0f - normal * 6.0f, 3.0f, color);
        }
    }
}

void TransformGizmo::DrawRotation(const mat4 &matrix, WidgetGeometry geometry, DrawElementList &list,
                                  uint32 layerId) const
{
    const vec3 origin = vec3(matrix[3]);
    const float worldRadius = GetWorldHandleRadius(matrix, geometry);
    if (worldRadius <= Epsilon)
        return;
    const auto axes = GetOrthonormalAxes(matrix);
    constexpr int Segments = 64;
    for (int axis = 0; axis < 3; ++axis)
    {
        const vec3 normal = axes[axis];
        const vec3 tangent = axes[(axis + 1) % 3];
        const vec3 bitangent = Normalized(vec3::cross(normal, tangent));
        const vec4 color = (axis == activeAxis || axis == hoveredAxis)
            ? vec4(1.0f, 0.86f, 0.18f, 1.0f) : AxisColors[axis];
        std::optional<vec2> previous;
        for (int segment = 0; segment <= Segments; ++segment)
        {
            const float angle = glm::two_pi<float>() * static_cast<float>(segment) / Segments;
            const auto current = Project(origin + worldRadius *
                (std::cos(angle) * tangent + std::sin(angle) * bitangent), geometry);
            if (previous && current)
                AddLine(list, layerId, *previous, *current, axis == activeAxis ? 4.0f : 3.0f, color);
            previous = current;
        }
    }
}

uint32 TransformGizmo::GenerateDrawElements(WidgetGeometry geometry, DrawElementList &list,
                                            WidgetGeometryList &geometryList, uint32 layerId)
{
    Image::GenerateDrawElements(geometry, list, geometryList, layerId);
    DrawToolbar(geometry, list, layerId + 1);
    const std::optional<mat4> matrix = matrixGetter ? matrixGetter() : std::nullopt;
    if (matrix)
    {
        if (operation == TransformGizmoOperation::Rotate)
            DrawRotation(*matrix, geometry, list, layerId + 2);
        else
            DrawAxes(*matrix, geometry, list, layerId + 2);
    }
    return layerId + 3;
}

}
