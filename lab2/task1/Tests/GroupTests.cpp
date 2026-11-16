#include <cmath>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "../Catch/Catch.hpp"
#include "../Editor/Controller/EditorController.h"
#include "../Editor/Geometry/SelectionFrame.h"
#include "../Graphics/Canvas/CanvasSVG/CanvasSvg.h"
#include "../Shape/model/GroupShape/GroupShape.h"
#include "../Shape/model/Shape/Shape.h"
#include "../Shape/model/ShapeFactory.h"

namespace {
    constexpr gfx::Size canvas{1600, 1000};

    class RectNearMatcher : public Catch::MatcherBase<gfx::Rect> {
    public:
        explicit RectNearMatcher(const gfx::Rect& expected) : m_expected(expected) {}

        bool match(const gfx::Rect& actual) const override {
            constexpr double epsilon = 1e-6;
            return std::abs(actual.x - m_expected.x) <= epsilon
                && std::abs(actual.y - m_expected.y) <= epsilon
                && std::abs(actual.width - m_expected.width) <= epsilon
                && std::abs(actual.height - m_expected.height) <= epsilon;
        }

        std::string describe() const override {
            std::ostringstream out;
            out << "is within 1e-6 of {" << m_expected.x << ", " << m_expected.y
                << ", " << m_expected.width << ", " << m_expected.height << "}";
            return out.str();
        }

    private:
        gfx::Rect m_expected;
    };

    RectNearMatcher RectNear(const gfx::Rect& expected) {
        return RectNearMatcher(expected);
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
    };

    void Click(Editor& editor, const gfx::Point& point, const bool toggle = false) {
        editor.controller.OnPointerPressed(point, toggle);
        editor.controller.OnPointerReleased(point);
    }

    void GroupSelection(Editor& editor) {
        editor.controller.OnCommand(editor::UiCommand::Group);
    }

    void UngroupSelection(Editor& editor) {
        editor.controller.OnCommand(editor::UiCommand::Ungroup);
    }

    void Drag(Editor& editor, const gfx::Point& from, const gfx::Point& to) {
        editor.controller.OnPointerPressed(from);
        editor.controller.OnPointerMoved(to, true);
        editor.controller.OnPointerReleased(to);
    }

    std::string MakeBasicDocument(Editor& editor) {
        editor.Add("A", "rectangle", {0, 0, 60, 60});
        editor.Add("B", "rectangle", {100, 20, 80, 60});
        editor.Add("C", "ellipse", {220, 0, 60, 60});
        editor.Add("D", "triangle", {320, 20, 80, 60});
        editor.Add("E", "rectangle", {440, 0, 60, 60});

        Click(editor, {140, 50});
        Click(editor, {360, 50}, true);
        GroupSelection(editor);
        return *editor.controller.GetSelectedId();
    }
}

TEST_CASE("две несоседние фигуры становятся одним верхним объектом") {
    Editor editor;
    const auto groupId = MakeBasicDocument(editor);

    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "C", "E", groupId});
    REQUIRE(editor.ChildIds(groupId) == std::vector<std::string>{"B", "D"});
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{groupId});
    REQUIRE_THAT(editor.BoundsOf(groupId), RectNear(gfx::Rect{100, 20, 300, 60}));
}

TEST_CASE("Undo восстанавливает исходные позиции, Redo снова собирает группу") {
    Editor editor;
    const auto groupId = MakeBasicDocument(editor);

    editor.controller.Undo();
    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "B", "C", "D", "E"});
    REQUIRE_THAT(editor.BoundsOf("B"), RectNear(gfx::Rect{100, 20, 80, 60}));
    REQUIRE_THAT(editor.BoundsOf("D"), RectNear(gfx::Rect{320, 20, 80, 60}));

    editor.controller.Redo();
    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "C", "E", groupId});
    REQUIRE(editor.ChildIds(groupId) == std::vector<std::string>{"B", "D"});
}

TEST_CASE("меньше двух фигур не создаёт команду истории") {
    Editor editor;
    editor.Add("A", "rectangle", {100, 100, 100, 100});

    Click(editor, {150, 150});
    GroupSelection(editor);

    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A"});
    REQUIRE_FALSE(editor.controller.CanUndo());

    Click(editor, {700, 500});
    GroupSelection(editor);

    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A"});
    REQUIRE_FALSE(editor.controller.CanUndo());
}

TEST_CASE("щелчок по ребёнку выделяет группу, перемещение двигает всех детей") {
    Editor editor;
    const auto groupId = MakeBasicDocument(editor);

    Click(editor, {600, 500});
    REQUIRE(editor.controller.GetSelectedIds().empty());

    Click(editor, {140, 50});
    REQUIRE(editor.controller.GetSelectedIds() == std::vector<std::string>{groupId});

    Drag(editor, {140, 50}, {170, 90});
    REQUIRE_THAT(editor.BoundsOf("B"), RectNear(gfx::Rect{130, 60, 80, 60}));
    REQUIRE_THAT(editor.BoundsOf("D"), RectNear(gfx::Rect{350, 60, 80, 60}));
    REQUIRE_THAT(editor.BoundsOf(groupId), RectNear(gfx::Rect{130, 60, 300, 60}));

    editor.controller.Undo();
    REQUIRE_THAT(editor.BoundsOf("B"), RectNear(gfx::Rect{100, 20, 80, 60}));
    REQUIRE_THAT(editor.BoundsOf("D"), RectNear(gfx::Rect{320, 20, 80, 60}));
    REQUIRE(editor.document.ContainsShape(groupId));

    editor.controller.Undo();
    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "B", "C", "D", "E"});
}

TEST_CASE("Resize масштабирует детей разных типов и меняет расстояния между ними") {
    Editor editor;
    editor.Add("прямоугольник", "rectangle", {100, 100, 100, 100});
    editor.Add("эллипс", "ellipse", {300, 200, 100, 100});
    editor.Add("треугольник", "triangle", {500, 100, 100, 100});

    Click(editor, {150, 150});
    Click(editor, {350, 250}, true);
    Click(editor, {550, 150}, true);
    GroupSelection(editor);

    const auto groupId = *editor.controller.GetSelectedId();
    REQUIRE_THAT(editor.BoundsOf(groupId), RectNear(gfx::Rect{100, 100, 500, 200}));

    const auto handle = editor::SelectionFrame::GetHandleCenter(
        editor.BoundsOf(groupId), editor::ResizeHandle::BottomRight);
    Drag(editor, handle, {handle.x + 500, handle.y + 200});

    REQUIRE_THAT(editor.BoundsOf(groupId), RectNear(gfx::Rect{100, 100, 1000, 400}));
    REQUIRE_THAT(editor.BoundsOf("прямоугольник"), RectNear(gfx::Rect{100, 100, 200, 200}));
    REQUIRE_THAT(editor.BoundsOf("эллипс"), RectNear(gfx::Rect{500, 300, 200, 200}));
    REQUIRE_THAT(editor.BoundsOf("треугольник"), RectNear(gfx::Rect{900, 100, 200, 200}));
    REQUIRE(editor.BoundsOf("эллипс").x - editor.BoundsOf("прямоугольник").x == 400);

    editor.controller.Undo();
    REQUIRE_THAT(editor.BoundsOf("прямоугольник"), RectNear(gfx::Rect{100, 100, 100, 100}));
    REQUIRE_THAT(editor.BoundsOf("эллипс"), RectNear(gfx::Rect{300, 200, 100, 100}));
    REQUIRE_THAT(editor.BoundsOf("треугольник"), RectNear(gfx::Rect{500, 100, 100, 100}));

    editor.controller.Redo();
    REQUIRE_THAT(editor.BoundsOf(groupId), RectNear(gfx::Rect{100, 100, 1000, 400}));
}

TEST_CASE("Resize внешней группы согласованно масштабирует вложенную") {
    Editor editor;
    editor.Add("A", "rectangle", {100, 100, 100, 100});
    editor.Add("B", "ellipse", {300, 100, 100, 100});
    editor.Add("C", "triangle", {500, 100, 100, 100});

    Click(editor, {150, 150});
    Click(editor, {350, 150}, true);
    GroupSelection(editor);
    const auto innerId = *editor.controller.GetSelectedId();

    Click(editor, {550, 150}, true);
    GroupSelection(editor);
    const auto outerId = *editor.controller.GetSelectedId();

    REQUIRE(editor.ChildIds(outerId) == std::vector<std::string>{"C", innerId});
    REQUIRE_THAT(editor.BoundsOf(outerId), RectNear(gfx::Rect{100, 100, 500, 100}));

    const auto handle = editor::SelectionFrame::GetHandleCenter(
        editor.BoundsOf(outerId), editor::ResizeHandle::BottomRight);
    Drag(editor, handle, {handle.x + 500, handle.y + 100});

    REQUIRE_THAT(editor.BoundsOf(outerId), RectNear(gfx::Rect{100, 100, 1000, 200}));
    REQUIRE_THAT(editor.BoundsOf(innerId), RectNear(gfx::Rect{100, 100, 600, 200}));
    REQUIRE_THAT(editor.BoundsOf("A"), RectNear(gfx::Rect{100, 100, 200, 200}));
    REQUIRE_THAT(editor.BoundsOf("B"), RectNear(gfx::Rect{500, 100, 200, 200}));
    REQUIRE_THAT(editor.BoundsOf("C"), RectNear(gfx::Rect{900, 100, 200, 200}));

    editor.controller.Undo();
    REQUIRE_THAT(editor.BoundsOf("A"), RectNear(gfx::Rect{100, 100, 100, 100}));
    REQUIRE_THAT(editor.BoundsOf("B"), RectNear(gfx::Rect{300, 100, 100, 100}));
    REQUIRE_THAT(editor.BoundsOf("C"), RectNear(gfx::Rect{500, 100, 100, 100}));
    REQUIRE_THAT(editor.BoundsOf(innerId), RectNear(gfx::Rect{100, 100, 300, 100}));

    editor.controller.Redo();
    REQUIRE_THAT(editor.BoundsOf("A"), RectNear(gfx::Rect{100, 100, 200, 200}));
}

TEST_CASE("одно действие, Undo восстанавливает структуру и Z-order") {
    Editor editor;
    const auto groupId = MakeBasicDocument(editor);

    editor.controller.OnCommand(editor::UiCommand::DeleteShape);
    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "C", "E"});

    editor.controller.Undo();
    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "C", "E", groupId});
    REQUIRE(editor.ChildIds(groupId) == std::vector<std::string>{"B", "D"});

    editor.controller.Redo();
    REQUIRE(editor.TopLevelIds() == std::vector<std::string>{"A", "C", "E"});
}
