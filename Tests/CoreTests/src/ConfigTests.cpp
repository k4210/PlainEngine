#include "config.h"
#include "stringId.h"

#include "TestFileHelpers.h"

#include <filesystem>
#include <gtest/gtest.h>
#include <string>
#include <variant>
#include <vector>

using PlainEngine::Config;

TEST(ConfigTests, LoadsNumericAndStringValuesFromIniFiles)
{
    const PlainEngine::TemporaryDirectory directory;
    std::filesystem::create_directories(directory.path() / "config");
    ASSERT_TRUE(PlainEngine::WriteFile(
        directory.path() / "config" / "settings.ini",
        "; comment\n"
        "[window]\n"
        "width = 1280\n"
        "scale = 1.5\n"
        "invalid = 12px\n"
        "title = Main window\n"
        "[audio]\n"
        "volume = 0.75\n"));

    const std::filesystem::path originalPath = std::filesystem::current_path();
    std::filesystem::current_path(directory.path());
    const auto config = Config::Read("config");
    std::filesystem::current_path(originalPath);

    const auto width = config.find("settings"_id, "window"_id, "width"_id);
    ASSERT_TRUE(width);
    EXPECT_EQ(std::get<int>(*width), 1280);

    const auto scale = config.find("settings"_id, "window"_id, "scale"_id);
    ASSERT_TRUE(scale);
    EXPECT_FLOAT_EQ(std::get<float>(*scale), 1.5f);

    const auto volume = config.find("settings"_id, "audio"_id, "volume"_id);
    ASSERT_TRUE(volume);
    EXPECT_FLOAT_EQ(std::get<float>(*volume), 0.75f);

    std::vector<PlainEngine::StringId> sectionNames;
    config.forEachSection(
        "settings"_id,
        [&sectionNames](PlainEngine::StringId name, const Config::Section& section)
        {
            sectionNames.push_back(name);
            if (name == "window"_id)
            {
                const Config::Record* width = section.findRecord("width"_id);
                ASSERT_NE(width, nullptr);
                EXPECT_EQ(std::get<int>(width->value), 1280);
            }
        });
    ASSERT_EQ(sectionNames.size(), 2);
    EXPECT_EQ(sectionNames[0], "window"_id);
    EXPECT_EQ(sectionNames[1], "audio"_id);

    const auto invalid = config.find("settings"_id, "window"_id, "invalid"_id);
    ASSERT_TRUE(invalid);
    EXPECT_EQ(std::get<std::string>(*invalid), "12px");

    const auto title = config.find("settings"_id, "window"_id, "title"_id);
    ASSERT_TRUE(title);
    EXPECT_EQ(std::get<std::string>(*title), "Main window");
    EXPECT_FALSE(config.find("settings.ini"_id, "window"_id, "width"_id));
    EXPECT_FALSE(config.find("missing"_id, "window"_id, "width"_id));
}
