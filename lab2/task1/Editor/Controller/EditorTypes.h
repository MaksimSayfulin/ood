#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "../../Graphics/Geometry/Rect.h"

namespace editor {
    enum class Tool { Select, Rectangle, Ellipse, Triangle };

    enum class UiCommand {
        Select,
        DrawRectangle,
        DrawEllipse,
        DrawTriangle,
        DeleteShape,
        Group,
        Ungroup,
        NewDocument,
        OpenDocument,
        SaveDocument,
        ColorRed,
        ColorGreen,
        ColorBlue,
        ColorBlack,
        ColorWhite
    };

    enum class ResizeHandle {
        None,
        TopLeft,
        Top,
        TopRight,
        Right,
        BottomRight,
        Bottom,
        BottomLeft,
        Left
    };

    enum class FilePromptMode {
        Open,
        Save
    };

    struct FilePromptView {
        std::string title;
        std::u32string path;
    };

    struct ShapeListRow {
        std::string id;
        std::string parentId;
        std::size_t depth = 0;
        bool group = false;
    };

    inline constexpr double minShapeSize = 12.0;

    inline constexpr gfx::Size defaultShapeSize{140.0, 90.0};

    [[nodiscard]] constexpr std::string_view DefaultColorFor(Tool tool) {
        switch (tool) {
        case Tool::Rectangle: return "#4363D8";
        case Tool::Ellipse: return "#E6194B";
        case Tool::Triangle: return "#3CB44B";
        case Tool::Select: break;
        }
        return "#FFFFFF";
    }

    [[nodiscard]] constexpr std::string_view ToShapeType(Tool tool) {
        switch (tool) {
        case Tool::Rectangle: return "rectangle";
        case Tool::Ellipse: return "ellipse";
        case Tool::Triangle: return "triangle";
        case Tool::Select: break;
        }
        return "";
    }
}