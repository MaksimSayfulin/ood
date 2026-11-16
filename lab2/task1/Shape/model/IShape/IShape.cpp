#include "IShape.h"

#include <cmath>
#include <numbers>
#include <utility>

#include "../GroupShape/GroupShape.h"
#include "../Shape/Shape.h"

namespace {
    constexpr double angleEpsilon = 1e-9;

    gfx::Point RotatePoint(const gfx::Point& point, const gfx::Point& pivot, const double degrees) {
        const double radians = degrees * std::numbers::pi / 180.0;
        const double cosine = std::cos(radians);
        const double sine = std::sin(radians);
        const double dx = point.x - pivot.x;
        const double dy = point.y - pivot.y;

        return {pivot.x + dx * cosine - dy * sine,
                pivot.y + dx * sine + dy * cosine};
    }
}

shapes::IShape::IShape(std::string id, gfx::Color color)
    : m_id(std::move(id))
    , m_color(std::move(color)) {}

std::string shapes::IShape::GetId() const {
    return m_id;
}

gfx::Color shapes::IShape::GetColor() const {
    return m_color;
}

const shapes::IShapeGeometry* shapes::IShape::GetGeometry() const {
    return nullptr;
}

void shapes::IShape::SetGeometry(std::unique_ptr<IShapeGeometry>) {
}

void shapes::IShape::SetColor(const gfx::Color& color) {
    if (m_color == color) {
        return;
    }
    m_color = color;
    m_colorChangedEvent(*this, m_color);
}

gfx::Rect shapes::IShape::GetLocalBounds() const {
    return GetBounds();
}

void shapes::IShape::SetLocalBounds(const gfx::Rect& bounds) {
    SetBounds(bounds);
}

double shapes::IShape::GetAngle() const {
    return m_angle;
}

void shapes::IShape::SetAngle(const double degrees) {
    m_angle = degrees;
}

bool shapes::IShape::HasRotation() const {
    return std::abs(m_angle) > angleEpsilon;
}

void shapes::IShape::RotateAround(const gfx::Point& pivot, const double degrees) {
    if (degrees == 0.0 || std::abs(degrees) <= angleEpsilon) {
        return;
    }

    const gfx::Point center = GetLocalBounds().Center();
    const gfx::Point rotated = RotatePoint(center, pivot, degrees);

    Move(rotated.x - center.x, rotated.y - center.y);
    m_angle += degrees;
}

shapes::GroupShape* shapes::IShape::AsGroup() {
    return nullptr;
}

const shapes::GroupShape* shapes::IShape::AsGroup() const {
    return nullptr;
}

void shapes::IShape::Draw(gfx::ICanvas& canvas) const {
    ShapeDrawingVisitor visitor{canvas};
    Accept(visitor);
}

void shapes::IShape::NotifyMoved(const double dx, const double dy) {
    m_moveEvent(*this, dx, dy);
}

void shapes::IShape::NotifyGeometryChanged(const IShapeGeometry& geometry) {
    m_geometryChangedEvent(*this, geometry);
}

boost::signals2::signal<void(const shapes::IShape&, const gfx::Color&)>&
shapes::IShape::OnColorChanged() {
    return m_colorChangedEvent;
}

boost::signals2::signal<void(const shapes::IShape&, const shapes::IShapeGeometry&)>&
shapes::IShape::OnGeometryChanged() {
    return m_geometryChangedEvent;
}

boost::signals2::signal<void(const shapes::IShape&, double, double)>& shapes::IShape::OnMove() {
    return m_moveEvent;
}

void shapes::ShapeDrawingVisitor::Visit(const Shape& shape) {
    const auto* geometry = shape.GetGeometry();
    if (geometry == nullptr) {
        return;
    }

    m_canvas.SetColor(shape.GetColor());

    if (shape.HasRotation()) {
        m_canvas.PushRotation(shape.GetAngle(), shape.GetLocalBounds().Center());
        geometry->Draw(m_canvas);
        m_canvas.PopRotation();
    } else {
        geometry->Draw(m_canvas);
    }
}

void shapes::ShapeDrawingVisitor::Visit(const GroupShape& group) {
    for (const auto& child : group.GetChildren()) {
        child->Accept(*this);
    }
}
