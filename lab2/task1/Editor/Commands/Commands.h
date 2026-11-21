#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../../Graphics/Color/Color.h"
#include "../../Graphics/Geometry/Rect.h"
#include "../../Picture/model/Picture.h"
#include "../../Shape/model/GroupShape/GroupShape.h"
#include "ICommand.h"

namespace editor {
    struct ShapeState {
        std::string id;
        gfx::Rect localBounds;
        double angle = 0.0;
        bool group = false;

        bool operator==(const ShapeState&) const = default;
    };

    [[nodiscard]] std::vector<ShapeState> CaptureShapeStates(
        const shapes::Picture& document, const std::vector<std::string>& rootIds);
    void ApplyShapeStates(shapes::Picture& document, const std::vector<ShapeState>& states);

    class AddShapeCommand : public ICommand {
    public:
        AddShapeCommand(shapes::Picture& document, std::string_view type, gfx::Rect bounds, gfx::Color color);

        void Execute() override;
        void Unexecute() override;

        [[nodiscard]] const std::string& GetShapeId() const;

    private:
        shapes::Picture& m_document;
        std::string m_type;
        gfx::Rect m_bounds;
        gfx::Color m_color;
        std::string m_id;
        bool m_added = false;
    };

    class DeleteShapesCommand : public ICommand {
    public:
        DeleteShapesCommand(shapes::Picture& document, std::vector<std::string> ids);

        void Execute() override;
        void Unexecute() override;

    private:
        struct RemovedNode {
            std::optional<std::string> parentGroupId;
            std::size_t index = 0;
            std::unique_ptr<shapes::IShape> shape;
        };

        struct CollapsedGroup {
            std::optional<std::string> parentGroupId;
            std::size_t index = 0;
            std::unique_ptr<shapes::GroupShape> group;
            std::optional<std::string> childId;
        };

        bool DeleteFromTopLevel(const std::unordered_set<std::string>& ids);
        bool DeleteFromGroup(shapes::GroupShape& group, const std::unordered_set<std::string>& ids);
        void InsertIntoParent(const std::optional<std::string>& parentGroupId, std::size_t index,
                              std::unique_ptr<shapes::IShape> shape);
        [[nodiscard]] std::unique_ptr<shapes::IShape> TakeFromParent(
            const std::optional<std::string>& parentGroupId, const std::string& id) const;

        shapes::Picture& m_document;
        std::vector<std::string> m_ids;
        std::vector<RemovedNode> m_removed;
        std::vector<CollapsedGroup> m_collapsed;
        bool m_executed = false;
    };

    class GroupShapesCommand : public ICommand {
    public:
        GroupShapesCommand(shapes::Picture& document, std::vector<std::string> ids);

        void Execute() override;
        void Unexecute() override;

        [[nodiscard]] const std::string& GetGroupId() const;

    private:
        shapes::Picture& m_document;
        std::vector<std::string> m_memberIds;
        std::vector<std::size_t> m_memberIndices;
        std::string m_groupId;
        std::unique_ptr<shapes::GroupShape> m_emptyGroup;
        bool m_executed = false;
    };

    class UngroupShapeCommand : public ICommand {
    public:
        UngroupShapeCommand(shapes::Picture& document, std::string groupId);

        void Execute() override;
        void Unexecute() override;

        [[nodiscard]] const std::vector<std::string>& GetChildIds() const;

    private:
        shapes::Picture& m_document;
        std::string m_groupId;
        std::size_t m_groupIndex = 0;
        std::vector<std::string> m_childIds;
        std::unique_ptr<shapes::GroupShape> m_emptyGroup;
        bool m_executed = false;
    };

    class MoveShapesCommand : public ICommand {
    public:
        MoveShapesCommand(shapes::Picture& document, std::vector<std::string> ids,
                          std::vector<gfx::Rect> startBounds, std::vector<gfx::Rect> bounds);

        void Execute() override;
        void Unexecute() override;

    private:
        shapes::Picture& m_document;
        std::vector<std::string> m_ids;
        std::vector<gfx::Rect> m_startBounds;
        std::vector<gfx::Rect> m_bounds;
    };

    class ResizeShapesCommand : public ICommand {
    public:
        ResizeShapesCommand(shapes::Picture& document, std::vector<std::string> ids,
                            std::vector<gfx::Rect> startBounds, std::vector<gfx::Rect> bounds);

        void Execute() override;
        void Unexecute() override;

    private:
        shapes::Picture& m_document;
        std::vector<std::string> m_ids;
        std::vector<gfx::Rect> m_startBounds;
        std::vector<gfx::Rect> m_bounds;
    };

    class RotateShapesCommand : public ICommand {
    public:
        RotateShapesCommand(shapes::Picture& document,
                            std::vector<ShapeState> before,
                            std::vector<ShapeState> after);

        void Execute() override;
        void Unexecute() override;

    private:
        shapes::Picture& m_document;
        std::vector<ShapeState> m_before;
        std::vector<ShapeState> m_after;
    };

    class ChangeColorCommand : public ICommand {
    public:
        ChangeColorCommand(shapes::Picture& document, std::vector<std::string> ids, gfx::Color newColor);

        void Execute() override;
        void Unexecute() override;

    private:
        void CaptureColors(const shapes::IShape& shape);
        void RestoreColors(shapes::IShape& shape);

        shapes::Picture& m_document;
        std::vector<std::string> m_ids;
        std::unordered_map<std::string, gfx::Color> m_oldColors;
        gfx::Color m_newColor;
        bool m_executed = false;
    };

    class ReorderShapesCommand : public ICommand {
    public:
        ReorderShapesCommand(shapes::Picture& document, std::string id, std::size_t fromIndex, std::size_t toIndex);

        void Execute() override;
        void Unexecute() override;

    private:
        shapes::Picture& m_document;
        std::string m_id;
        std::size_t m_fromIndex;
        std::size_t m_toIndex;
    };
}
