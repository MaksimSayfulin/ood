#include "GroupShape.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace {
    constexpr double MIN_SCALE = 1e-9;
}

shapes::GroupShape::GroupShape(std::string id, std::vector<std::unique_ptr<IShape>> children, gfx::Color color)
    : IShape(std::move(id), std::move(color))
    , m_children(std::move(children)) {}

std::unique_ptr<shapes::IShape> shapes::GroupShape::Clone() const {
    std::vector<std::unique_ptr<IShape>> children;
    children.reserve(m_children.size());

    for (const auto& child : m_children) {
        children.push_back(child->Clone());
    }

    auto clone = std::make_unique<GroupShape>(GetId(), std::move(children), GetColor());
    clone->SetAngle(GetAngle());
    return clone;
}

std::string shapes::GroupShape::GetShapeName() const {
    return "group";
}

gfx::Rect shapes::GroupShape::GetBounds() const {
    if (m_children.empty()) {
        return {};
    }

    auto bounds = m_children.front()->GetBounds();
    for (std::size_t i = 1; i < m_children.size(); ++i) {
        const auto child = m_children[i]->GetBounds();
        const double right = std::max(bounds.Right(), child.Right());
        const double bottom = std::max(bounds.Bottom(), child.Bottom());

        bounds.x = std::min(bounds.x, child.x);
        bounds.y = std::min(bounds.y, child.y);
        bounds.width = right - bounds.x;
        bounds.height = bottom - bounds.y;
    }

    return bounds;
}

void shapes::GroupShape::SetBounds(const gfx::Rect& bounds) {
    if (!bounds.IsValid()) {
        throw std::invalid_argument("GroupShape: size must be non-negative");
    }
    if (m_children.empty()) {
        return;
    }

    const auto current = GetBounds();
    if (current == bounds) {
        return;
    }

    double scaleX = current.width > MIN_SCALE ? bounds.width / current.width : 1.0;
    double scaleY = current.height > MIN_SCALE ? bounds.height / current.height : 1.0;

    if (HasRotation()) {
        const double scale = std::abs(scaleX - 1.0) >= std::abs(scaleY - 1.0) ? scaleX : scaleY;
        scaleX = scale;
        scaleY = scale;
    }

    for (const auto& child : m_children) {
        const auto childBounds = child->GetBounds();
        child->SetBounds({
            bounds.x + (childBounds.x - current.x) * scaleX,
            bounds.y + (childBounds.y - current.y) * scaleY,
            childBounds.width * scaleX,
            childBounds.height * scaleY
        });
    }
}

void shapes::GroupShape::Move(const double x, const double y) {
    if (x == 0 && y == 0) {
        return;
    }

    for (const auto& child : m_children) {
        child->Move(x, y);
    }

    NotifyMoved(x, y);
}

bool shapes::GroupShape::Contains(const double x, const double y) const {
    return std::ranges::any_of(m_children, [x, y](const std::unique_ptr<IShape>& child) {
        return child->Contains(x, y);
    });
}

void shapes::GroupShape::SetColor(const gfx::Color& color) {
    for (const auto& child : m_children) {
        child->SetColor(color);
    }
    IShape::SetColor(color);
}

bool shapes::GroupShape::HasRotation() const {
    if (IShape::HasRotation()) {
        return true;
    }

    return std::ranges::any_of(m_children, [](const std::unique_ptr<IShape>& child) {
        return child->HasRotation();
    });
}

void shapes::GroupShape::RotateAround(const gfx::Point& pivot, const double degrees) {
    if (degrees == 0.0) {
        return;
    }

    for (const auto& child : m_children) {
        child->RotateAround(pivot, degrees);
    }

    SetAngle(GetAngle() + degrees);
}

shapes::GroupShape* shapes::GroupShape::AsGroup() {
    return this;
}

const shapes::GroupShape* shapes::GroupShape::AsGroup() const {
    return this;
}

void shapes::GroupShape::Accept(IShapeVisitor& visitor) const {
    visitor.Visit(*this);
}

const std::vector<std::unique_ptr<shapes::IShape>>& shapes::GroupShape::GetChildren() const {
    return m_children;
}

std::vector<std::unique_ptr<shapes::IShape>>& shapes::GroupShape::GetChildren() {
    return m_children;
}

std::size_t shapes::GroupShape::GetChildCount() const {
    return m_children.size();
}

shapes::IShape* shapes::GroupShape::FindChild(const std::string& id) {
    for (const auto& child : m_children) {
        if (child->GetId() == id) {
            return child.get();
        }
        if (auto* group = child->AsGroup(); group != nullptr) {
            if (auto* found = group->FindChild(id); found != nullptr) {
                return found;
            }
        }
    }
    return nullptr;
}

const shapes::IShape* shapes::GroupShape::FindChild(const std::string& id) const {
    for (const auto& child : m_children) {
        if (child->GetId() == id) {
            return child.get();
        }
        if (const auto* group = child->AsGroup(); group != nullptr) {
            if (const auto* found = group->FindChild(id); found != nullptr) {
                return found;
            }
        }
    }
    return nullptr;
}

void shapes::GroupShape::AddChild(std::unique_ptr<IShape> child) {
    if (!child) {
        return;
    }
    m_children.push_back(std::move(child));
}

void shapes::GroupShape::InsertChild(const std::size_t index, std::unique_ptr<IShape> child) {
    if (!child) {
        return;
    }

    const auto position = std::min(index, m_children.size());
    m_children.insert(m_children.begin() + static_cast<std::ptrdiff_t>(position), std::move(child));
}

bool shapes::GroupShape::MoveChildToIndex(const std::string& id, const std::size_t index) {
    if (m_children.size() < 2) {
        return false;
    }

    const auto it = std::ranges::find_if(m_children, [&id](const std::unique_ptr<IShape>& child) {
        return child->GetId() == id;
    });
    if (it == m_children.end()) {
        return false;
    }

    const auto current = static_cast<std::size_t>(it - m_children.begin());
    const auto target = std::min(index, m_children.size() - 1);
    if (current == target) {
        return false;
    }

    auto child = std::move(*it);
    m_children.erase(it);
    m_children.insert(m_children.begin() + static_cast<std::ptrdiff_t>(target), std::move(child));
    return true;
}

std::unique_ptr<shapes::IShape> shapes::GroupShape::TakeChild(const std::string& id) {
    const auto it = std::ranges::find_if(m_children, [&id](const std::unique_ptr<IShape>& child) {
        return child->GetId() == id;
    });
    if (it == m_children.end()) {
        return nullptr;
    }

    auto child = std::move(*it);
    m_children.erase(it);
    return child;
}

std::vector<std::unique_ptr<shapes::IShape>> shapes::GroupShape::TakeChildren() {
    return std::move(m_children);
}
