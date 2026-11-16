#pragma once

#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>

#include "../../Shape/model/IShape/IShape.h"

namespace shapes {
    class DocumentError : public std::runtime_error {
    public:
        explicit DocumentError(const std::string& message) : std::runtime_error(message) {}
    };

    class DocumentSerializer {
    public:
        static void Save(const std::vector<std::unique_ptr<IShape>>& shapes, std::ostream& output);
        static void SaveToFile(const std::vector<std::unique_ptr<IShape>>& shapes,
                               const std::filesystem::path& path);

        static std::vector<std::unique_ptr<IShape>> Load(std::istream& input);
        static std::vector<std::unique_ptr<IShape>> LoadFromFile(const std::filesystem::path& path);
    };
}
