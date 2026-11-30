#include "Commands.h"

#include <algorithm>
#include <ranges>
#include <stdexcept>
#include <unordered_set>
#include <utility>

#include "../../Shape/model/ShapeFactory.h"

namespace {
    void ApplyBounds(shapes::Picture& document, const std::vector<std::string>& ids, const std::vector<gfx::Rect>& bounds) {
        for (std::size_t i = 0; i < ids.size(); ++i) {
            document.SetShapeBounds(ids[i], bounds[i]);
        }
    }

    void CaptureTree(const shapes::IShape& shape, std::unordered_set<std::string>& seen,
                     std::vector<editor::ShapeState>& states) {
        if (!seen.insert(shape.GetId()).second) {
            return;
        }

        states.push_back({shape.GetId(), shape.GetLocalBounds(), shape.GetAngle(),
                          shape.AsGroup() != nullptr});

        if (const auto* group = shape.AsGroup(); group != nullptr) {
            for (const auto& child : group->GetChildren()) {
                CaptureTree(*child, seen, states);
            }
        }
    }

    std::string GenerateGroupId(const shapes::Picture& document) {
        std::string id;
        do {
            id = shapes::ShapeFactory::GenerateShapeId();
        } while (document.ContainsShape(id));

        return id;
    }

    std::vector<std::pair<std::size_t, std::string>> TopLevelOrder(const shapes::Picture& document,
                                                                   const std::vector<std::string>& ids) {
        std::vector<std::pair<std::size_t, std::string>> ordered;
        ordered.reserve(ids.size());

        for (const auto& id : ids) {
            const auto index = document.GetShapeIndex(id);
            if (index < document.GetShapesCount()) {
                ordered.emplace_back(index, id);
            }
        }

        std::sort(ordered.begin(), ordered.end());
        return ordered;
    }
}

editor::AddShapeCommand::AddShapeCommand(shapes::Picture& document, std::string_view type, gfx::Rect bounds,
                                         gfx::Color color)
    : m_document(document)
    , m_type(std::string{type})
    , m_bounds(bounds)
    , m_color(std::move(color)) {}

void editor::AddShapeCommand::Execute() {
    if (m_added) {
        return;
    }

    auto geometry = shapes::ShapeFactory::CreateGeometry(m_type, m_bounds);

    if (m_id.empty()) {
        m_id = shapes::ShapeFactory::GenerateShapeId();
    }

    m_document.AddShape(m_id, m_color, std::move(geometry));
    m_added = true;
}

void editor::AddShapeCommand::Unexecute() {
    if (!m_added) {
        return;
    }

    m_document.DeleteShape(m_id);
    m_added = false;
}

const std::string &editor::AddShapeCommand::GetShapeId() const {
    return m_id;
}

editor::DeleteShapesCommand::DeleteShapesCommand(shapes::Picture& document, std::vector<std::string> ids)
    : m_document(document)
    , m_ids(std::move(ids)) {}

std::unique_ptr<shapes::IShape> editor::DeleteShapesCommand::TakeFromParent(
    const std::optional<std::string>& parentGroupId, const std::string& id) const {
    if (!parentGroupId.has_value()) {
        return m_document.TakeShape(id);
    }

    auto* parent = m_document.FindShapeById(*parentGroupId);
    auto* group = parent != nullptr ? parent->AsGroup() : nullptr;
    if (group == nullptr) {
        throw std::invalid_argument("Родительская группа для удаления не найдена");
    }

    return group->TakeChild(id);
}

void editor::DeleteShapesCommand::InsertIntoParent(
    const std::optional<std::string>& parentGroupId, const std::size_t index,
    std::unique_ptr<shapes::IShape> shape) {
    if (!parentGroupId.has_value()) {
        m_document.InsertShape(index, std::move(shape));
        return;
    }

    auto* parent = m_document.FindShapeById(*parentGroupId);
    auto* group = parent != nullptr ? parent->AsGroup() : nullptr;
    if (group == nullptr) {
        throw std::invalid_argument("Родительская группа для восстановления не найдена");
    }

    group->InsertChild(index, std::move(shape));
}

bool editor::DeleteShapesCommand::DeleteFromGroup(shapes::GroupShape& group,
                                                  const std::unordered_set<std::string>& ids) {
    bool changed = false;

    for (std::size_t i = 0; i < group.GetChildCount();) {
        auto* child = group.GetChildren()[i].get();
        const std::string childId = child->GetId();

        if (ids.contains(childId)) {
            auto removed = group.TakeChild(childId);
            m_removed.push_back({group.GetId(), i, std::move(removed)});
            changed = true;
            continue;
        }

        auto* nested = child->AsGroup();
        if (nested != nullptr && DeleteFromGroup(*nested, ids)) {
            changed = true;

            if (nested->GetChildCount() == 0) {
                auto collapsed = group.TakeChild(childId);
                m_collapsed.push_back({group.GetId(), i,
                                       std::unique_ptr<shapes::GroupShape>(
                                           static_cast<shapes::GroupShape*>(collapsed.release())),
                                       std::nullopt});
                continue;
            }

            if (nested->GetChildCount() == 1) {
                auto collapsed = group.TakeChild(childId);
                std::unique_ptr<shapes::GroupShape> groupHolder(
                    static_cast<shapes::GroupShape*>(collapsed.release()));
                const std::string onlyChildId = groupHolder->GetChildren().front()->GetId();
                auto onlyChild = groupHolder->TakeChild(onlyChildId);

                group.InsertChild(i, std::move(onlyChild));
                m_collapsed.push_back({group.GetId(), i, std::move(groupHolder), onlyChildId});
                ++i;
                continue;
            }
        }

        ++i;
    }

    return changed;
}

bool editor::DeleteShapesCommand::DeleteFromTopLevel(const std::unordered_set<std::string>& ids) {
    bool changed = false;

    for (std::size_t i = 0; i < m_document.GetShapesCount();) {
        auto* shape = m_document.GetShapes()[i].get();
        const std::string id = shape->GetId();

        if (ids.contains(id)) {
            auto removed = m_document.TakeShape(id);
            m_removed.push_back({std::nullopt, i, std::move(removed)});
            changed = true;
            continue;
        }

        auto* group = shape->AsGroup();
        if (group != nullptr && DeleteFromGroup(*group, ids)) {
            changed = true;

            if (group->GetChildCount() == 0) {
                auto collapsed = m_document.TakeShape(id);
                m_collapsed.push_back({std::nullopt, i,
                                       std::unique_ptr<shapes::GroupShape>(
                                           static_cast<shapes::GroupShape*>(collapsed.release())),
                                       std::nullopt});
                continue;
            }

            if (group->GetChildCount() == 1) {
                auto collapsed = m_document.TakeShape(id);
                std::unique_ptr<shapes::GroupShape> groupHolder(
                    static_cast<shapes::GroupShape*>(collapsed.release()));
                const std::string onlyChildId = groupHolder->GetChildren().front()->GetId();
                auto onlyChild = groupHolder->TakeChild(onlyChildId);

                m_document.InsertShape(i, std::move(onlyChild));
                m_collapsed.push_back({std::nullopt, i, std::move(groupHolder), onlyChildId});
                ++i;
                continue;
            }
        }

        ++i;
    }

    return changed;
}

void editor::DeleteShapesCommand::Execute() {
    if (m_executed) {
        return;
    }

    m_removed.clear();
    m_collapsed.clear();

    const std::unordered_set<std::string> ids(m_ids.begin(), m_ids.end());
    DeleteFromTopLevel(ids);
    m_executed = true;
}

void editor::DeleteShapesCommand::Unexecute() {
    if (!m_executed) {
        return;
    }

    for (auto & record : std::views::reverse(m_collapsed)) {
        if (record.childId.has_value()) {
            auto child = TakeFromParent(record.parentGroupId, *record.childId);
            record.group->AddChild(std::move(child));
        }
        InsertIntoParent(record.parentGroupId, record.index, std::move(record.group));
    }

    for (auto & it : std::views::reverse(m_removed)) {
        InsertIntoParent(it.parentGroupId, it.index, std::move(it.shape));
    }

    m_collapsed.clear();
    m_removed.clear();
    m_executed = false;
}

editor::GroupShapesCommand::GroupShapesCommand(shapes::Picture& document, std::vector<std::string> ids)
    : m_document(document)
    , m_memberIds(std::move(ids))
    , m_groupId(GenerateGroupId(document)) {}

void editor::GroupShapesCommand::Execute() {
    if (m_executed) {
        return;
    }

    if (m_memberIndices.empty()) {
        auto ordered = TopLevelOrder(m_document, m_memberIds);
        if (ordered.size() < 2) {
            throw std::invalid_argument("Для группировки нужно выбрать две фигуры");
        }

        m_memberIds.clear();
        m_memberIndices.clear();
        for (const auto& [index, id] : ordered) {
            m_memberIndices.push_back(index);
            m_memberIds.push_back(id);
        }
    }

    auto group = m_emptyGroup
        ? std::move(m_emptyGroup)
        : std::make_unique<shapes::GroupShape>(m_groupId);

    for (const auto& id : m_memberIds) {
        auto member = m_document.TakeShape(id);
        if (!member) {
            throw std::invalid_argument("Фигура для группировки не найдена");
        }
        group->AddChild(std::move(member));
    }

    m_document.InsertShape(m_document.GetShapesCount(), std::move(group));
    m_executed = true;
}

void editor::GroupShapesCommand::Unexecute() {
    if (!m_executed) {
        return;
    }

    auto groupShape = m_document.TakeShape(m_groupId);
    auto* group = groupShape ? groupShape->AsGroup() : nullptr;
    if (group == nullptr) {
        throw std::invalid_argument("Группа для разгруппировки не найдена");
    }

    m_emptyGroup.reset(static_cast<shapes::GroupShape*>(groupShape.release()));
    auto children = m_emptyGroup->TakeChildren();

    for (std::size_t i = 0; i < children.size() && i < m_memberIndices.size(); ++i) {
        m_document.InsertShape(m_memberIndices[i], std::move(children[i]));
    }

    m_executed = false;
}

const std::string &editor::GroupShapesCommand::GetGroupId() const {
    return m_groupId;
}

editor::UngroupShapeCommand::UngroupShapeCommand(shapes::Picture& document, std::string groupId)
    : m_document(document)
    , m_groupId(std::move(groupId)) {}

void editor::UngroupShapeCommand::Execute() {
    if (m_executed) {
        return;
    }

    if (m_childIds.empty()) {
        m_groupIndex = m_document.GetShapeIndex(m_groupId);
        if (m_groupIndex == m_document.GetShapesCount()) {
            throw std::invalid_argument("Группа для разгруппировки не найдена");
        }
    }

    auto groupShape = m_document.TakeShape(m_groupId);
    auto* group = groupShape ? groupShape->AsGroup() : nullptr;
    if (group == nullptr) {
        throw std::invalid_argument("Выбранная фигура не является группой");
    }

    m_emptyGroup.reset(static_cast<shapes::GroupShape*>(groupShape.release()));
    m_childIds.clear();
    for (const auto& child : m_emptyGroup->GetChildren()) {
        m_childIds.push_back(child->GetId());
    }

    auto children = m_emptyGroup->TakeChildren();
    for (std::size_t i = 0; i < children.size(); ++i) {
        m_document.InsertShape(m_groupIndex + i, std::move(children[i]));
    }

    m_executed = true;
}

void editor::UngroupShapeCommand::Unexecute() {
    if (!m_executed) {
        return;
    }

    auto group = std::move(m_emptyGroup);
    if (!group) {
        throw std::invalid_argument("Состояние группы потеряно");
    }

    for (const auto& id : m_childIds) {
        auto child = m_document.TakeShape(id);
        if (!child) {
            throw std::invalid_argument("Дочерняя фигура группы не найдена");
        }
        group->AddChild(std::move(child));
    }

    m_document.InsertShape(m_groupIndex, std::move(group));
    m_executed = false;
}

const std::vector<std::string> &editor::UngroupShapeCommand::GetChildIds() const {
    return m_childIds;
}

editor::MoveShapesCommand::MoveShapesCommand(shapes::Picture& document, std::vector<std::string> ids,
                                             std::vector<gfx::Rect> startBounds, std::vector<gfx::Rect> bounds)
    : m_document(document)
    , m_ids(std::move(ids))
    , m_startBounds(std::move(startBounds))
    , m_bounds(std::move(bounds)) {}

void editor::MoveShapesCommand::Execute() {
    ApplyBounds(m_document, m_ids, m_bounds);
}

void editor::MoveShapesCommand::Unexecute() {
    ApplyBounds(m_document, m_ids, m_startBounds);
}

editor::ResizeShapesCommand::ResizeShapesCommand(shapes::Picture& document, std::vector<std::string> ids,
                                                   std::vector<gfx::Rect> startBounds, std::vector<gfx::Rect> bounds)
    : m_document(document)
    , m_ids(std::move(ids))
    , m_startBounds(std::move(startBounds))
    , m_bounds(std::move(bounds)) {}

void editor::ResizeShapesCommand::Execute() {
    ApplyBounds(m_document, m_ids, m_bounds);
}

void editor::ResizeShapesCommand::Unexecute() {
    ApplyBounds(m_document, m_ids, m_startBounds);
}

editor::ChangeColorCommand::ChangeColorCommand(shapes::Picture& document, std::vector<std::string> ids,
                                                gfx::Color newColor)
    : m_document(document)
    , m_ids(std::move(ids))
    , m_newColor(std::move(newColor)) {}

void editor::ChangeColorCommand::CaptureColors(const shapes::IShape& shape) {
    m_oldColors.try_emplace(shape.GetId(), shape.GetColor());

    if (const auto* group = shape.AsGroup(); group != nullptr) {
        for (const auto& child : group->GetChildren()) {
            CaptureColors(*child);
        }
    }
}

void editor::ChangeColorCommand::RestoreColors(shapes::IShape& shape) {
    const auto it = m_oldColors.find(shape.GetId());
    if (it != m_oldColors.end()) {
        m_document.ChangeColor(shape.GetId(), it->second);
    }

    if (auto* group = shape.AsGroup(); group != nullptr) {
        for (const auto& child : group->GetChildren()) {
            RestoreColors(*child);
        }
    }
}

void editor::ChangeColorCommand::Execute() {
    if (m_executed) {
        return;
    }

    m_oldColors.clear();

    for (const auto& id : m_ids) {
        if (const auto* shape = m_document.FindShapeById(id); shape != nullptr) {
            CaptureColors(*shape);
        }
    }

    for (const auto& id : m_ids) {
        m_document.ChangeColor(id, m_newColor);
    }

    m_executed = true;
}

void editor::ChangeColorCommand::Unexecute() {
    if (!m_executed) {
        return;
    }

    for (auto& shape : m_document.GetShapes()) {
        RestoreColors(*shape);
    }

    m_executed = false;
}

editor::ReorderShapesCommand::ReorderShapesCommand(shapes::Picture& document, std::string id, std::size_t fromIndex,
                                                   std::size_t toIndex)
    : m_document(document)
    , m_id(std::move(id))
    , m_fromIndex(fromIndex)
    , m_toIndex(toIndex) {}

void editor::ReorderShapesCommand::Execute() {
    m_document.MoveShapeToIndex(m_id, m_toIndex);
}

void editor::ReorderShapesCommand::Unexecute() {
    m_document.MoveShapeToIndex(m_id, m_fromIndex);
}

std::vector<editor::ShapeState> editor::CaptureShapeStates(
    const shapes::Picture& document, const std::vector<std::string>& rootIds) {
    std::vector<ShapeState> states;
    std::unordered_set<std::string> seen;

    for (const auto& id : rootIds) {
        if (const auto* shape = document.FindShapeById(id); shape != nullptr) {
            CaptureTree(*shape, seen, states);
        }
    }

    return states;
}

void editor::ApplyShapeStates(shapes::Picture& document, const std::vector<ShapeState>& states) {
    for (const auto& state : states) {
        auto* shape = document.FindShapeById(state.id);
        if (shape == nullptr) {
            continue;
        }

        if (!state.group) {
            shape->SetLocalBounds(state.localBounds);
        }
        shape->SetAngle(state.angle);
    }
}

editor::RotateShapesCommand::RotateShapesCommand(shapes::Picture& document,
                                                 std::vector<ShapeState> before,
                                                 std::vector<ShapeState> after)
    : m_document(document)
    , m_before(std::move(before))
    , m_after(std::move(after)) {}

void editor::RotateShapesCommand::Execute() {
    ApplyShapeStates(m_document, m_after);
}

void editor::RotateShapesCommand::Unexecute() {
    ApplyShapeStates(m_document, m_before);
}
