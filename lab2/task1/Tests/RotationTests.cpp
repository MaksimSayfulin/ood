#include <cmath>
#include <filesystem>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

#include "../Catch/Catch.hpp"
#include "../Editor/Controller/EditorController.h"
#include "../Editor/Geometry/SelectionFrame.h"
#include "../Graphics/Canvas/CanvasSVG/CanvasSvg.h"
#include "../Picture/model/DocumentSerializer.h"
#include "../Shape/model/GroupShape/GroupShape.h"
#include "../Shape/model/Shape/Shape.h"
#include "../Shape/model/ShapeFactory.h"

namespace {
    constexpr gfx::Size canvas{1600, 1000};
    constexpr double epsilon = 1e-6;

    bool Near(const double left, const double right) {
        return std::abs(left - right) <= epsilon;
    }

    struct Editor {
        std::ostringstream svg;
        gfx::CanvasSvg canvasOutput;
        shapes::Picture document;
        editor::EditorController controller;

        Editor() : canvasOutput(svg), document(canvasOutput), controller(document) {
            controller.OnCanvasResized(canvas);
        }

        void Add(const std::string& id, const std::string& type, const gfx::Rect& bounds) {
            document.AddShape(id, gfx::Color("#4363D8"), shapes::ShapeFactory::CreateGeometry(type, bounds));
        }

        [[nodiscard]] gfx::Rect BoundsOf(const std::string& id) const {
            return document.GetShapeBounds(id);
        }

        [[nodiscard]] std::vector<std::string> TopLevelIds() const {
            std::vector<std::string> ids;
            for (const auto& shape : document.GetShapes()) {
                ids.push_back(shape->GetId());
            }
            return ids;
        }

        [[nodiscard]] std::vector<std::string> ChildIds(const std::string& groupId) const {
            std::vector<std::string> ids;
            const auto* group = document.FindShapeById(groupId)->AsGroup();
            for (const auto& child : group->GetChildren()) {
                ids.push_back(child->GetId());
            }
            return ids;
        }

        [[nodiscard]] const shapes::IShape* Find(const std::string& id) const {
            return document.FindShapeById(id);
        }

        [[nodiscard]] double AngleOf(const std::string& id) const {
            return document.FindShapeById(id)->GetAngle();
        }

        [[nodiscard]] gfx::Point CenterOf(const std::string& id) const {
            return document.FindShapeById(id)->GetLocalBounds().Center();
        }
    };

    void Click(Editor& editor, const gfx::Point& point, const bool toggle = false) {
        editor.controller.OnPointerPressed(point, toggle);
        editor.controller.OnPointerReleased(point);
    }

    void Drag(Editor& editor, const gfx::Point& from, const gfx::Point& to) {
        editor.controller.OnPointerPressed(from);
        editor.controller.OnPointerMoved(to, true);
        editor.controller.OnPointerReleased(to);
    }

    void GroupSelection(Editor& editor) {
        editor.controller.OnCommand(editor::UiCommand::Group);
    }

    void SelectChild(Editor& editor, const gfx::Point& point) {
        Click(editor, point);
        Click(editor, point);
    }

    void RotateSelectionBy(Editor& editor, const double degrees) {
        const auto selection = editor.controller.GetSelectionBounds();
        REQUIRE(selection.has_value());

        const auto pivot = selection->Center();
        const auto start = editor::SelectionFrame::GetRotationHandleCenter(*selection);
        const double radius = std::hypot(start.x - pivot.x, start.y - pivot.y);
        const double startAngle = std::atan2(start.y - pivot.y, start.x - pivot.x);
        const double endAngle = startAngle + degrees * std::numbers::pi / 180.0;

        const gfx::Point end{pivot.x + radius * std::cos(endAngle),
                             pivot.y + radius * std::sin(endAngle)};

        editor.controller.OnPointerPressed(start);
        editor.controller.OnPointerMoved(end, true);
        editor.controller.OnPointerReleased(end);
    }

    std::string MakeGroup(Editor& editor, const std::string& first, const std::string& second) {
        Click(editor, editor.CenterOf(first));
        Click(editor, editor.CenterOf(second), true);
        GroupSelection(editor);
        return *editor.controller.GetSelectedId();
    }

    struct Nested {
        std::string inner;
        std::string outer;
    };

    Nested MakeNested(Editor& editor) {
        editor.Add("A", "rectangle", {100, 100, 60, 60});
        editor.Add("B", "rectangle", {300, 100, 60, 60});
        editor.Add("C", "rectangle", {500, 100, 60, 60});

        const auto inner = MakeGroup(editor, "A", "B");
        Click(editor, editor.CenterOf("C"), true);
        GroupSelection(editor);

        return {inner, *editor.controller.GetSelectedId()};
    }

    struct DeletionExample {
        std::string outer;
        std::string innerF;
    };

    DeletionExample MakeDeletionExample(Editor& editor) {
        editor.Add("A", "rectangle", {0, 0, 50, 50});
        editor.Add("B", "rectangle", {100, 0, 50, 50});
        editor.Add("D", "rectangle", {200, 0, 50, 50});
        editor.Add("E", "rectangle", {300, 0, 50, 50});
        editor.Add("G", "rectangle", {400, 0, 50, 50});
        editor.Add("H", "rectangle", {500, 0, 50, 50});

        const auto innerF = MakeGroup(editor, "G", "H");

        Click(editor, editor.CenterOf("D"));
        Click(editor, editor.CenterOf("E"), true);
        Click(editor, editor.CenterOf("G"), true);
        GroupSelection(editor);

        return {*editor.controller.GetSelectedId(), innerF};
    }
}

TEST_CASE("первый щелчок выбирает группу, второй — ребёнка, drag двигает группу") {
    Editor editor;
    editor.Add("A", "rectangle", {100, 100, 100, 100});
    editor.Add("B", "rectangle", {300, 100, 100, 100});
    const auto groupId = MakeGroup(editor, "A", "B");

    Click(editor, {700, 500});
    Click(editor, {150, 150});
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{groupId});

    Click(editor, {150, 150});
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{"A"});

    Click(editor, {700, 500});
    Click(editor, {150, 150});
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{groupId});

    Drag(editor, {150, 150}, {190, 170});
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{groupId});
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(140, epsilon));
    REQUIRE_THAT(editor.BoundsOf("B").x, Catch::Matchers::WithinAbs(340, epsilon));
    REQUIRE_THAT(editor.BoundsOf("B").y, Catch::Matchers::WithinAbs(120, epsilon));
}

TEST_CASE("выбранный ребёнок двигается отдельно, структура группы не меняется") {
    Editor editor;
    editor.Add("A", "rectangle", {100, 100, 100, 100});
    editor.Add("B", "rectangle", {300, 100, 100, 100});
    const auto groupId = MakeGroup(editor, "A", "B");

    SelectChild(editor, {150, 150});
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{"A"});

    Drag(editor, {150, 150}, {200, 180});

    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(150, epsilon));
    REQUIRE_THAT(editor.BoundsOf("A").y, Catch::Matchers::WithinAbs(130, epsilon));
    REQUIRE_THAT(editor.BoundsOf("B").x, Catch::Matchers::WithinAbs(300, epsilon));
    REQUIRE_THAT(editor.BoundsOf("B").y, Catch::Matchers::WithinAbs(100, epsilon));
    REQUIRE_THAT(editor.BoundsOf(groupId).x, Catch::Matchers::WithinAbs(150, epsilon));
    REQUIRE_THAT(editor.BoundsOf(groupId).width, Catch::Matchers::WithinAbs(250, epsilon));

    REQUIRE(editor.document.FindShapeById(groupId)->AsGroup()->GetChildCount() == 2);
    REQUIRE(editor.ChildIds(groupId) == std::vector<std::string>{"A", "B"});

    editor.controller.Undo();
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(100, epsilon));
    REQUIRE_THAT(editor.BoundsOf("A").y, Catch::Matchers::WithinAbs(100, epsilon));
    REQUIRE_THAT(editor.BoundsOf(groupId).width, Catch::Matchers::WithinAbs(300, epsilon));

    editor.controller.Redo();
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(150, epsilon));
}

TEST_CASE("ребёнок выбирается напрямую на любой глубине вложенности") {
    Editor editor;
    const auto ids = MakeNested(editor);

    Click(editor, {700, 500});
    Click(editor, {130, 130});
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{ids.outer});

    Click(editor, {130, 130});
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{"A"});

    Drag(editor, {130, 130}, {160, 150});
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(130, epsilon));
    REQUIRE_THAT(editor.BoundsOf("A").y, Catch::Matchers::WithinAbs(120, epsilon));
    REQUIRE_THAT(editor.BoundsOf("B").x, Catch::Matchers::WithinAbs(300, epsilon));
    REQUIRE_THAT(editor.BoundsOf("C").x, Catch::Matchers::WithinAbs(500, epsilon));

    REQUIRE(editor.document.FindShapeById(ids.outer)->AsGroup()->GetChildCount() == 2);
    REQUIRE(editor.document.FindShapeById(ids.inner)->AsGroup()->GetChildCount() == 2);

    editor.controller.Undo();
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(100, epsilon));
}

TEST_CASE("множество детей на разных уровнях двигаются и масштабируются вместе") {
    Editor editor;
    const auto ids = MakeNested(editor);

    Click(editor, {130, 130});
    Click(editor, {530, 130}, true);
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{"A", "C"});

    Drag(editor, {130, 130}, {170, 150});
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(140, epsilon));
    REQUIRE_THAT(editor.BoundsOf("C").x, Catch::Matchers::WithinAbs(540, epsilon));
    REQUIRE_THAT(editor.BoundsOf("B").x, Catch::Matchers::WithinAbs(300, epsilon));
    REQUIRE(editor.document.FindShapeById(ids.outer)->AsGroup()->GetChildCount() == 2);
    REQUIRE(editor.document.FindShapeById(ids.inner)->AsGroup()->GetChildCount() == 2);

    editor.controller.Undo();
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(100, epsilon));
    REQUIRE_THAT(editor.BoundsOf("C").x, Catch::Matchers::WithinAbs(500, epsilon));

    const auto handle = editor::SelectionFrame::GetHandleCenter(
        editor.BoundsOf("A"), editor::ResizeHandle::BottomRight);
    Drag(editor, handle, {handle.x + 60, handle.y + 60});

    REQUIRE_THAT(editor.BoundsOf("A").width, Catch::Matchers::WithinAbs(120, epsilon));
    REQUIRE_THAT(editor.BoundsOf("A").height, Catch::Matchers::WithinAbs(120, epsilon));
    REQUIRE_THAT(editor.BoundsOf("C").width, Catch::Matchers::WithinAbs(120, epsilon));
    REQUIRE_THAT(editor.BoundsOf("C").x, Catch::Matchers::WithinAbs(900, epsilon));

    editor.controller.Undo();
    REQUIRE_THAT(editor.BoundsOf("A").width, Catch::Matchers::WithinAbs(60, epsilon));
    REQUIRE_THAT(editor.BoundsOf("C").width, Catch::Matchers::WithinAbs(60, epsilon));
}

TEST_CASE("удаление вложенных фигур сворачивает группы и восстанавливается одним Undo") {
    Editor editor;
    const auto ids = MakeDeletionExample(editor);

    const auto* outerGroup = editor.Find(ids.outer);
    const auto* groupF = editor.Find(ids.innerF);
    const auto* shapeD = editor.Find("D");
    const auto* shapeE = editor.Find("E");
    const auto* shapeG = editor.Find("G");
    const auto* shapeH = editor.Find("H");
    REQUIRE(outerGroup != nullptr);
    REQUIRE(groupF != nullptr);

    Click(editor, {225, 25});
    Click(editor, {325, 25}, true);
    Click(editor, {425, 25}, true);
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{"D", "E", "G"});

    editor.controller.OnCommand(editor::UiCommand::DeleteShape);

    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "B", "H"});
    REQUIRE(editor.Find(ids.outer) == nullptr);
    REQUIRE(editor.Find(ids.innerF) == nullptr);
    REQUIRE(editor.Find("D") == nullptr);
    REQUIRE(editor.Find("E") == nullptr);
    REQUIRE(editor.Find("G") == nullptr);
    REQUIRE(editor.Find("H") == shapeH);
    REQUIRE(editor.controller.GetSelectedIds().empty());
    REQUIRE_FALSE(editor.controller.GetSelectionBounds().has_value());

    editor.controller.Undo();

    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "B", ids.outer});
    REQUIRE(editor.Find(ids.outer) == outerGroup);
    REQUIRE(editor.Find(ids.innerF) == groupF);
    REQUIRE(editor.Find("D") == shapeD);
    REQUIRE(editor.Find("E") == shapeE);
    REQUIRE(editor.Find("G") == shapeG);
    REQUIRE(editor.Find("H") == shapeH);
    REQUIRE(editor.ChildIds(ids.outer) == std::vector<std::string>{"D", "E", ids.innerF});
    REQUIRE(editor.ChildIds(ids.innerF) == std::vector<std::string>{"G", "H"});
    REQUIRE(editor.controller.GetSelectedIds().empty());

    editor.controller.Redo();

    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "B", "H"});
    REQUIRE(editor.Find("H") == shapeH);
    REQUIRE(editor.Find(ids.outer) == nullptr);
    REQUIRE(editor.controller.GetSelectedIds().empty());

    editor.controller.Undo();
    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "B", ids.outer});
    REQUIRE(editor.Find(ids.outer) == outerGroup);
    REQUIRE(editor.Find(ids.innerF) == groupF);
    REQUIRE(editor.Find("H") == shapeH);
    REQUIRE(editor.ChildIds(ids.outer) == std::vector<std::string>{"D", "E", ids.innerF});
}

TEST_CASE("удаление единственного ребёнка упраздняет группу, Undo возвращает её") {
    Editor editor;
    editor.Add("A", "rectangle", {100, 100, 60, 60});
    editor.Add("B", "rectangle", {300, 100, 60, 60});
    const auto groupId = MakeGroup(editor, "A", "B");

    const auto* groupPointer = editor.Find(groupId);
    const auto* shapeB = editor.Find("B");

    SelectChild(editor, {130, 130});
    editor.controller.OnCommand(editor::UiCommand::DeleteShape);

    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"B"});
    REQUIRE(editor.Find(groupId) == nullptr);
    REQUIRE(editor.Find("B") == shapeB);

    editor.controller.Undo();
    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{groupId});
    REQUIRE(editor.Find(groupId) == groupPointer);
    REQUIRE(editor.ChildIds(groupId) == std::vector<std::string>{"A", "B"});
    REQUIRE(editor.Find("B") == shapeB);

    editor.controller.Redo();
    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"B"});
    REQUIRE(editor.Find("B") == shapeB);
}

TEST_CASE("вращение фигуры вокруг центра, одна запись истории, Undo и Redo") {
    Editor editor;
    editor.Add("A", "rectangle", {200, 200, 200, 100});
    Click(editor, {300, 250});

    RotateSelectionBy(editor, 90);

    REQUIRE(Near(editor.AngleOf("A"), 90));
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(250, epsilon));
    REQUIRE_THAT(editor.BoundsOf("A").y, Catch::Matchers::WithinAbs(150, epsilon));
    REQUIRE_THAT(editor.BoundsOf("A").width, Catch::Matchers::WithinAbs(100, epsilon));
    REQUIRE_THAT(editor.BoundsOf("A").height, Catch::Matchers::WithinAbs(200, epsilon));

    REQUIRE(editor.controller.CanUndo());
    editor.controller.Undo();
    REQUIRE(Near(editor.AngleOf("A"), 0));
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(200, epsilon));
    REQUIRE_THAT(editor.BoundsOf("A").width, Catch::Matchers::WithinAbs(200, epsilon));
    REQUIRE_FALSE(editor.controller.CanUndo());

    editor.controller.Redo();
    REQUIRE(Near(editor.AngleOf("A"), 90));
    REQUIRE_THAT(editor.BoundsOf("A").width, Catch::Matchers::WithinAbs(100, epsilon));
}

TEST_CASE("предпросмотр поворота и отмена возвращают исходное состояние") {
    Editor editor;
    editor.Add("A", "rectangle", {200, 200, 200, 100});
    Click(editor, {300, 250});

    const auto selection = editor.controller.GetSelectionBounds();
    REQUIRE(selection.has_value());

    const auto pivot = selection->Center();
    const auto start = editor::SelectionFrame::GetRotationHandleCenter(*selection);
    const double radius = std::hypot(start.x - pivot.x, start.y - pivot.y);
    const double startAngle = std::atan2(start.y - pivot.y, start.x - pivot.x);
    const double endAngle = startAngle + std::numbers::pi / 4.0;
    const gfx::Point end{pivot.x + radius * std::cos(endAngle),
                         pivot.y + radius * std::sin(endAngle)};

    editor.controller.OnPointerPressed(start);
    editor.controller.OnPointerMoved(end, true);

    REQUIRE(Near(editor.AngleOf("A"), 45));
    REQUIRE_FALSE(editor.controller.CanUndo());

    editor.controller.OnCancel();

    REQUIRE(Near(editor.AngleOf("A"), 0));
    REQUIRE_THAT(editor.BoundsOf("A").x, Catch::Matchers::WithinAbs(200, epsilon));
    REQUIRE_THAT(editor.BoundsOf("A").y, Catch::Matchers::WithinAbs(200, epsilon));
    REQUIRE_FALSE(editor.controller.CanUndo());
}
