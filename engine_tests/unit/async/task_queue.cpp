#include <catch2/catch_test_macros.hpp>

#include <Core/Async/Thread.h>

using namespace Zafkiel;

TEST_CASE("Task queue supports non-blocking game-thread pumping")
{
    TaskQueue queue;
    REQUIRE_FALSE(static_cast<bool>(queue.TryDequeue()));

    int value = 0;
    queue.Enqueue([&value]() { value = 42; });
    Task task = queue.TryDequeue();
    REQUIRE(static_cast<bool>(task));
    task();
    REQUIRE(value == 42);
    REQUIRE_FALSE(static_cast<bool>(queue.TryDequeue()));
}
