#pragma once

#include <memory>

#include "../IShape/IShape.h"
#include "../ShapeGeometry/IShapeGeometry.h"

namespace shapes {
    class Shape : public IShape {
    public:
        Shape(std::string id, gfx::Color color, std::unique_ptr<IShapeGeometry> geometry);

        [[nodiscard]] std::unique_ptr<IShape> Clone() const override;

        [[nodiscard]] const IShapeGeometry* GetGeometry() const override;
        void SetGeometry(std::unique_ptr<IShapeGeometry> geometry) override;
        [[nodiscard]] std::string GetShapeName() const override;

        [[nodiscard]] gfx::Rect GetBounds() const override;
        void SetBounds(const gfx::Rect& bounds) override;
        [[nodiscard]] gfx::Rect GetLocalBounds() const override;
        void SetLocalBounds(const gfx::Rect& bounds) override;
        void Move(double x, double y) override;
        [[nodiscard]] bool Contains(double x, double y) const override;

        void Accept(IShapeVisitor& visitor) const override;

    private:
        std::unique_ptr<IShapeGeometry> m_geometry;
    };
}
