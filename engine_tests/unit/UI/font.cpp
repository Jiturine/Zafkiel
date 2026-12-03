#include <catch2/catch_test_macros.hpp>

#include <Function/Render/Font.h>

using namespace Zafkiel;

TEST_CASE("HarmonyOS Sans SC contains Chinese glyphs and reports missing emoji")
{
    const Path fontPath = Path(__FILE__).parent_path().parent_path().parent_path().parent_path() /
                          "editor/assets/fonts/HarmonyOS_Sans_SC/HarmonyOS_Sans_SC_Regular.ttf";

    REQUIRE(std::filesystem::exists(fontPath));
    REQUIRE(Font::SupportsCharacter(fontPath, U'A'));
    REQUIRE(Font::SupportsCharacter(fontPath, U'你'));
    REQUIRE(Font::SupportsCharacter(fontPath, U'界'));
    for (char32 character : std::u32string_view(U"字体渲染测试你好世界编辑器支持中文混合排版项目设置资源浏览器场景层级标点数字"))
        REQUIRE(Font::SupportsCharacter(fontPath, character));
    REQUIRE_FALSE(Font::SupportsCharacter(fontPath, U'😀'));
}
