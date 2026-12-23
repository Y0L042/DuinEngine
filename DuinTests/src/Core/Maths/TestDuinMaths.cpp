#include <doctest.h>
#include <rfl.hpp>
#include <rfl/json.hpp>
#include <Duin/Core/Maths/DuinMaths.h>
#include <type_traits>

namespace TestDuinMaths
{
template <typename T>
constexpr bool HasReflectionType = requires { typename T::ReflectionType; };

TEST_SUITE("Maths - Aggregate types")
{
    TEST_CASE_TEMPLATE("Maths types are plain aggregates", T, duin::Vector2, duin::Vector3, duin::Vector4, duin::Matrix)
    {
        static_assert(std::is_aggregate_v<T>);
        static_assert(std::is_trivially_copyable_v<T>);
        static_assert(!HasReflectionType<T>);
        static_assert(!std::is_convertible_v<float, T>);
        CHECK(std::is_aggregate_v<T>);
    }

    TEST_CASE("Splat fills every component")
    {
        duin::Vector2 v2 = duin::Vector2::Splat(3.5f);
        CHECK(v2.x == 3.5f);
        CHECK(v2.y == 3.5f);

        duin::Vector3 v3 = duin::Vector3::Splat(-2.0f);
        CHECK(v3.x == -2.0f);
        CHECK(v3.y == -2.0f);
        CHECK(v3.z == -2.0f);
    }

    TEST_CASE("Default Vector2 and Vector3 are zero")
    {
        duin::Vector2 v2;
        duin::Vector3 v3;
        CHECK(v2.x == 0.0f);
        CHECK(v2.y == 0.0f);
        CHECK(v3.x == 0.0f);
        CHECK(v3.y == 0.0f);
        CHECK(v3.z == 0.0f);
    }

    TEST_CASE("Default Vector4 is the identity quaternion")
    {
        duin::Vector4 v;
        CHECK(v.x == 0.0f);
        CHECK(v.y == 0.0f);
        CHECK(v.z == 0.0f);
        CHECK(v.w == 1.0f);
    }

    TEST_CASE("Default Matrix is zero")
    {
        duin::Matrix m;
        for (float value : MatrixToFloatV(m).v)
        {
            CHECK(value == 0.0f);
        }
    }

    TEST_CASE("Brace initialization keeps the component order")
    {
        duin::Vector2 v2{1.0f, 2.0f};
        duin::Vector3 v3{1.0f, 2.0f, 3.0f};
        duin::Vector4 v4{1.0f, 2.0f, 3.0f, 4.0f};
        CHECK(v2.x == 1.0f);
        CHECK(v2.y == 2.0f);
        CHECK(v3.x == 1.0f);
        CHECK(v3.y == 2.0f);
        CHECK(v3.z == 3.0f);
        CHECK(v4.x == 1.0f);
        CHECK(v4.y == 2.0f);
        CHECK(v4.z == 3.0f);
        CHECK(v4.w == 4.0f);
    }

    TEST_CASE("Matrix braces fill row by row")
    {
        duin::Matrix m{0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 13.0f, 14.0f, 15.0f};
        CHECK(m.m0 == 0.0f);
        CHECK(m.m4 == 1.0f);
        CHECK(m.m12 == 3.0f);
        CHECK(m.m1 == 4.0f);
        CHECK(m.m3 == 12.0f);
        CHECK(m.m15 == 15.0f);
    }
}

TEST_SUITE("Maths - JSON")
{
    TEST_CASE("Vectors survive a JSON round trip")
    {
        auto v2 = rfl::json::read<duin::Vector2>(rfl::json::write(duin::Vector2{1.0f, 2.0f}));
        REQUIRE(v2);
        CHECK(v2.value().x == 1.0f);
        CHECK(v2.value().y == 2.0f);

        auto v3 = rfl::json::read<duin::Vector3>(rfl::json::write(duin::Vector3{1.0f, 2.0f, 3.0f}));
        REQUIRE(v3);
        CHECK(v3.value().x == 1.0f);
        CHECK(v3.value().y == 2.0f);
        CHECK(v3.value().z == 3.0f);

        auto v4 = rfl::json::read<duin::Vector4>(rfl::json::write(duin::Vector4{1.0f, 2.0f, 3.0f, 4.0f}));
        REQUIRE(v4);
        CHECK(v4.value().x == 1.0f);
        CHECK(v4.value().y == 2.0f);
        CHECK(v4.value().z == 3.0f);
        CHECK(v4.value().w == 4.0f);
    }

    TEST_CASE("Matrix survives a JSON round trip")
    {
        duin::Matrix original{0.0f, 1.0f, 2.0f,  3.0f,  4.0f,  5.0f,  6.0f,  7.0f,
                              8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 13.0f, 14.0f, 15.0f};
        auto result = rfl::json::read<duin::Matrix>(rfl::json::write(original));
        REQUIRE(result);

        duin::float16 expected = duin::MatrixToFloatV(original);
        duin::float16 actual = duin::MatrixToFloatV(result.value());
        for (int i = 0; i < 16; ++i)
        {
            CHECK(actual.v[i] == expected.v[i]);
        }
    }
}
} // namespace TestDuinMaths
