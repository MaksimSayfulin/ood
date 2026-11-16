#include "DocumentSerializer.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>

#include "../../Shape/model/GroupShape/GroupShape.h"
#include "../../Shape/model/Shape/Shape.h"
#include "../../Shape/model/ShapeFactory.h"

namespace {
    constexpr std::string_view fileHeader = "shapes";
    constexpr int fileVersion = 3;
    constexpr int firstVersion = 1;
    constexpr int groupedVersion = 2;
    constexpr int rotatedVersion = 3;

    std::string FormatNumber(const double value) {
        return std::format("{:.17g}", value);
    }

    class ShapeSavingVisitor : public shapes::IShapeVisitor {
    public:
        explicit ShapeSavingVisitor(std::ostream& output) : m_output(output) {}

        void Visit(const shapes::Shape& shape) override {
            const auto* geometry = shape.GetGeometry();
            if (geometry == nullptr) {
                throw shapes::DocumentError(
                    std::format("Нельзя сохранить фигуру '{}' без геометрии", shape.GetId()));
            }

            Indent();
            const auto bounds = shape.GetLocalBounds();
            m_output << "shape " << geometry->GetShapeName() << ' ' << shape.GetId() << ' '
                     << FormatNumber(bounds.x) << ' ' << FormatNumber(bounds.y) << ' '
                     << FormatNumber(bounds.width) << ' ' << FormatNumber(bounds.height) << ' '
                     << shape.GetColor().GetColor() << ' ' << FormatNumber(shape.GetAngle()) << '\n';
        }

        void Visit(const shapes::GroupShape& group) override {
            Indent();
            m_output << "group " << group.GetId() << ' ' << FormatNumber(group.GetAngle()) << '\n';

            ++m_indent;
            for (const auto& child : group.GetChildren()) {
                child->Accept(*this);
            }
            --m_indent;

            Indent();
            m_output << "end\n";
        }

    private:
        void Indent() {
            m_output << std::string(static_cast<std::size_t>(m_indent) * 2, ' ');
        }

        std::ostream& m_output;
        int m_indent = 0;
    };

    std::vector<std::string> Split(const std::string& line) {
        std::istringstream stream(line);
        std::vector<std::string> tokens;

        std::string token;
        while (stream >> token) {
            tokens.push_back(token);
        }
        return tokens;
    }

    [[noreturn]] void Fail(int lineNumber, std::string_view reason) {
        throw shapes::DocumentError(std::format("Строка {}: {}", lineNumber, reason));
    }

    double ParseNumber(const std::string& token, int lineNumber, std::string_view name) {
        try {
            std::size_t parsed = 0;
            const double value = std::stod(token, &parsed);
            if (parsed == token.size()) {
                return value;
            }
        } catch (const std::exception&) {
        }

        Fail(lineNumber, std::format("'{}' не является числом ({})", token, name));
    }

    gfx::Color ParseColor(const std::string& token, int lineNumber) {
        const bool valid = token.size() == 7 && token.front() == '#'
            && std::all_of(token.begin() + 1, token.end(),
                           [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; });

        if (!valid) {
            Fail(lineNumber, std::format("'{}' не является цветом вида #RRGGBB", token));
        }
        return gfx::Color{token};
    }

    void AppendShape(std::vector<std::unique_ptr<shapes::IShape>>& roots,
                     const std::vector<shapes::GroupShape*>& groups,
                     std::unique_ptr<shapes::IShape> shape) {
        if (groups.empty()) {
            roots.push_back(std::move(shape));
        } else {
            groups.back()->AddChild(std::move(shape));
        }
    }

    std::unique_ptr<shapes::IShape> ParseShape(const std::vector<std::string>& tokens, int lineNumber,
                                               int version) {
        const std::size_t expectedTokens = version >= rotatedVersion ? 9 : 8;
        if (tokens.size() != expectedTokens) {
            Fail(lineNumber, version >= rotatedVersion
                                 ? "фигура должна задаваться 8 параметрами: тип, id, x, y, ширина, высота, цвет, угол"
                                 : "фигура должна задаваться 7 параметрами: тип, id, x, y, ширина, высота, цвет");
        }

        const auto& type = tokens[1];
        const auto& id = tokens[2];
        if (!shapes::ShapeFactory::IsSupported(type)) {
            Fail(lineNumber, std::format("тип фигуры '{}' не поддерживается", type));
        }

        const gfx::Rect bounds{
            ParseNumber(tokens[3], lineNumber, "x"),
            ParseNumber(tokens[4], lineNumber, "y"),
            ParseNumber(tokens[5], lineNumber, "ширина"),
            ParseNumber(tokens[6], lineNumber, "высота")
        };
        if (!bounds.IsValid()) {
            Fail(lineNumber, "размеры фигуры не могут быть отрицательными");
        }

        auto shape = std::make_unique<shapes::Shape>(
            id, ParseColor(tokens[7], lineNumber), shapes::ShapeFactory::CreateGeometry(type, bounds));

        if (version >= rotatedVersion) {
            shape->SetAngle(ParseNumber(tokens[8], lineNumber, "угол"));
        }

        return shape;
    }
}

void shapes::DocumentSerializer::Save(const std::vector<std::unique_ptr<IShape>>& shapes, std::ostream& output) {
    if (!output) {
        throw DocumentError("Не удалось записать документ: поток недоступен");
    }

    ShapeSavingVisitor visitor(output);
    output << fileHeader << ' ' << fileVersion << '\n';
    for (const auto& shape : shapes) {
        shape->Accept(visitor);
    }
}

void shapes::DocumentSerializer::SaveToFile(const std::vector<std::unique_ptr<IShape>>& shapes,
                                            const std::filesystem::path& path) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        throw DocumentError(std::format("Не удалось открыть файл '{}' для записи", path.string()));
    }

    Save(shapes, file);

    file.close();
    if (!file) {
        throw DocumentError(std::format("Не удалось записать файл '{}'", path.string()));
    }
}

std::vector<std::unique_ptr<shapes::IShape>> shapes::DocumentSerializer::Load(std::istream& input) {
    if (!input) {
        throw DocumentError("Не удалось прочитать документ: файл недоступен");
    }

    std::vector<std::unique_ptr<IShape>> shapes;
    std::unordered_set<std::string> identifiers;
    std::vector<GroupShape*> groups;
    bool headerRead = false;
    int version = 0;
    std::string line;
    int lineNumber = 0;

    while (std::getline(input, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        const auto tokens = Split(line);
        if (tokens.empty() || tokens.front().starts_with('#')) {
            continue;
        }

        if (!headerRead) {
            if (tokens.size() != 2 || tokens[0] != fileHeader) {
                Fail(lineNumber, "файл не является документом редактора");
            }
            version = static_cast<int>(ParseNumber(tokens[1], lineNumber, "версия"));
            if (version < firstVersion || version > fileVersion) {
                Fail(lineNumber, std::format("неподдерживаемая версия '{}'", tokens[1]));
            }
            headerRead = true;
            continue;
        }

        if (tokens.front() == "end") {
            if (version < groupedVersion || tokens.size() != 1) {
                Fail(lineNumber, "неизвестная команда 'end'");
            }
            if (groups.empty()) {
                Fail(lineNumber, "закрывающая end без открытой группы");
            }
            groups.pop_back();
            continue;
        }

        if (tokens.front() == "group") {
            const std::size_t expectedTokens = version >= rotatedVersion ? 3 : 2;
            if (version < groupedVersion || tokens.size() != expectedTokens) {
                Fail(lineNumber, "группа должна задаваться как: group <id> [угол]");
            }

            const auto& id = tokens[1];
            if (!identifiers.insert(id).second) {
                Fail(lineNumber, std::format("фигура с идентификатором '{}' уже есть в документе", id));
            }

            auto group = std::make_unique<GroupShape>(id);
            if (version >= rotatedVersion) {
                group->SetAngle(ParseNumber(tokens[2], lineNumber, "угол"));
            }

            auto* rawGroup = group.get();
            AppendShape(shapes, groups, std::move(group));
            groups.push_back(rawGroup);
            continue;
        }

        if (tokens.front() != "shape") {
            Fail(lineNumber, std::format("неизвестная команда '{}'", tokens.front()));
        }

        const auto& id = tokens.size() > 2 ? tokens[2] : tokens.front();
        if (!identifiers.insert(id).second) {
            Fail(lineNumber, std::format("фигура с идентификатором '{}' уже есть в документе", id));
        }

        AppendShape(shapes, groups, ParseShape(tokens, lineNumber, version));
    }

    if (!headerRead) {
        throw DocumentError("Файл пуст или не содержит заголовка документа");
    }
    if (!groups.empty()) {
        throw DocumentError("Группа не закрыта: ожидается end");
    }

    return shapes;
}

std::vector<std::unique_ptr<shapes::IShape>> shapes::DocumentSerializer::LoadFromFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw DocumentError(std::format("Не удалось открыть файл '{}'", path.string()));
    }

    return Load(file);
}
