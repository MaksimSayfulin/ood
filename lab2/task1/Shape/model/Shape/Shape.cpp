#include "Shape.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace {
    constexpr double MIN_SIZE = 1e-9;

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

shapes::Shape::Shape(std::string id, gfx::Color color, std::unique_ptr<IShapeGeometry> geometry)
    : IShape(std::move(id), std::move(color))
    , m_geometry(std::move(geometry)) {}

std::unique_ptr<shapes::IShape> shapes::Shape::Clone() const {
    auto clone = std::make_unique<Shape>(
        GetId(),
        GetColor(),
        m_geometry ? std::unique_ptr<IShapeGeometry>(m_geometry->Clone()) : nullptr);
    clone->SetAngle(GetAngle());
    return clone;
}

const shapes::IShapeGeometry* shapes::Shape::GetGeometry() const {
    return m_geometry.get();
}

void shapes::Shape::SetGeometry(std::unique_ptr<IShapeGeometry> geometry) {
    m_geometry = std::move(geometry);
    if (m_geometry) {
        NotifyGeometryChanged(*m_geometry);
    }
}

std::string shapes::Shape::GetShapeName() const {
    return m_geometry ? m_geometry->GetShapeName() : "shape";
}

gfx::Rect shapes::Shape::GetBounds() const {
    if (!m_geometry) {
        return {};
    }

    const auto local = m_geometry->GetBounds();
    if (!HasRotation()) {
        return local;
    }

    const double radians = GetAngle() * std::numbers::pi / 180.0;
    const double cosine = std::abs(std::cos(radians));
    const double sine = std::abs(std::sin(radians));
    const double width = local.width * cosine + local.height * sine;
    const double height = local.width * sine + local.height * cosine;
    const auto center = local.Center();

    return {center.x - width / 2, center.y - height / 2, width, height};
}

void shapes::Shape::SetBounds(const gfx::Rect& bounds) {
    if (!m_geometry) {
        return;
    }

    if (!HasRotation()) {
        m_geometry->SetBounds(bounds);
        NotifyGeometryChanged(*m_geometry);
        return;
    }

    const auto current = GetBounds();
    const auto local = m_geometry->GetBounds();
    if (current.width <= MIN_SIZE || current.height <= MIN_SIZE) {
        m_geometry->SetBounds(bounds);
        NotifyGeometryChanged(*m_geometry);
        return;
    }

    const double scaleX = bounds.width / current.width;
    const double scaleY = bounds.height / current.height;

    if (std::abs(scaleX - 1.0) <= MIN_SIZE && std::abs(scaleY - 1.0) <= MIN_SIZE) {
        const auto currentCenter = current.Center();
        const auto targetCenter = bounds.Center();
        m_geometry->Move(targetCenter.x - currentCenter.x, targetCenter.y - currentCenter.y);
        NotifyGeometryChanged(*m_geometry);
        return;
    }

    const double scale = std::abs(scaleX - 1.0) >= std::abs(scaleY - 1.0) ? scaleX : scaleY;
    const double width = local.width * scale;
    const double height = local.height * scale;
    const auto center = bounds.Center();

    m_geometry->SetBounds({center.x - width / 2, center.y - height / 2, width, height});
    NotifyGeometryChanged(*m_geometry);
}

gfx::Rect shapes::Shape::GetLocalBounds() const {
    return m_geometry ? m_geometry->GetBounds() : gfx::Rect{};
}

void shapes::Shape::SetLocalBounds(const gfx::Rect& bounds) {
    if (!m_geometry) {
        return;
    }

    m_geometry->SetBounds(bounds);
    NotifyGeometryChanged(*m_geometry);
}

void shapes::Shape::Move(const double x, const double y) {
    if (x == 0 && y == 0) {
        return;
    }

    if (m_geometry) {
        m_geometry->Move(x, y);
    }

    NotifyMoved(x, y);
}

bool shapes::Shape::Contains(const double x, const double y) const {
    if (!m_geometry) {
        return false;
    }
    if (!HasRotation()) {
        return m_geometry->Contains(x, y);
    }

    const auto local = m_geometry->GetBounds();
    const auto point = RotatePoint({x, y}, local.Center(), -GetAngle());
    return m_geometry->Contains(point.x, point.y);
}

void shapes::Shape::Accept(IShapeVisitor& visitor) const {
    visitor.Visit(*this);
}
