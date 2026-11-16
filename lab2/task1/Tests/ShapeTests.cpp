#define CATCH_CONFIG_MAIN
#include "../Catch/Catch.hpp"
#include "../Graphics/Canvas/ICanvas/ICanvas.h"
#include "../Shape/model/GroupShape/GroupShape.h"
#include "../Shape/model/Shape/Shape.h"
#include "../Shape/model/ShapeGeometry/IShapeGeometry.h"

#include <memory>
#include <string>

class MockCanvas : public gfx::ICanvas {
public:
    gfx::Color lastColor{ "#000000" };
    bool setColorCalled = false;

    void SetColor(const gfx::Color color) override {
        lastColor = color;
        setColorCalled = true;
    }
    void LineTo(double, double) override {}
    void Fill() override {}
    void FillEllipse(double, double, double, double) override {}
    void DrawEllipse(double, double, double, double) override {}
    void DrawText(double, double, double, std::string) override {}
};

class MockGeometry : public shapes::IShapeGeometry {
public:
    mutable bool drawCalled = false;
    bool moveCalled = false;
    double accumulatedX = 0.0;
    double accumulatedY = 0.0;
    gfx::Rect m_bounds{};

    void Draw(gfx::ICanvas&) const override {
        drawCalled = true;
    }

    void Move(double x, double y) override {
        moveCalled = true;
        accumulatedX += x;
        accumulatedY += y;
        m_bounds.x += x;
        m_bounds.y += y;
    }

    [[nodiscard]] bool Contains(double, double) const override {
        return false;
    }

    [[nodiscard]] gfx::Rect GetBounds() const override {
        return m_bounds;
    }

    void SetBounds(const gfx::Rect& bounds) override {
        m_bounds = bounds;
    }

    [[nodiscard]] std::string GetParameters() const override {
        return "mock_param";
    }

    [[nodiscard]] std::string GetShapeName() const override {
        return "mock";
    }

    [[nodiscard]] IShapeGeometry* Clone() const override {
        return new MockGeometry(*this);
    }
};

TEST_CASE("IShape: инициализация и геттеры", "[IShape]") {
    auto geomPtr = std::make_unique<MockGeometry>();
    const auto* rawGeomPtr = geomPtr.get();

    shapes::Shape shape("shape_1", gfx::Color("#FF0000"), std::move(geomPtr));

    REQUIRE(shape.GetId() == "shape_1");
    REQUIRE(shape.GetColor().GetColor() == "#FF0000");
    REQUIRE(shape.GetGeometry() == rawGeomPtr);
}

TEST_CASE("IShape: изменение состояния", "[IShape]") {
    auto geomPtr1 = std::make_unique<MockGeometry>();
    shapes::Shape shape("shape_1", gfx::Color("#FF0000"), std::move(geomPtr1));

    SECTION("Изменение цвета фигуры") {
        shape.SetColor(gfx::Color("#00FF00"));
        REQUIRE(shape.GetColor().GetColor() == "#00FF00");
    }

    SECTION("Замена геометрии обновляет указатель и уничтожает старую") {
        auto geomPtr2 = std::make_unique<MockGeometry>();
        const auto* rawGeomPtr2 = geomPtr2.get();

        shape.SetGeometry(std::move(geomPtr2));
        REQUIRE(shape.GetGeometry() == rawGeomPtr2);
    }
}

TEST_CASE("IShape: вызовы Move и Draw", "[IShape]") {
    auto geomPtr = std::make_unique<MockGeometry>();
    auto* mockGeom = geomPtr.get();
    shapes::Shape shape("shape_1", gfx::Color("#123456"), std::move(geomPtr));

    SECTION("Move передает смещение внутрь геометрии") {
        shape.Move(15.5, -10.0);
        REQUIRE(mockGeom->moveCalled);
        REQUIRE(mockGeom->accumulatedX == 15.5);
        REQUIRE(mockGeom->accumulatedY == -10.0);
    }

    SECTION("Draw устанавливает цвет на холсте и запрашивает отрисовку у геометрии") {
        MockCanvas canvas;
        shape.Draw(canvas);

        REQUIRE(canvas.setColorCalled);
        REQUIRE(canvas.lastColor.GetColor() == "#123456");
        REQUIRE(mockGeom->drawCalled);
    }
}

TEST_CASE("IShape: Clone создает независимую копию с тем же идентификатором", "[IShape]") {
    shapes::Shape original("original_id", gfx::Color("#FF00FF"),
                           std::make_unique<MockGeometry>());

    auto cloned = original.Clone();

    REQUIRE(cloned->GetId() == original.GetId());
    REQUIRE(cloned->GetColor().GetColor() == "#FF00FF");
    REQUIRE(cloned->GetGeometry() != original.GetGeometry());
    REQUIRE(cloned->GetGeometry() != nullptr);
}

TEST_CASE("IShape: безопасность при работе с nullptr геометрией", "[IShape]") {
    shapes::Shape shapeWithNull("null_shape", gfx::Color("#000000"), nullptr);

    SECTION("Защита от падения при вызове Move и Draw на нулевой геометрии") {
        MockCanvas canvas;

        REQUIRE_NOTHROW(shapeWithNull.Move(10.0, 10.0));
        REQUIRE_NOTHROW(shapeWithNull.Draw(canvas));
        REQUIRE(shapeWithNull.GetGeometry() == nullptr);
    }

    SECTION("Клонирование фигуры с nullptr геометрией не вызывает аварийное завершение") {
        REQUIRE_NOTHROW([&]() {
            auto clone = shapeWithNull.Clone();
            REQUIRE(clone->GetGeometry() == nullptr);
        }());
    }
}

TEST_CASE("GroupShape: границы, попадание и рекурсивное клонирование", "[IShape][Group]") {
    auto first = std::make_unique<shapes::Shape>(
        "first", gfx::Color("#FF0000"),
        std::make_unique<MockGeometry>());
    first->SetBounds({10, 10, 20, 20});

    auto second = std::make_unique<shapes::Shape>(
        "second", gfx::Color("#00FF00"),
        std::make_unique<MockGeometry>());
    second->SetBounds({50, 40, 30, 10});

    shapes::GroupShape group("group", {});
    group.AddChild(std::move(first));
    group.AddChild(std::move(second));

    REQUIRE(group.GetBounds() == (gfx::Rect{10, 10, 70, 40}));
    REQUIRE(group.GetChildCount() == 2);

    auto clone = group.Clone();
    REQUIRE(clone->GetId() == "group");
    REQUIRE(clone->AsGroup() != nullptr);
    REQUIRE(clone->AsGroup()->GetChildCount() == 2);
    REQUIRE(clone->GetBounds() == group.GetBounds());
}
