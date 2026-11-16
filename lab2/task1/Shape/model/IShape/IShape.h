#pragma once
#include <memory>
#include <string>
#include <boost/signals2/signal.hpp>
#include "../ShapeGeometry/IShapeGeometry.h"

namespace shapes {
    class IShapeVisitor;
    class Shape;
    class GroupShape;

    class IShape {
    public:
        IShape(std::string id, gfx::Color color);
        virtual ~IShape() = default;

        IShape(const IShape&) = delete;
        IShape& operator=(const IShape&) = delete;
        IShape(IShape&&) noexcept = default;
        IShape& operator=(IShape&&) noexcept = default;

        [[nodiscard]] virtual std::unique_ptr<IShape> Clone() const = 0;

        [[nodiscard]] std::string GetId() const;
        [[nodiscard]] gfx::Color GetColor() const;
        [[nodiscard]] virtual const IShapeGeometry* GetGeometry() const;
        virtual void SetGeometry(std::unique_ptr<IShapeGeometry> geometry);
        [[nodiscard]] virtual std::string GetShapeName() const = 0;

        virtual void SetColor(const gfx::Color& color);

        [[nodiscard]] virtual gfx::Rect GetBounds() const = 0;
        virtual void SetBounds(const gfx::Rect& bounds) = 0;
        virtual void Move(double x, double y) = 0;
        [[nodiscard]] virtual bool Contains(double x, double y) const = 0;

        [[nodiscard]] virtual gfx::Rect GetLocalBounds() const;
        virtual void SetLocalBounds(const gfx::Rect& bounds);

        [[nodiscard]] double GetAngle() const;
        virtual void SetAngle(double degrees);
        [[nodiscard]] virtual bool HasRotation() const;

        virtual void RotateAround(const gfx::Point& pivot, double degrees);

        [[nodiscard]] virtual GroupShape* AsGroup();
        [[nodiscard]] virtual const GroupShape* AsGroup() const;

        void Draw(gfx::ICanvas& canvas) const;
        virtual void Accept(IShapeVisitor& visitor) const = 0;

        boost::signals2::signal<void(const IShape&, double, double)>& OnMove();
        boost::signals2::signal<void(const IShape&, const gfx::Color&)>& OnColorChanged();
        boost::signals2::signal<void(const IShape&, const IShapeGeometry&)>& OnGeometryChanged();

    protected:
        void NotifyMoved(double dx, double dy);
        void NotifyGeometryChanged(const IShapeGeometry& geometry);

    private:
        std::string m_id;
        gfx::Color m_color;
        double m_angle = 0.0;

        boost::signals2::signal<void(const IShape&, double, double)> m_moveEvent;
        boost::signals2::signal<void(const IShape&, const gfx::Color&)> m_colorChangedEvent;
        boost::signals2::signal<void(const IShape&, const IShapeGeometry&)> m_geometryChangedEvent;
    };

    class IShapeVisitor {
    public:
        virtual ~IShapeVisitor() = default;

        virtual void Visit(const Shape& shape) = 0;
        virtual void Visit(const GroupShape& group) = 0;
    };

    class ShapeDrawingVisitor : public IShapeVisitor {
    public:
        explicit ShapeDrawingVisitor(gfx::ICanvas& canvas) : m_canvas(canvas) {}

        void Visit(const Shape& shape) override;
        void Visit(const GroupShape& group) override;

    private:
        gfx::ICanvas& m_canvas;
    };
}
