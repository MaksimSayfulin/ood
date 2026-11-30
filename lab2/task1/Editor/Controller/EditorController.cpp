#include "EditorController.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <ranges>
#include <utility>

#include "../../Picture/model/DocumentSerializer.h"
#include "../../Shape/model/ShapeFactory.h"
#include "../View/EditorLayout.h"
#include "../Geometry/SelectionFrame.h"

namespace {
    constexpr double ANGLE_EPSILON = 1e-9;

    double PointerAngle(const gfx::Point& point, const gfx::Point& pivot) {
        return std::atan2(point.y - pivot.y, point.x - pivot.x);
    }

    double NormalizeAngleDelta(double angle) {
        constexpr double twoPi = 2.0 * std::numbers::pi;
        while (angle > std::numbers::pi) {
            angle -= twoPi;
        }
        while (angle < -std::numbers::pi) {
            angle += twoPi;
        }
        return angle;
    }

    void AppendShapeListRows(const shapes::IShape& shape, const std::string& parentId,
                             const std::size_t depth, std::vector<editor::ShapeListRow>& rows) {
        rows.push_back({shape.GetId(), parentId, depth, shape.AsGroup() != nullptr});

        const auto* group = shape.AsGroup();
        if (group == nullptr) {
            return;
        }

        const auto& children = group->GetChildren();
        for (auto it = children.rbegin(); it != children.rend(); ++it) {
            AppendShapeListRows(**it, group->GetId(), depth + 1, rows);
        }
    }

    struct ShapeLocation {
        shapes::GroupShape* parent = nullptr;
        std::size_t index = 0;
        bool found = false;
    };

    ShapeLocation LocateShape(shapes::Picture& document, const std::string& id) {
        const auto topLevelIndex = document.GetShapeIndex(id);
        if (topLevelIndex < document.GetShapesCount()) {
            return {nullptr, topLevelIndex, true};
        }

        auto* parent = document.FindParentGroup(id);
        if (parent == nullptr) {
            return {};
        }

        for (std::size_t i = 0; i < parent->GetChildCount(); ++i) {
            if (parent->GetChildren()[i]->GetId() == id) {
                return {parent, i, true};
            }
        }

        return {};
    }
}

editor::EditorController::EditorController(shapes::Picture& document) : m_document(document) {
}

void editor::EditorController::OnCommand(const UiCommand command) {
    m_lastError.clear();

    switch (command) {
    case UiCommand::Select:
        SetTool(Tool::Select);
        break;
    case UiCommand::DrawRectangle:
        SetTool(Tool::Rectangle);
        break;
    case UiCommand::DrawEllipse:
        SetTool(Tool::Ellipse);
        break;
    case UiCommand::DrawTriangle:
        SetTool(Tool::Triangle);
        break;
    case UiCommand::DeleteShape:
        DeleteSelected();
        break;
    case UiCommand::Group:
        GroupSelected();
        break;
    case UiCommand::Ungroup:
        UngroupSelected();
        break;
    case UiCommand::NewDocument:
        NewDocument();
        break;
    case UiCommand::OpenDocument:
        m_openFileRequested();
        break;
    case UiCommand::SaveDocument:
        if (m_filePath.empty()) {
            m_saveFileRequested();
        } else {
            SaveDocument();
        }
        break;
    case UiCommand::ColorRed:
        ChangeColor(gfx::Color{std::string{"#E6194B"}});
        break;
    case UiCommand::ColorGreen:
        ChangeColor(gfx::Color{std::string{"#3CB44B"}});
        break;
    case UiCommand::ColorBlue:
        ChangeColor(gfx::Color{std::string{"#4363D8"}});
        break;
    case UiCommand::ColorBlack:
        ChangeColor(gfx::Color{std::string{"#000000"}});
        break;
    case UiCommand::ColorWhite:
        ChangeColor(gfx::Color{std::string{"#FFFFFF"}});
        break;
    }
}

void editor::EditorController::OnPointerPressed(const gfx::Point& point, const bool toggle) {
    m_lastError.clear();

    if (m_create) {
        return;
    }

    if (m_tool != Tool::Select) {
        m_create = CreateGesture{point, point};
        return;
    }

    if (const auto selection = GetSelectionBounds();
        selection && SelectionFrame::HitTestRotationHandle(*selection, point)) {
        m_rotate = MakeRotateGesture(point);
        if (m_rotate->startStates.empty()) {
            m_rotate.reset();
        }
        return;
    }

    if (const auto hit = HitTestSelectedHandle(point); hit.has_value()) {
        m_resize = MakeResizeGesture(*hit, point);
        return;
    }

    if (HitTestSelectionFrame(point)) {
        m_move = MakeMoveGesture(point);
        return;
    }

    shapes::IShape* shape = m_document.FindShapeAt(point.x, point.y);
    if (shape == nullptr) {
        if (!toggle) {
            ClearSelection();
        }
        CancelGesture();
        return;
    }

    const std::string topLevelId = shape->GetId();
    const shapes::IShape* deepest = m_document.FindDeepestShapeAt(point.x, point.y);
    const std::string deepestId = deepest != nullptr ? deepest->GetId() : topLevelId;
    const bool topLevelSelected = IsSelected(topLevelId);
    const bool selectionInTopLevel = HasSelectionWithin(topLevelId);

    if (toggle) {
        const std::string targetId = selectionInTopLevel ? deepestId : topLevelId;

        if (targetId == topLevelId && selectionInTopLevel && topLevelSelected) {
            ToggleSelection(topLevelId);
        } else {
            RemoveFromSelection(topLevelId);
            ToggleSelection(targetId);
        }

        if (!IsSelected(targetId)) {
            CancelGesture();
            return;
        }

        m_move = MakeMoveGesture(point);
        return;
    }

    if (!selectionInTopLevel) {
        SelectOnly(topLevelId);
        m_move = MakeMoveGesture(point);
        m_move->pressedShapeId = topLevelId;
        return;
    }

    if (topLevelSelected) {
        m_move = MakeMoveGesture(point);
        m_move->pressedShapeId = topLevelId;
        if (deepestId != topLevelId) {
            m_move->pendingChildId = deepestId;
        }
        return;
    }

    if (IsSelected(deepestId)) {
        m_move = MakeMoveGesture(point);
        m_move->pressedShapeId = deepestId;
        return;
    }

    SelectOnly(deepestId);
    m_move = MakeMoveGesture(point);
    m_move->pressedShapeId = deepestId;
}

void editor::EditorController::OnPointerMoved(const gfx::Point& point, const bool disableSnap) {
    constexpr double overhang = SelectionFrame::overhang;
    const bool nearCanvas = point.x >= -overhang && point.y >= -overhang
        && point.x <= m_canvasSize.width + overhang && point.y <= m_canvasSize.height + overhang;

    const bool interactive = !m_selectedIds.empty() && !m_resize && !m_move && !m_rotate && nearCanvas;
    const auto selection = interactive ? GetSelectionBounds() : std::nullopt;
    m_rotationHovered = selection && SelectionFrame::HitTestRotationHandle(*selection, point);

    const auto hit = interactive && !m_rotationHovered
        ? HitTestSelectedHandle(point)
        : std::nullopt;
    m_hoveredHandle = hit.has_value() ? hit->handle : ResizeHandle::None;

    if (m_rotate) {
        ApplyRotation(point);
        return;
    }

    if (m_resize) {
        ApplyResize(point, disableSnap);
        return;
    }

    if (m_create) {
        m_create->current = point;
        return;
    }

    if (m_move) {
        ApplyMove(point, disableSnap);
    }
}

void editor::EditorController::OnPointerReleased(const gfx::Point&) {
    if (m_create) {
        CommitCreatedShape();
    }

    if (m_move && !m_move->moved) {
        if (m_move->pendingChildId.has_value()) {
            SelectOnly(*m_move->pendingChildId);
        } else if (m_move->pressedShapeId.has_value() && m_selectedIds.size() > 1) {
            SelectOnly(*m_move->pressedShapeId);
        }
    }

    CommitMove();
    CommitResize();
    CommitRotation();

    CancelGesture();
}

void editor::EditorController::OnCancel() {
    SetTool(Tool::Select);
    CancelGesture();
}

void editor::EditorController::OnCanvasResized(const gfx::Size size) {
    m_canvasSize = size;
}

void editor::EditorController::OnListRowPressed(const std::optional<std::size_t> row, const bool toggle) {
    m_lastError.clear();

    if (!row.has_value()) {
        if (!toggle) {
            ClearSelection();
        }
        return;
    }

    const auto id = ShapeIdAtRow(*row);
    if (!id.has_value()) {
        return;
    }

    if (toggle) {
        ToggleSelection(*id);
    } else {
        SelectOnly(*id);
    }

    m_listDraggedId = id;
}

void editor::EditorController::OnListRowMoved(const std::optional<std::size_t> row) {
    if (!m_listDraggedId.has_value() || !row.has_value()) {
        return;
    }

    const auto rows = GetShapeListRows();
    if (*row >= rows.size()) {
        return;
    }

    const auto& target = rows[*row];
    if (target.id == *m_listDraggedId) {
        return;
    }

    const auto source = LocateShape(m_document, *m_listDraggedId);
    const auto destination = LocateShape(m_document, target.id);
    if (!source.found || !destination.found || source.parent != destination.parent) {
        return;
    }

    if (source.index == destination.index) {
        return;
    }

    auto command = std::make_unique<ReorderShapesCommand>(m_document, *m_listDraggedId,
                                                          source.index, destination.index);
    try {
        command->Execute();
        m_history.Execute(std::move(command));
    } catch (const std::exception& error) {
        m_lastError = error.what();
    }
}

void editor::EditorController::OnListRowReleased() {
    m_listDraggedId.reset();
}

void editor::EditorController::OnListScrolled(const double steps) {
    m_listScroll = std::clamp(m_listScroll + steps * layout::shapeListRowHeight, 0.0, GetListMaxScroll());
}

editor::Tool editor::EditorController::GetTool() const {
    return m_tool;
}

std::optional<std::string> editor::EditorController::GetSelectedId() const {
    if (m_selectedIds.empty()) {
        return std::nullopt;
    }
    return m_selectedIds.back();
}

const std::vector<std::string> &editor::EditorController::GetSelectedIds() const {
    return m_selectedIds;
}

std::optional<gfx::Rect> editor::EditorController::GetSelectionBounds() const {
    if (m_selectedIds.empty()) {
        return std::nullopt;
    }

    std::vector<gfx::Rect> bounds;
    bounds.reserve(m_selectedIds.size());
    for (const auto& id : m_selectedIds) {
        bounds.push_back(m_document.GetShapeBounds(id));
    }

    return GroupBounds(bounds);
}

std::optional<gfx::Rect> editor::EditorController::GetDraftBounds() const {
    if (!m_create) {
        return std::nullopt;
    }

    return ConstrainToCanvas(Normalize(m_create->anchor, m_create->current));
}

editor::ResizeHandle editor::EditorController::GetHoveredHandle() const {
    return m_hoveredHandle;
}

bool editor::EditorController::IsRotationHovered() const {
    return m_rotationHovered;
}

double editor::EditorController::GetListScroll() const {
    return std::clamp(m_listScroll, 0.0, GetListMaxScroll());
}

std::size_t editor::EditorController::GetShapesCount() const {
    return m_document.GetShapesCount();
}

std::vector<editor::ShapeListRow> editor::EditorController::GetShapeListRows() const {
    std::vector<ShapeListRow> rows;

    const auto& shapes = m_document.GetShapes();
    for (const auto & shape : std::views::reverse(shapes)) {
        AppendShapeListRows(*shape, "", 0, rows);
    }

    return rows;
}

std::size_t editor::EditorController::GetShapeListRowCount() const {
    return GetShapeListRows().size();
}

const std::filesystem::path &editor::EditorController::GetFilePath() const {
    return m_filePath;
}

const std::string &editor::EditorController::GetLastError() const {
    return m_lastError;
}

void editor::EditorController::Undo() {
    try {
        m_history.Undo();
    } catch (const std::exception& error) {
        m_lastError = error.what();
    }

    PruneInvalidSelection();
}

void editor::EditorController::Redo() {
    try {
        m_history.Redo();
    } catch (const std::exception& error) {
        m_lastError = error.what();
    }

    PruneInvalidSelection();
}

bool editor::EditorController::CanUndo() const {
    return m_history.CanUndo();
}

bool editor::EditorController::CanRedo() const {
    return m_history.CanRedo();
}

void editor::EditorController::ChangeColor(const gfx::Color& color) {
    if (m_selectedIds.empty()) {
        return;
    }

    auto command = std::make_unique<ChangeColorCommand>(m_document, m_selectedIds, color);
    try {
        command->Execute();
        m_history.Execute(std::move(command));
    } catch (const std::exception& error) {
        m_lastError = error.what();
    }
}

void editor::EditorController::PruneInvalidSelection() {
    std::vector<std::string> kept;
    kept.reserve(m_selectedIds.size());

    for (const auto& id : m_selectedIds) {
        if (m_document.ContainsShape(id)) {
            kept.push_back(id);
        }
    }

    m_selectedIds = std::move(kept);
    m_foreignBoundsDirty = true;
}

void editor::EditorController::NewDocument() {
    m_document.Clear();
    m_filePath.clear();
    m_lastError.clear();
    m_history.Clear();
    ClearSelection();
    CancelGesture();
    SetTool(Tool::Select);
}

bool editor::EditorController::LoadDocument(const std::filesystem::path& path) {
    if (path.empty()) {
        m_lastError = "Не выбран файл для загрузки";
        return false;
    }

    try {
        auto shapes = shapes::DocumentSerializer::LoadFromFile(path);

        m_document.ReplaceWith(std::move(shapes));
        m_filePath = path;
        m_lastError.clear();
        m_history.Clear();
    } catch (const shapes::DocumentError& error) {
        m_lastError = error.what();
        return false;
    }

    ClearSelection();
    CancelGesture();
    return true;
}

bool editor::EditorController::SaveDocument(const std::filesystem::path& path) {
    if (path.empty()) {
        m_lastError = "Не выбран файл для сохранения";
        return false;
    }

    try {
        shapes::DocumentSerializer::SaveToFile(m_document.GetShapes(), path);
        m_filePath = path;
        m_lastError.clear();
    } catch (const shapes::DocumentError& error) {
        m_lastError = error.what();
        return false;
    }

    return true;
}

bool editor::EditorController::SaveDocument() {
    return SaveDocument(m_filePath);
}

bool editor::EditorController::HandleFilePrompt(const FilePromptMode mode, const std::filesystem::path& path) {
    return mode == FilePromptMode::Open ? LoadDocument(path) : SaveDocument(path);
}

boost::signals2::signal<void()> &editor::EditorController::OnOpenFileRequested() {
    return m_openFileRequested;
}

boost::signals2::signal<void()> &editor::EditorController::OnSaveFileRequested() {
    return m_saveFileRequested;
}

void editor::EditorController::SetTool(const Tool tool) {
    m_tool = tool;
    CancelGesture();
}

void editor::EditorController::SelectOnly(const std::string& id) {
    m_selectedIds.clear();
    m_selectedIds.push_back(id);
    m_foreignBoundsDirty = true;
}

void editor::EditorController::ToggleSelection(const std::string& id) {
    const auto it = std::find(m_selectedIds.begin(), m_selectedIds.end(), id);
    if (it != m_selectedIds.end()) {
        m_selectedIds.erase(it);
    } else {
        m_selectedIds.push_back(id);
    }
    m_foreignBoundsDirty = true;
}

void editor::EditorController::RemoveFromSelection(const std::string& id) {
    const auto it = std::find(m_selectedIds.begin(), m_selectedIds.end(), id);
    if (it == m_selectedIds.end()) {
        return;
    }

    m_selectedIds.erase(it);
    m_foreignBoundsDirty = true;
}

bool editor::EditorController::HasSelectionWithin(const std::string& topLevelId) const {
    return std::ranges::any_of(m_selectedIds, [this, &topLevelId](const std::string& id) {
        const auto* owner = m_document.FindTopLevelOwner(id);
        return owner != nullptr && owner->GetId() == topLevelId;
    });
}

void editor::EditorController::ClearSelection() {
    m_selectedIds.clear();
    m_foreignBoundsDirty = true;
    CancelGesture();
}

void editor::EditorController::DeleteSelected() {
    if (m_selectedIds.empty()) {
        return;
    }

    const auto ids = m_selectedIds;
    CancelGesture();

    auto command = std::make_unique<DeleteShapesCommand>(m_document, ids);
    try {
        command->Execute();
        m_history.Execute(std::move(command));
    } catch (const std::exception& error) {
        m_lastError = error.what();
    }

    m_selectedIds.clear();
    m_foreignBoundsDirty = true;
}

void editor::EditorController::GroupSelected() {
    std::vector<std::string> topLevelIds;
    topLevelIds.reserve(m_selectedIds.size());

    for (const auto& id : m_selectedIds) {
        if (m_document.GetShapeIndex(id) < m_document.GetShapesCount()) {
            topLevelIds.push_back(id);
        }
    }

    if (topLevelIds.size() < 2) {
        return;
    }

    CancelGesture();

    auto command = std::make_unique<GroupShapesCommand>(m_document, std::move(topLevelIds));
    auto groupId = command->GetGroupId();

    try {
        command->Execute();
        m_history.Execute(std::move(command));
    } catch (const std::exception& error) {
        m_lastError = error.what();
        return;
    }

    SelectOnly(groupId);
}

void editor::EditorController::UngroupSelected() {
    if (m_selectedIds.size() != 1) {
        return;
    }

    const auto id = m_selectedIds.front();
    const auto* shape = m_document.FindShapeById(id);
    if (shape == nullptr || shape->AsGroup() == nullptr) {
        return;
    }

    CancelGesture();

    auto command = std::make_unique<UngroupShapeCommand>(m_document, id);
    std::vector<std::string> childIds;

    try {
        command->Execute();
        childIds = command->GetChildIds();
        m_history.Execute(std::move(command));
    } catch (const std::exception& error) {
        m_lastError = error.what();
        return;
    }

    m_selectedIds = std::move(childIds);
    m_foreignBoundsDirty = true;
}

void editor::EditorController::CancelGesture() {
    if (m_rotate) {
        ApplyShapeStates(m_document, m_rotate->startStates);
        m_rotate.reset();
    }

    m_move.reset();
    m_resize.reset();
    m_create.reset();
    m_rotationHovered = false;
    m_activeGuides.clear();
}

const std::vector<gfx::Rect>& editor::EditorController::ForeignBounds() {
    if (!m_foreignBoundsDirty) {
        return m_foreignBoundsCache;
    }

    m_foreignBoundsCache.clear();
    m_foreignBoundsCache.reserve(m_document.GetShapesCount());

    for (const auto& shape : m_document.GetShapes()) {
        if (IsSelected(shape->GetId())) {
            continue;
        }
        m_foreignBoundsCache.push_back(shape->GetBounds());
    }

    m_foreignBoundsDirty = false;
    return m_foreignBoundsCache;
}

editor::SnapEngine::Snap editor::EditorController::SnapTo(const gfx::Rect& bounds, const int edges) {
    return SnapEngine::Find(bounds, ForeignBounds(), edges);
}

int editor::EditorController::SnapEdgesForHandle(const ResizeHandle handle) {
    using SnapEdge = SnapEngine::SnapEdge;

    switch (handle) {
    case ResizeHandle::TopLeft: return SnapEdge::Left | SnapEdge::Top;
    case ResizeHandle::Top: return SnapEdge::Top;
    case ResizeHandle::TopRight: return SnapEdge::Right | SnapEdge::Top;
    case ResizeHandle::Right: return SnapEdge::Right;
    case ResizeHandle::BottomRight: return SnapEdge::Right | SnapEdge::Bottom;
    case ResizeHandle::Bottom: return SnapEdge::Bottom;
    case ResizeHandle::BottomLeft: return SnapEdge::Left | SnapEdge::Bottom;
    case ResizeHandle::Left: return SnapEdge::Left;
    case ResizeHandle::None: break;
    }

    return 0;
}

const std::vector<editor::GuideLine> &editor::EditorController::GetActiveGuides() const {
    return m_activeGuides;
}

void editor::EditorController::AddShape(const gfx::Rect& bounds, const Tool tool) {
    auto command = std::make_unique<AddShapeCommand>(m_document, ToShapeType(tool), ConstrainToCanvas(bounds),
                                                    gfx::Color{std::string{DefaultColorFor(tool)}});

    std::optional<std::string> shapeId;
    try {
        command->Execute();
        shapeId = command->GetShapeId();
    } catch (const std::exception& error) {
        m_lastError = error.what();
        return;
    }

    m_history.Execute(std::move(command));
    SelectOnly(*shapeId);
}

std::optional<editor::EditorController::HandleHit>
editor::EditorController::HitTestSelectedHandle(const gfx::Point& point) const {
    std::optional<HandleHit> hit;
    double bestDistance = 0;

    for (const auto& id : m_selectedIds) {
        const auto bounds = m_document.GetShapeBounds(id);
        const auto handle = SelectionFrame::HitTestHandle(bounds, point);
        if (handle == ResizeHandle::None) {
            continue;
        }

        const auto [x, y] = SelectionFrame::GetHandleCenter(bounds, handle);
        const double distance = std::hypot(point.x - x, point.y - y);
        if (!hit.has_value() || distance < bestDistance) {
            hit = HandleHit{id, handle};
            bestDistance = distance;
        }
    }

    return hit;
}

bool editor::EditorController::HitTestSelectionFrame(const gfx::Point& point) const {
    for (const auto& id : m_selectedIds) {
        if (SelectionFrame::HitTestFrame(m_document.GetShapeBounds(id), point)) {
            return true;
        }
    }
    return false;
}

bool editor::EditorController::IsSelected(const std::string& id) const {
    return std::ranges::find(m_selectedIds, id) != m_selectedIds.end();
}

editor::EditorController::ResizeGesture editor::EditorController::MakeResizeGesture(const HandleHit& hit,
                                                                                const gfx::Point& point) const {
    ResizeGesture gesture;
    gesture.handle = hit.handle;
    gesture.id = hit.id;
    gesture.startBounds = m_document.GetShapeBounds(hit.id);
    gesture.startPointer = point;

    for (const auto& id : m_selectedIds) {
        if (id == hit.id) {
            continue;
        }
        gesture.otherIds.push_back(id);
        gesture.otherBounds.push_back(m_document.GetShapeBounds(id));
    }

    return gesture;
}

editor::EditorController::RotateGesture editor::EditorController::MakeRotateGesture(const gfx::Point& point) const {
    RotateGesture gesture;

    const auto selection = GetSelectionBounds();
    if (!selection) {
        return gesture;
    }

    gesture.pivot = selection->Center();
    gesture.lastPointerAngle = PointerAngle(point, gesture.pivot);

    for (const auto& id : m_selectedIds) {
        const auto* owner = m_document.FindTopLevelOwner(id);
        const bool ancestorSelected = owner != nullptr && owner->GetId() != id
            && IsSelected(owner->GetId());

        if (!ancestorSelected
            && std::ranges::find(gesture.rootIds, id) == gesture.rootIds.end()) {
            gesture.rootIds.push_back(id);
        }
    }

    gesture.startStates = CaptureShapeStates(m_document, gesture.rootIds);
    return gesture;
}

editor::EditorController::MoveGesture editor::EditorController::MakeMoveGesture(const gfx::Point& point) const {    MoveGesture gesture;

    for (const auto& id : m_selectedIds) {
        gesture.ids.push_back(id);
        gesture.startBounds.push_back(m_document.GetShapeBounds(id));
    }

    const auto group = GroupBounds(gesture.startBounds);
    gesture.grabOffset = {point.x - group.x, point.y - group.y};

    return gesture;
}

void editor::EditorController::ApplyMove(const gfx::Point& point, const bool disableSnap) {
    if (!m_move || m_move->ids.empty()) {
        return;
    }

    const auto group = GroupBounds(m_move->startBounds);
    gfx::Point delta{point.x - m_move->grabOffset.x - group.x, point.y - m_move->grabOffset.y - group.y};

    m_activeGuides.clear();

    if (!disableSnap) {
        gfx::Rect current = group;
        current.x += delta.x;
        current.y += delta.y;

        const auto [dx, dy, guides] = SnapTo(current);
        delta.x += dx;
        delta.y += dy;
        m_activeGuides = guides;
    }

    if (group.x + delta.x < 0) {
        delta.x = -group.x;
    }
    if (group.y + delta.y < 0) {
        delta.y = -group.y;
    }
    if (group.Right() + delta.x > m_canvasSize.width) {
        delta.x = m_canvasSize.width - group.Right();
    }
    if (group.Bottom() + delta.y > m_canvasSize.height) {
        delta.y = m_canvasSize.height - group.Bottom();
    }

    if (delta.x != 0 || delta.y != 0) {
        m_move->moved = true;
    }

    for (std::size_t i = 0; i < m_move->ids.size(); ++i) {
        auto bounds = m_move->startBounds[i];
        bounds.x += delta.x;
        bounds.y += delta.y;

        m_document.SetShapeBounds(m_move->ids[i], ConstrainToCanvas(bounds));
    }
}

void editor::EditorController::ApplyResize(const gfx::Point& point, const bool disableSnap) {
    if (!m_resize || !IsSelected(m_resize->id)) {
        return;
    }

    const gfx::Point delta{point.x - m_resize->startPointer.x, point.y - m_resize->startPointer.y};

    auto bounds = SelectionFrame::ApplyHandle(m_resize->startBounds, m_resize->handle, delta,
                                              minShapeSize, m_canvasSize);

    m_activeGuides.clear();

    if (!disableSnap) {
        const auto snap = SnapTo(bounds, SnapEdgesForHandle(m_resize->handle));
        bounds.x += snap.dx;
        bounds.y += snap.dy;
        m_activeGuides = snap.guides;
        bounds = ConstrainToCanvas(bounds);
    }

    m_document.SetShapeBounds(m_resize->id, bounds);

    if (m_resize->startBounds.width <= 0 || m_resize->startBounds.height <= 0) {
        return;
    }

    const double scaleX = bounds.width / m_resize->startBounds.width;
    const double scaleY = bounds.height / m_resize->startBounds.height;

    for (std::size_t i = 0; i < m_resize->otherIds.size(); ++i) {
        const auto& other = m_resize->otherBounds[i];

        const gfx::Rect scaled{m_resize->startBounds.x + (other.x - m_resize->startBounds.x) * scaleX,
                               m_resize->startBounds.y + (other.y - m_resize->startBounds.y) * scaleY,
                               other.width * scaleX,
                               other.height * scaleY};

        m_document.SetShapeBounds(m_resize->otherIds[i], ConstrainToCanvas(scaled));
    }
}

void editor::EditorController::ApplyRotation(const gfx::Point& point) {
    if (!m_rotate) {
        return;
    }

    const double currentAngle = PointerAngle(point, m_rotate->pivot);
    m_rotate->totalAngle += NormalizeAngleDelta(currentAngle - m_rotate->lastPointerAngle);
    m_rotate->lastPointerAngle = currentAngle;

    ApplyShapeStates(m_document, m_rotate->startStates);

    const double degrees = m_rotate->totalAngle * 180.0 / std::numbers::pi;

    for (const auto& id : m_rotate->rootIds) {
        if (auto* shape = m_document.FindShapeById(id); shape != nullptr) {
            shape->RotateAround(m_rotate->pivot, degrees);
        }
    }
}

void editor::EditorController::CommitCreatedShape() {
    const auto anchor = m_create->anchor;
    const auto drawn = Normalize(anchor, m_create->current);
    const auto tool = m_tool;

    CancelGesture();

    auto bounds = drawn;

    if (bounds.width <= 0.0 || bounds.height <= 0.0) {
        return;
    }

    if (bounds.width < minShapeSize && bounds.height < minShapeSize) {
        return;
    }

    bounds.width = std::max(bounds.width, minShapeSize);
    bounds.height = std::max(bounds.height, minShapeSize);
    AddShape(ConstrainToCanvas(bounds), tool);
}

void editor::EditorController::CommitMove() {
    if (!m_move) {
        return;
    }

    const auto gesture = *m_move;
    m_move.reset();

    if (gesture.ids.empty()) {
        return;
    }

    std::vector<std::string> ids;
    std::vector<gfx::Rect> startBounds;
    std::vector<gfx::Rect> bounds;
    ids.reserve(gesture.ids.size());
    startBounds.reserve(gesture.ids.size());
    bounds.reserve(gesture.ids.size());

    for (std::size_t i = 0; i < gesture.ids.size(); ++i) {
        const auto& id = gesture.ids[i];
        ids.push_back(id);
        startBounds.push_back(gesture.startBounds[i]);
        bounds.push_back(m_document.GetShapeBounds(id));
    }

    bool changed = false;
    for (std::size_t i = 0; i < startBounds.size(); ++i) {
        if (startBounds[i] != bounds[i]) {
            changed = true;
            break;
        }
    }

    if (!changed) {
        return;
    }

    try {
        m_history.Execute(std::make_unique<MoveShapesCommand>(m_document, ids, startBounds, bounds));
    } catch (const std::exception& error) {
        m_lastError = error.what();
    }
}

void editor::EditorController::CommitResize() {
    if (!m_resize) {
        return;
    }

    const auto gesture = *m_resize;
    m_resize.reset();

    if (!IsSelected(gesture.id)) {
        return;
    }

    std::vector<std::string> ids;
    std::vector<gfx::Rect> startBounds;
    std::vector<gfx::Rect> bounds;
    ids.reserve(gesture.otherIds.size() + 1);
    startBounds.reserve(gesture.otherIds.size() + 1);
    bounds.reserve(gesture.otherIds.size() + 1);

    ids.push_back(gesture.id);
    startBounds.push_back(gesture.startBounds);
    bounds.push_back(m_document.GetShapeBounds(gesture.id));

    for (std::size_t i = 0; i < gesture.otherIds.size(); ++i) {
        const auto& id = gesture.otherIds[i];
        ids.push_back(id);
        startBounds.push_back(gesture.otherBounds[i]);
        bounds.push_back(m_document.GetShapeBounds(id));
    }

    bool changed = false;
    for (std::size_t i = 0; i < startBounds.size(); ++i) {
        if (!(startBounds[i] == bounds[i])) {
            changed = true;
            break;
        }
    }

    if (!changed) {
        return;
    }

    try {
        m_history.Execute(std::make_unique<ResizeShapesCommand>(m_document, ids, startBounds, bounds));
    } catch (const std::exception& error) {
        m_lastError = error.what();
    }
}

void editor::EditorController::CommitRotation() {
    if (!m_rotate) {
        return;
    }

    const auto gesture = *m_rotate;
    m_rotate.reset();

    if (std::abs(gesture.totalAngle) <= ANGLE_EPSILON) {
        return;
    }

    auto after = CaptureShapeStates(m_document, gesture.rootIds);
    if (after == gesture.startStates) {
        return;
    }

    try {
        m_history.Execute(std::make_unique<RotateShapesCommand>(m_document, gesture.startStates, std::move(after)));
    } catch (const std::exception& error) {
        m_lastError = error.what();
    }
}

gfx::Rect editor::EditorController::GroupBounds(const std::vector<gfx::Rect>& bounds) {
    if (bounds.empty()) {
        return {};
    }

    double left = bounds.front().x;
    double top = bounds.front().y;
    double right = bounds.front().Right();
    double bottom = bounds.front().Bottom();

    for (const auto& bound : bounds) {
        left = std::min(left, bound.x);
        top = std::min(top, bound.y);
        right = std::max(right, bound.Right());
        bottom = std::max(bottom, bound.Bottom());
    }

    return {left, top, right - left, bottom - top};
}

gfx::Rect editor::EditorController::Normalize(const gfx::Point& anchor, const gfx::Point& point) {
    return {std::min(anchor.x, point.x), std::min(anchor.y, point.y),
            std::abs(point.x - anchor.x), std::abs(point.y - anchor.y)};
}

gfx::Rect editor::EditorController::ConstrainToCanvas(gfx::Rect bounds) const {
    bounds.width = std::clamp(bounds.width, 0.0, m_canvasSize.width);
    bounds.height = std::clamp(bounds.height, 0.0, m_canvasSize.height);
    bounds.x = std::clamp(bounds.x, 0.0, m_canvasSize.width - bounds.width);
    bounds.y = std::clamp(bounds.y, 0.0, m_canvasSize.height - bounds.height);

    return bounds;
}

std::optional<std::string> editor::EditorController::ShapeIdAtRow(const std::size_t row) const {
    const auto rows = GetShapeListRows();
    if (row >= rows.size()) {
        return std::nullopt;
    }

    return rows[row].id;
}

double editor::EditorController::GetListMaxScroll() const {
    const double visible = std::max(0.0, m_canvasSize.height - layout::shapeListHeaderHeight);
    const double content = static_cast<double>(GetShapeListRowCount()) * layout::shapeListRowHeight;

    return std::max(0.0, content - visible);
}
