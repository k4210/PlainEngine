#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "stringId.h"
#include "vectorSBO.h"

namespace PlainEngine
{
    using ConfigValue = std::variant<int, float, std::string>;
}

namespace PlainEngine
{
    struct Config
    {
        struct Record
        {
            StringId name;
            ConfigValue value;
        };

        struct Section
        {
            const Record* findRecord(StringId recordName) const;

        private:
            friend struct Config;

            StringId name;
            VectorSBO<Record, 2> records;
        };

        struct FileData
        {
            const Section* findSection(StringId sectionName) const;

        private:
            friend struct Config;

            StringId name;
            VectorSBO<Section, 4> sections;
        };

        static Config Read(std::string_view relativeFolderPath);

		const FileData* findFile(StringId filename) const;

        std::optional<ConfigValue> find(
            StringId filename,
            StringId section,
            StringId key) const;

        void forEachSection(
            StringId file,
            std::function<void(StringId, const Section&)> func) const;

    private:
        static void ParseConfigFile(FileData& file, std::string_view content);

        VectorSBO<FileData, 8> _files{};
    };
}
