#include <catch2/catch_test_macros.hpp>
#include "EngineReflGenerate.h"

using namespace Zafkiel;

TEST_CASE("Generated math reflection exposes inherited coordinates without changing storage", "[reflection]")
{
    Reflection::RegisterEngine();
    vec3 vector(1, 2, 3);
    auto fields = Reflection::GetProperties(vector);
    REQUIRE(fields.size() == 3);
    REQUIRE(fields[0].second->GetName() == "x");
    REQUIRE(fields[1].second->GetName() == "y");
    REQUIRE(fields[2].second->GetName() == "z");
    fields[1].first.As<float>() = 14;
    REQUIRE(vector.y == 14);
    const vec3 constant(4, 5, 6);
    const auto immutable = Reflection::GetProperties(constant);
    REQUIRE(immutable[2].first.As<float>() == 6);
    quat rotation(1, 0, 0, 0);
    auto quaternion = Reflection::GetProperties(rotation);
    REQUIRE(quaternion.size() == 4);
    REQUIRE(quaternion[3].second->GetName() == "w");
    quaternion[0].first.As<float>() = 0.25f;
    REQUIRE(rotation.x == 0.25f);
    REQUIRE(Reflection::GetType<vec2>()->As<Reflection::Class>()->GetProperties().size() == 2);
    REQUIRE(Reflection::GetType<vec4>()->As<Reflection::Class>()->GetProperties().size() == 4);
    REQUIRE(Reflection::GetType<ivec3>()->As<Reflection::Class>()->GetProperties().size() == 3);
    REQUIRE(Reflection::GetType<uvec4>()->As<Reflection::Class>()->GetProperties().size() == 4);
    STATIC_REQUIRE(sizeof(vec3) == sizeof(glm::vec3));
    STATIC_REQUIRE(sizeof(quat) == sizeof(glm::quat));
}
