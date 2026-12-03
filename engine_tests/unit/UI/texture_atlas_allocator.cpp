#include <catch2/catch_test_macros.hpp>

#include <Function/Render/TextureAtlasAllocator.h>

using namespace Zafkiel;

TEST_CASE("Texture atlas shelf allocator wraps rows without overlap")
{
    ShelfTextureAtlasAllocator allocator(12, 12, 1);
    ivec2 first, second, third;

    REQUIRE(allocator.Allocate(4, 3, first));
    REQUIRE(allocator.Allocate(4, 4, second));
    REQUIRE(allocator.Allocate(5, 2, third));

    REQUIRE(first == ivec2(1, 1));
    REQUIRE(second == ivec2(6, 1));
    REQUIRE(third == ivec2(1, 6));
}

TEST_CASE("Texture atlas shelf allocator rejects oversized and exhausted regions")
{
    ShelfTextureAtlasAllocator allocator(8, 8, 1);
    ivec2 position;

    REQUIRE_FALSE(allocator.Allocate(7, 1, position));
    REQUIRE(allocator.Allocate(6, 2, position));
    REQUIRE(allocator.Allocate(6, 2, position));
    REQUIRE_FALSE(allocator.Allocate(6, 2, position));
}
