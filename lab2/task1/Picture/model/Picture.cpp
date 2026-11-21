#include "Picture.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "../../Shape/model/GroupShape/GroupShape.h"
#include "../../Shape/model/Shape/Shape.h"

namespace {
    shapes::IShape* FindDeepestShape(shapes::IShape& shape, const double x, const double y) {
        if (!shape.Contains(x, y)) {
            return nullptr;
        }

        if (auto* group = shape.AsGroup(); group != nullptr) {
            for (auto it = group->GetChildren().rbegin(); it != group->GetChildren().rend(); ++it) {
                if (auto* hit = FindDeepestShape(**it, x, y); hit != nullptr) {
                    return hit;
                }
            }
        }

        return &shape;
    }

    shapes::GroupShape* FindParentGroupIn(shapes::IShape& shape, const std::string& id) {
        auto* group = shape.AsGroup();
        if (group == nullptr) {
            return nullptr;
        }

        for (const auto& child : group->GetChildren()) {
            if (child->GetId() == id) {
                return group;
            }
        }

        for (const auto& child : group->GetChildren()) {
            if (auto* parent = FindParentGroupIn(*child, id); parent != nullptr) {
                return parent;
            }
        }

        return nullptr;
    }

}

shapes::Picture::Picture(gfx::ICanvas& canvas) : m_canvas(canvas) {
}

shapes::Picture::Picture(const Picture& other)
    : m_canvas(other.m_canvas)
{
    for (const auto& shape : other.m_shapes) {
        auto clone = shape->Clone();
        IShape& inserted = *clone;
        m_shapes.push_back(std::move(clone));
        m_shapeSubscriptions.emplace(inserted.GetId(), SubscribeToShapeEvents(inserted));
    }
}

void shapes::Picture::AddShape(const std::string& id, const gfx::Color& color,
                               std::unique_ptr<IShapeGeometry> geometry) {
    AddShape(std::make_unique<Shape>(id, color, std::move(geometry)));
}

void shapes::Picture::AddShape(const IShape& shape) {
    AddShape(shape.Clone());
}

void shapes::Picture::AddShape(std::unique_ptr<IShape> shape) {
    if (!shape) {
        throw std::invalid_argument("Shape is null");
    }
    if (ContainsShape(shape->GetId())) {
        throw std::invalid_argument("Shape already exists");
    }

    IShape& inserted = *shape;
    m_shapes.push_back(std::move(shape));
    m_shapeSubscriptions.emplace(inserted.GetId(), SubscribeToShapeEvents(inserted));
    m_shapeAddedEvent(inserted);
}

void shapes::Picture::InsertShape(const std::size_t index, std::unique_ptr<IShape> shape) {
    if (!shape) {
        throw std::invalid_argument("Shape is null");
    }
    if (ContainsShape(shape->GetId())) {
        throw std::invalid_argument("Shape already exists");
    }

    IShape& inserted = *shape;
    const auto position = std::min(index, m_shapes.size());
    m_shapes.insert(m_shapes.begin() + static_cast<std::ptrdiff_t>(position), std::move(shape));
    m_shapeSubscriptions.emplace(inserted.GetId(), SubscribeToShapeEvents(inserted));
    m_shapeAddedEvent(inserted);
}

std::unique_ptr<shapes::IShape> shapes::Picture::TakeShape(const std::string& id) {
    const auto index = FindShapeIndex(id);
    if (index == m_shapes.size()) {
        return nullptr;
    }

    auto shape = std::move(m_shapes[index]);
    m_shapeRemovedEvent(*shape);
    UnsubscribeFromShape(id);
    m_shapes.erase(m_shapes.begin() + static_cast<std::ptrdiff_t>(index));
    return shape;
}

void shapes::Picture::MoveShape(const std::string& id, const double dx, const double dy) {
    const auto shape = FindShapeById(id);
    if (!shape) {
        throw std::invalid_argument("No such shape");
    }

    shape->Move(dx, dy);
}

void shapes::Picture::MovePicture(const double dx, const double dy) {
    for (auto& shape : m_shapes) {
        shape->Move(dx, dy);
    }
}

void shapes::Picture::DeleteShape(const std::string& id) {
    if (!TakeShape(id)) {
        throw std::invalid_argument("No such shape");
    }
}

void shapes::Picture::SetShapeBounds(const std::string& id, const gfx::Rect& bounds) {
    const auto shape = FindShapeById(id);
    if (!shape) {
        throw std::invalid_argument("No such shape");
    }

    shape->SetBounds(bounds);
}

void shapes::Picture::Clear() {
    while (!m_shapes.empty()) {
        (void)TakeShape(m_shapes.back()->GetId());
    }
}

void shapes::Picture::ReplaceWith(std::vector<std::unique_ptr<IShape>> shapes) {
    Clear();

    for (auto& shape : shapes) {
        AddShape(std::move(shape));
    }
}

void shapes::Picture::MoveShapeToIndex(const std::string& id, const size_t index) {
    const auto current = FindShapeIndex(id);
    if (current == m_shapes.size()) {
        if (auto* parent = FindParentGroup(id); parent != nullptr) {
            if (parent->MoveChildToIndex(id, index)) {
                m_orderChangedEvent();
            }
        }
        return;
    }

    if (m_shapes.size() < 2) {
        return;
    }

    const size_t target = std::min(index, m_shapes.size() - 1);
    if (current == target) {
        return;
    }

    auto shape = std::move(m_shapes[current]);
    m_shapes.erase(m_shapes.begin() + static_cast<std::ptrdiff_t>(current));
    m_shapes.insert(m_shapes.begin() + static_cast<std::ptrdiff_t>(target), std::move(shape));

    m_orderChangedEvent();
}

void shapes::Picture::ChangeColor(const std::string &id, const gfx::Color &color) {
    const auto shape = FindShapeById(id);
    if (!shape) {
        throw std::invalid_argument("No such shape");
    }

    shape->SetColor(color);
}

void shapes::Picture::ChangeShape(const std::string &id, std::unique_ptr<IShapeGeometry> geometry) {
    const auto shape = FindShapeById(id);
    if (!shape) {
        throw std::invalid_argument("No such shape");
    }

    shape->SetGeometry(std::move(geometry));
}

void shapes::Picture::DrawPicture(gfx::ICanvas& canvas) const {
    for (const auto& shape : m_shapes) {
        shape->Draw(canvas);
    }
}

size_t shapes::Picture::GetShapesCount() const {
    return m_shapes.size();
}

shapes::IShape& shapes::Picture::GetShape(const std::string& id) {
    const auto shape = FindShapeById(id);
    if (!shape) {
        throw std::invalid_argument("No such shape");
    }
    return *shape;
}

const shapes::IShape& shapes::Picture::GetShape(const std::string& id) const {
    const auto shape = FindShapeById(id);
    if (!shape) {
        throw std::invalid_argument("No such shape");
    }
    return *shape;
}

shapes::IShape* shapes::Picture::FindShapeById(const std::string& id) {
    for (const auto& shape : m_shapes) {
        if (shape->GetId() == id) {
            return shape.get();
        }
        if (auto* group = shape->AsGroup(); group != nullptr) {
            if (auto* found = group->FindChild(id); found != nullptr) {
                return found;
            }
        }
    }
    return nullptr;
}

const shapes::IShape* shapes::Picture::FindShapeById(const std::string& id) const {
    for (const auto& shape : m_shapes) {
        if (shape->GetId() == id) {
            return shape.get();
        }
        if (const auto* group = shape->AsGroup(); group != nullptr) {
            if (const auto* found = group->FindChild(id); found != nullptr) {
                return found;
            }
        }
    }
    return nullptr;
}

bool shapes::Picture::ContainsShape(const std::string& id) const {
    return FindShapeById(id) != nullptr;
}

shapes::IShape *shapes::Picture::FindShapeAt(const double x, const double y) {
    for (auto it = m_shapes.rbegin(); it != m_shapes.rend(); ++it) {
        if ((*it)->Contains(x, y)) {
            return it->get();
        }
    }
    return nullptr;
}

shapes::IShape* shapes::Picture::FindDeepestShapeAt(const double x, const double y) {
    for (auto it = m_shapes.rbegin(); it != m_shapes.rend(); ++it) {
        if (auto* hit = FindDeepestShape(**it, x, y); hit != nullptr) {
            return hit;
        }
    }
    return nullptr;
}

shapes::IShape* shapes::Picture::FindTopLevelOwner(const std::string& id) {
    for (const auto& shape : m_shapes) {
        if (shape->GetId() == id) {
            return shape.get();
        }
        if (const auto* group = shape->AsGroup(); group != nullptr && group->FindChild(id) != nullptr) {
            return shape.get();
        }
    }
    return nullptr;
}

const shapes::IShape* shapes::Picture::FindTopLevelOwner(const std::string& id) const {
    for (const auto& shape : m_shapes) {
        if (shape->GetId() == id) {
            return shape.get();
        }
        if (const auto* group = shape->AsGroup(); group != nullptr && group->FindChild(id) != nullptr) {
            return shape.get();
        }
    }
    return nullptr;
}

shapes::GroupShape* shapes::Picture::FindParentGroup(const std::string& id) {
    for (const auto& shape : m_shapes) {
        if (auto* parent = FindParentGroupIn(*shape, id); parent != nullptr) {
            return parent;
        }
    }
    return nullptr;
}

const shapes::GroupShape* shapes::Picture::FindParentGroup(const std::string& id) const {
    for (const auto& shape : m_shapes) {
        if (const auto* parent = FindParentGroupIn(*shape, id); parent != nullptr) {
            return parent;
        }
    }
    return nullptr;
}

boost::signals2::signal<void(const shapes::IShape &)> &shapes::Picture::OnShapeAdded() {
    return m_shapeAddedEvent;
}

boost::signals2::signal<void(const shapes::IShape &)> &shapes::Picture::OnShapeRemoved() {
    return m_shapeRemovedEvent;
}

boost::signals2::signal<void(const shapes::IShape &, double, double)> &shapes::Picture::OnShapeMoved() {
    return m_shapeMovedEvent;
}

boost::signals2::signal<void(const shapes::IShape &, const gfx::Color &)> &shapes::Picture::OnShapeColorChanged() {
    return m_shapeColorChangedEvent;
}

boost::signals2::signal<void(const shapes::IShape &, const shapes::IShapeGeometry &)> &shapes::Picture::OnShapeGeometryChanged() {
    return m_shapeGeometryChangedEvent;
}

boost::signals2::signal<void()> &shapes::Picture::OnOrderChanged() {
    return m_orderChangedEvent;
}

size_t shapes::Picture::GetShapeIndex(const std::string& id) const {
    return FindShapeIndex(id);
}

gfx::Rect shapes::Picture::GetShapeBounds(const std::string& id) const {
    const auto shape = FindShapeById(id);
    if (!shape) {
        throw std::invalid_argument("No such shape");
    }

    return shape->GetBounds();
}

const std::vector<std::unique_ptr<shapes::IShape>> &shapes::Picture::GetShapes() const {
    return m_shapes;
}

std::vector<std::unique_ptr<shapes::IShape>> &shapes::Picture::GetShapes() {
    return m_shapes;
}

shapes::IShape* shapes::Picture::FindTopLevelShape(const std::string& id) {
    const auto index = FindShapeIndex(id);
    return index == m_shapes.size() ? nullptr : m_shapes[index].get();
}

const shapes::IShape* shapes::Picture::FindTopLevelShape(const std::string& id) const {
    const auto index = FindShapeIndex(id);
    return index == m_shapes.size() ? nullptr : m_shapes[index].get();
}

size_t shapes::Picture::FindShapeIndex(const std::string& id) const {
    for (size_t i = 0; i < m_shapes.size(); ++i) {
        if (m_shapes[i]->GetId() == id) {
            return i;
        }
    }
    return m_shapes.size();
}

shapes::Picture::ShapeSubscriptions shapes::Picture::SubscribeToShapeEvents(IShape& shape) {
    ShapeSubscriptions subscriptions;

    subscriptions.moved = shape.OnMove().connect([this](const IShape& s, double dx, double dy) {
        m_shapeMovedEvent(s, dx, dy);
    });

    subscriptions.colorChanged = shape.OnColorChanged().connect([this](const IShape& s, const gfx::Color& color) {
        m_shapeColorChangedEvent(s, color);
    });

    subscriptions.geometryChanged = shape.OnGeometryChanged().connect([this](const IShape& s, const IShapeGeometry& geom) {
        m_shapeGeometryChangedEvent(s, geom);
    });

    return subscriptions;
}

void shapes::Picture::UnsubscribeFromShape(const std::string& id) {
    m_shapeSubscriptions.erase(id);
}
