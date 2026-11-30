#pragma once

#include <string>
#include <vector>

#include "../IShape/IShape.h"

namespace shapes {
    class GroupShape : public IShape {
    public:
        explicit GroupShape(std::string id,
                            std::vector<std::unique_ptr<IShape>> children = {},
                            gfx::Color color = gfx::Color{std::string{"#FFFFFF"}});

        [[nodiscard]] std::unique_ptr<IShape> Clone() const override;
        [[nodiscard]] std::string GetShapeName() const override;

        [[nodiscard]] gfx::Rect GetBounds() const override;
        void SetBounds(const gfx::Rect& bounds) override;
        void Move(double x, double y) override;
        [[nodiscard]] bool Contains(double x, double y) const override;
        void SetColor(const gfx::Color& color) override;

        [[nodiscard]] bool HasRotation() const override;
        void RotateAround(const gfx::Point& pivot, double degrees) override;

        [[nodiscard]] GroupShape* AsGroup() override;
        [[nodiscard]] const GroupShape* AsGroup() const override;

        void Accept(IShapeVisitor& visitor) const override;

        [[nodiscard]] const std::vector<std::unique_ptr<IShape>>& GetChildren() const;
        [[nodiscard]] std::vector<std::unique_ptr<IShape>>& GetChildren();
        [[nodiscard]] std::size_t GetChildCount() const;
        [[nodiscard]] IShape* FindChild(const std::string& id);
        [[nodiscard]] const IShape* FindChild(const std::string& id) const;

        void AddChild(std::unique_ptr<IShape> child);
        void InsertChild(std::size_t index, std::unique_ptr<IShape> child);
        [[nodiscard]] bool MoveChildToIndex(const std::string& id, std::size_t index);
        [[nodiscard]] std::unique_ptr<IShape> TakeChild(const std::string& id);
        [[nodiscard]] std::vector<std::unique_ptr<IShape>> TakeChildren();

    private:
        std::vector<std::unique_ptr<IShape>> m_children;
    };
}
