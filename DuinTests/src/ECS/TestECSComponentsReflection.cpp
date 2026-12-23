// Reflection, serialization and deserialization of the built-in components in
// Duin/ECS/ECSComponents.h, with plain rfl and through a local ComponentSerializer.

#include <doctest.h>
#include <rfl.hpp>
#include <rfl/json.hpp>
#include <Duin/ECS/DECS/World.h>
#include <Duin/ECS/DECS/Entity.h>
#include <Duin/ECS/ComponentSerializer.h>
#include <Duin/ECS/ECSComponents.h>
#include <Duin/ECS/Transform.h>
#include <Duin/Core/Maths/DuinMaths.h>
#include <Duin/IO/JSONValue.h>
#include <cmath>
#include <string>
#include <type_traits>
#include <vector>

namespace TestECSComponentsReflection
{
using duin::Quaternion;
using duin::Vector2;
using duin::Vector3;
using duin::ECSComponent::CubeComponent;
using duin::ECSComponent::Position2D;
using duin::ECSComponent::Position3D;
using duin::ECSComponent::Rotation2D;
using duin::ECSComponent::Rotation3D;
using duin::ECSComponent::Scale2D;
using duin::ECSComponent::Scale3D;
using duin::ECSComponent::Transform2D;
using duin::ECSComponent::Transform3D;
using duin::ECSComponent::Velocity2D;
using duin::ECSComponent::Velocity3D;

// The data components (everything except the Transform2D tag).
#define DATA_COMPONENTS                                                                                                \
    Position2D, Rotation2D, Scale2D, Velocity2D, Position3D, Rotation3D, Scale3D, Velocity3D, Transform3D,             \
        CubeComponent

// ===================== helpers =====================

static bool Near(float a, float b, float eps = 1e-4f)
{
    return std::fabs(a - b) <= eps;
}

static bool Near(Vector2 a, Vector2 b)
{
    return Near(a.x, b.x) && Near(a.y, b.y);
}

static bool Near(Vector3 a, Vector3 b)
{
    return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z);
}

static bool Near(Quaternion a, Quaternion b)
{
    return Near(a.x, b.x) && Near(a.y, b.y) && Near(a.z, b.z) && Near(a.w, b.w);
}

static bool Contains(const std::string &s, const std::string &needle)
{
    return s.find(needle) != std::string::npos;
}

/**
 * Normalise a JSON string, so whitespace does not matter. Member order still does.
 * JSONValue::Parse gives {} for malformed input, so {} is rejected here: otherwise two bad strings compare equal.
 */
static std::string Norm(const std::string &json)
{
    std::string out = duin::JSONValue::Parse(json).Write();
    REQUIRE_MESSAGE(out != "{}", "empty or malformed JSON: ", json);
    return out;
}

template <typename T>
constexpr bool HasReflectionType = requires { typename T::ReflectionType; };

// ---- One non-default sample value per component ----

template <typename T>
T Sample();

template <>
Position2D Sample<Position2D>()
{
    return Position2D::FromFloats(1.5f, -2.5f);
}
template <>
Rotation2D Sample<Rotation2D>()
{
    return Rotation2D::FromRadians(0.75f);
}
template <>
Scale2D Sample<Scale2D>()
{
    return Scale2D::FromFloats(2.0f, 3.0f);
}
template <>
Velocity2D Sample<Velocity2D>()
{
    return Velocity2D::FromFloats(-4.0f, 8.0f);
}
template <>
Position3D Sample<Position3D>()
{
    return Position3D::FromFloats(1.0f, 2.0f, 3.0f);
}
template <>
Rotation3D Sample<Rotation3D>()
{
    return Rotation3D::FromFloats(0.0f, 0.5f, 0.0f, 0.5f);
}
template <>
Scale3D Sample<Scale3D>()
{
    return Scale3D::FromFloats(2.0f, 4.0f, 8.0f);
}
template <>
Velocity3D Sample<Velocity3D>()
{
    return Velocity3D::FromFloats(-1.0f, 0.25f, 16.0f);
}
template <>
Transform3D Sample<Transform3D>()
{
    return Transform3D::FromPositionScaleRotation(
        Vector3(1.0f, 2.0f, 3.0f), Vector3(2.0f, 2.0f, 2.0f), Quaternion(0.0f, 0.5f, 0.0f, 0.5f));
}
template <>
CubeComponent Sample<CubeComponent>()
{
    return CubeComponent{.width = 1.0f, .height = 2.0f, .length = 3.0f};
}

// ---- Value comparison per component ----

static bool Same(const Position2D &a, const Position2D &b)
{
    return Near(a.value, b.value);
}
static bool Same(const Rotation2D &a, const Rotation2D &b)
{
    return Near(a.value, b.value);
}
static bool Same(const Scale2D &a, const Scale2D &b)
{
    return Near(a.value, b.value);
}
static bool Same(const Velocity2D &a, const Velocity2D &b)
{
    return Near(a.value, b.value);
}
static bool Same(const Position3D &a, const Position3D &b)
{
    return Near(a.value, b.value);
}
static bool Same(const Rotation3D &a, const Rotation3D &b)
{
    return Near(a.value, b.value);
}
static bool Same(const Scale3D &a, const Scale3D &b)
{
    return Near(a.value, b.value);
}
static bool Same(const Velocity3D &a, const Velocity3D &b)
{
    return Near(a.value, b.value);
}
static bool Same(const Transform3D &a, const Transform3D &b)
{
    return Near(a.GetPosition(), b.GetPosition()) && Near(a.GetScale(), b.GetScale()) &&
           Near(a.GetRotation(), b.GetRotation());
}
static bool Same(const CubeComponent &a, const CubeComponent &b)
{
    return Near(a.width, b.width) && Near(a.height, b.height) && Near(a.length, b.length);
}

/** Field names in declaration order. Uses to_view because rfl::fields<T>() does not compile on MSVC 14.52 (C3539). */
template <typename T>
static std::vector<std::string> FieldNames()
{
    T component{};
    std::vector<std::string> names;
    rfl::to_view(component).apply([&](const auto &field) { names.push_back(std::string(field.name())); });
    return names;
}

/** Register T with a local serializer and return its component name. */
template <typename T>
static std::string Registered(duin::World &w, duin::ComponentSerializer &s)
{
    duin::Component<T> c = w.Component<T>();
    s.RegisterComponent<T>(c);
    return c.GetName();
}

// ===================== type traits =====================

TEST_SUITE("ECSComponents - Type traits")
{
    TEST_CASE_TEMPLATE("Data components are plain aggregates", T, DATA_COMPONENTS)
    {
        static_assert(std::is_aggregate_v<T>);
        static_assert(std::is_default_constructible_v<T>);
        static_assert(std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T>);
        static_assert(std::is_move_constructible_v<T> && std::is_move_assignable_v<T>);
        static_assert(!HasReflectionType<T>);
        CHECK(std::is_aggregate_v<T>);
    }

    TEST_CASE("Transform2D is an empty tag")
    {
        static_assert(std::is_empty_v<Transform2D>);
        static_assert(std::is_aggregate_v<Transform2D>);
        CHECK(std::is_empty_v<Transform2D>);
    }
}

// ===================== defaults and factories =====================

TEST_SUITE("ECSComponents - Defaults and factories")
{
    TEST_CASE("Default values")
    {
        CHECK(Rotation2D{}.value == 0.0f);
        CHECK(Near(Position2D{}.value, Vector2(0.0f, 0.0f)));
        CHECK(Near(Scale2D{}.value, Vector2(0.0f, 0.0f)));
        CHECK(Near(Velocity2D{}.value, Vector2(0.0f, 0.0f)));
        CHECK(Near(Position3D{}.value, Vector3(0.0f, 0.0f, 0.0f)));
        CHECK(Near(Scale3D{}.value, Vector3(0.0f, 0.0f, 0.0f)));
        CHECK(Near(Velocity3D{}.value, Vector3(0.0f, 0.0f, 0.0f)));
        // Kept on purpose: Rotation3D defaults to a zero quaternion, not identity.
        CHECK(Near(Rotation3D{}.value, Quaternion(0.0f, 0.0f, 0.0f, 0.0f)));

        CubeComponent cube{};
        CHECK(cube.width == 0.0f);
        CHECK(cube.height == 0.0f);
        CHECK(cube.length == 0.0f);

        Transform3D tx{};
        CHECK(Near(tx.GetPosition(), Vector3(0.0f, 0.0f, 0.0f)));
        CHECK(Near(tx.GetScale(), Vector3(1.0f, 1.0f, 1.0f)));
        CHECK(Near(tx.GetRotation(), duin::QuaternionIdentity()));
        CHECK(tx._GetGlobalPositionCacheDirtyFlag());
        CHECK(tx._GetGlobalScaleCacheDirtyFlag());
        CHECK(tx._GetGlobalRotationCacheDirtyFlag());
    }

    TEST_CASE("2D factories")
    {
        CHECK(Near(Position2D::FromVector2(Vector2(1.0f, 2.0f)).value, Vector2(1.0f, 2.0f)));
        CHECK(Near(Position2D::FromFloats(3.0f, 4.0f).value, Vector2(3.0f, 4.0f)));
        CHECK(Rotation2D::FromRadians(1.25f).value == 1.25f);
        CHECK(Near(Scale2D::FromVector2(Vector2(5.0f, 6.0f)).value, Vector2(5.0f, 6.0f)));
        CHECK(Near(Scale2D::FromFloats(7.0f, 8.0f).value, Vector2(7.0f, 8.0f)));
        CHECK(Near(Velocity2D::FromVector2(Vector2(-1.0f, -2.0f)).value, Vector2(-1.0f, -2.0f)));
        CHECK(Near(Velocity2D::FromFloats(-3.0f, -4.0f).value, Vector2(-3.0f, -4.0f)));
    }

    TEST_CASE("3D factories")
    {
        CHECK(Near(Position3D::FromVector3(Vector3(1.0f, 2.0f, 3.0f)).value, Vector3(1.0f, 2.0f, 3.0f)));
        CHECK(Near(Position3D::FromFloats(4.0f, 5.0f, 6.0f).value, Vector3(4.0f, 5.0f, 6.0f)));
        CHECK(Near(Scale3D::FromVector3(Vector3(1.0f, 2.0f, 3.0f)).value, Vector3(1.0f, 2.0f, 3.0f)));
        CHECK(Near(Scale3D::FromFloats(4.0f, 5.0f, 6.0f).value, Vector3(4.0f, 5.0f, 6.0f)));
        CHECK(Near(Velocity3D::FromVector3(Vector3(1.0f, 2.0f, 3.0f)).value, Vector3(1.0f, 2.0f, 3.0f)));
        CHECK(Near(Velocity3D::FromFloats(4.0f, 5.0f, 6.0f).value, Vector3(4.0f, 5.0f, 6.0f)));
        CHECK(Near(Rotation3D::FromQuaternion(duin::QuaternionIdentity()).value, duin::QuaternionIdentity()));
        CHECK(Near(Rotation3D::FromFloats(0.1f, 0.2f, 0.3f, 0.4f).value, Quaternion(0.1f, 0.2f, 0.3f, 0.4f)));
    }

    TEST_CASE("Transform3D factories")
    {
        Transform3D a = Transform3D::FromPositionScaleRotation(Vector3(1.0f, 2.0f, 3.0f));
        CHECK(Near(a.GetPosition(), Vector3(1.0f, 2.0f, 3.0f)));
        CHECK(Near(a.GetScale(), Vector3(1.0f, 1.0f, 1.0f)));
        CHECK(Near(a.GetRotation(), duin::QuaternionIdentity()));

        Transform3D b = Transform3D::FromPositionScaleRotation(Vector3(1.0f, 2.0f, 3.0f), Vector3(4.0f, 5.0f, 6.0f));
        CHECK(Near(b.GetScale(), Vector3(4.0f, 5.0f, 6.0f)));
        CHECK(Near(b.GetRotation(), duin::QuaternionIdentity()));

        Quaternion q(0.0f, 0.5f, 0.0f, 0.5f);
        Transform3D c = Transform3D::FromPositionScaleRotation(Vector3(1.0f, 2.0f, 3.0f), Vector3(4.0f, 5.0f, 6.0f), q);
        CHECK(Near(c.GetRotation(), q));

        Transform3D d = Transform3D::FromPositionRotation(Vector3(7.0f, 8.0f, 9.0f), q);
        CHECK(Near(d.GetPosition(), Vector3(7.0f, 8.0f, 9.0f)));
        CHECK(Near(d.GetScale(), Vector3(1.0f, 1.0f, 1.0f)));
        CHECK(Near(d.GetRotation(), q));

        // Factories start dirty.
        CHECK(d._GetGlobalPositionCacheDirtyFlag());
        CHECK(d._GetGlobalScaleCacheDirtyFlag());
        CHECK(d._GetGlobalRotationCacheDirtyFlag());
    }

    TEST_CASE("Designated initializers work")
    {
        Velocity3D v{.value = {1.0f, 2.0f, 3.0f}};
        CHECK(Near(v.value, Vector3(1.0f, 2.0f, 3.0f)));

        Transform3D tx{.position = {1.0f, 0.0f, 0.0f}};
        CHECK(Near(tx.GetPosition(), Vector3(1.0f, 0.0f, 0.0f)));
        CHECK(Near(tx.GetScale(), Vector3(1.0f, 1.0f, 1.0f)));
        CHECK(tx._GetGlobalPositionCacheDirtyFlag());
    }
}

// ===================== plain rfl: reflection =====================

TEST_SUITE("ECSComponents - rfl reflection")
{
    TEST_CASE("Single-value components have one field named value")
    {
        const std::vector<std::string> expected{"value"};
        CHECK(FieldNames<Position2D>() == expected);
        CHECK(FieldNames<Rotation2D>() == expected);
        CHECK(FieldNames<Scale2D>() == expected);
        CHECK(FieldNames<Velocity2D>() == expected);
        CHECK(FieldNames<Position3D>() == expected);
        CHECK(FieldNames<Rotation3D>() == expected);
        CHECK(FieldNames<Scale3D>() == expected);
        CHECK(FieldNames<Velocity3D>() == expected);
    }

    TEST_CASE("CubeComponent fields")
    {
        CHECK(FieldNames<CubeComponent>() == std::vector<std::string>{"width", "height", "length"});
    }

    TEST_CASE("Transform3D fields start with position, scale, rotation")
    {
        std::vector<std::string> names = FieldNames<Transform3D>();
        REQUIRE(names.size() >= 3);
        CHECK(names[0] == "position");
        CHECK(names[1] == "scale");
        CHECK(names[2] == "rotation");
    }

    TEST_CASE("to_view sees the fields and writes through to the component")
    {
        Velocity3D v{};
        int count = 0;
        rfl::to_view(v).apply([&](const auto &field) {
            ++count;
            CHECK(std::string(field.name()) == "value");
            using FieldT = std::remove_cvref_t<decltype(*field.value())>;
            if constexpr (std::is_same_v<FieldT, Vector3>)
                *field.value() = Vector3(5.0f, 6.0f, 7.0f);
        });
        CHECK(count == 1);
        CHECK(Near(v.value, Vector3(5.0f, 6.0f, 7.0f)));
    }
}

// ===================== plain rfl: serialization =====================

TEST_SUITE("ECSComponents - rfl serialization")
{
    TEST_CASE("Exact JSON of plain components")
    {
        CHECK(Norm(rfl::json::write(Position2D::FromFloats(1.0f, 2.0f))) == Norm(R"({"value":{"x":1.0,"y":2.0}})"));
        CHECK(Norm(rfl::json::write(Rotation2D::FromRadians(0.5f))) == Norm(R"({"value":0.5})"));
        CHECK(Norm(rfl::json::write(Velocity3D::FromFloats(1.0f, 2.0f, 3.0f))) ==
              Norm(R"({"value":{"x":1.0,"y":2.0,"z":3.0}})"));
        CHECK(Norm(rfl::json::write(Rotation3D::FromFloats(0.0f, 0.5f, 0.0f, 1.0f))) ==
              Norm(R"({"value":{"x":0.0,"y":0.5,"z":0.0,"w":1.0}})"));
        CHECK(Norm(rfl::json::write(CubeComponent{.width = 1.0f, .height = 2.0f, .length = 3.0f})) ==
              Norm(R"({"width":1.0,"height":2.0,"length":3.0})"));
    }

    TEST_CASE("AddStructName names the component and the nested vector types")
    {
        std::string json =
            rfl::json::write<rfl::AddStructName<"type">>(Velocity3D::FromFloats(1.0f, 2.0f, 3.0f));
        CHECK(Norm(json) == Norm(R"({"type":"Velocity3D","value":{"type":"Vector3Impl","x":1.0,"y":2.0,"z":3.0}})"));

        std::string rot = rfl::json::write<rfl::AddStructName<"type">>(Rotation3D::FromQuaternion(duin::QuaternionIdentity()));
        CHECK(Contains(rot, R"("type":"Rotation3D")"));
        CHECK(Contains(rot, R"("type":"Vector4Impl")"));

        std::string pos2 = rfl::json::write<rfl::AddStructName<"type">>(Position2D::FromFloats(1.0f, 2.0f));
        CHECK(Contains(pos2, R"("type":"Position2D")"));
        CHECK(Contains(pos2, R"("type":"Vector2Impl")"));
    }

    TEST_CASE("Transform3D JSON has no cache fields")
    {
        Transform3D tx = Sample<Transform3D>();
        tx._UpdateGlobalPositionCache(Vector3(9.0f, 9.0f, 9.0f));
        tx._UpdateGlobalScaleCache(Vector3(9.0f, 9.0f, 9.0f));
        tx._UpdateGlobalRotationCache(duin::QuaternionIdentity());

        std::string json = rfl::json::write<rfl::AddStructName<"type">>(tx);
        duin::JSONValue v = duin::JSONValue::Parse(json);

        CHECK(v.GetMember("type").GetString() == "Transform3D");
        CHECK(v.HasMember("position"));
        CHECK(v.HasMember("scale"));
        CHECK(v.HasMember("rotation"));
        CHECK(v.GetMemberCount() == 4);
        CHECK_FALSE(Contains(json, "Cache"));
        CHECK_FALSE(Contains(json, "9.0"));
    }

    TEST_CASE("Transform2D tag writes only its type")
    {
        CHECK(Norm(rfl::json::write<rfl::AddStructName<"type">>(Transform2D{})) == Norm(R"({"type":"Transform2D"})"));
    }
}

// ===================== plain rfl: deserialization =====================

TEST_SUITE("ECSComponents - rfl deserialization")
{
    TEST_CASE_TEMPLATE("Write then read gives the same value", T, DATA_COMPONENTS)
    {
        T original = Sample<T>();
        auto result = rfl::json::read<T>(rfl::json::write(original));
        REQUIRE(result);
        CHECK(Same(result.value(), original));
    }

    TEST_CASE_TEMPLATE("Write with AddStructName then read gives the same value", T, DATA_COMPONENTS)
    {
        T original = Sample<T>();
        auto result = rfl::json::read<T>(rfl::json::write<rfl::AddStructName<"type">>(original));
        REQUIRE(result);
        CHECK(Same(result.value(), original));
    }

    TEST_CASE("Hand-written JSON reads correctly")
    {
        auto p2 = rfl::json::read<Position2D>(R"({"value":{"type":"Vector2Impl","x":1.0,"y":2.0}})");
        REQUIRE(p2);
        CHECK(Near(p2.value().value, Vector2(1.0f, 2.0f)));

        auto r2 = rfl::json::read<Rotation2D>(R"({"value":1.5})");
        REQUIRE(r2);
        CHECK(Near(r2.value().value, 1.5f));

        auto s2 = rfl::json::read<Scale2D>(R"({"value":{"x":3.0,"y":4.0}})");
        REQUIRE(s2);
        CHECK(Near(s2.value().value, Vector2(3.0f, 4.0f)));

        auto v2 = rfl::json::read<Velocity2D>(R"({"value":{"x":-1.0,"y":-2.0}})");
        REQUIRE(v2);
        CHECK(Near(v2.value().value, Vector2(-1.0f, -2.0f)));

        auto p3 = rfl::json::read<Position3D>(R"({"value":{"type":"Vector3Impl","x":1.0,"y":2.0,"z":3.0}})");
        REQUIRE(p3);
        CHECK(Near(p3.value().value, Vector3(1.0f, 2.0f, 3.0f)));

        auto r3 = rfl::json::read<Rotation3D>(R"({"value":{"type":"Vector4Impl","x":0.0,"y":0.0,"z":0.0,"w":1.0}})");
        REQUIRE(r3);
        CHECK(Near(r3.value().value, duin::QuaternionIdentity()));

        auto s3 = rfl::json::read<Scale3D>(R"({"value":{"x":2.0,"y":2.0,"z":2.0}})");
        REQUIRE(s3);
        CHECK(Near(s3.value().value, Vector3(2.0f, 2.0f, 2.0f)));

        auto v3 = rfl::json::read<Velocity3D>(R"({"type":"Velocity3D","value":{"x":4.0,"y":5.0,"z":6.0}})");
        REQUIRE(v3);
        CHECK(Near(v3.value().value, Vector3(4.0f, 5.0f, 6.0f)));

        auto cube = rfl::json::read<CubeComponent>(R"({"width":1.0,"height":2.0,"length":3.0})");
        REQUIRE(cube);
        CHECK(Same(cube.value(), CubeComponent{.width = 1.0f, .height = 2.0f, .length = 3.0f}));

        auto tx = rfl::json::read<Transform3D>(R"({
            "type": "Transform3D",
            "position": {"type": "Vector3Impl", "x": 1.0, "y": 2.0, "z": 3.0},
            "scale":    {"type": "Vector3Impl", "x": 4.0, "y": 5.0, "z": 6.0},
            "rotation": {"type": "Vector4Impl", "x": 0.0, "y": 0.0, "z": 0.0, "w": 1.0}
        })");
        REQUIRE(tx);
        CHECK(Near(tx.value().GetPosition(), Vector3(1.0f, 2.0f, 3.0f)));
        CHECK(Near(tx.value().GetScale(), Vector3(4.0f, 5.0f, 6.0f)));
        CHECK(Near(tx.value().GetRotation(), duin::QuaternionIdentity()));
    }

    TEST_CASE("Transform3D loads dirty and ignores cache values in the input")
    {
        Transform3D src = Sample<Transform3D>();
        src._UpdateGlobalPositionCache(Vector3(9.0f, 9.0f, 9.0f));
        src._UpdateGlobalScaleCache(Vector3(9.0f, 9.0f, 9.0f));
        src._UpdateGlobalRotationCache(duin::QuaternionIdentity());

        auto result = rfl::json::read<Transform3D>(rfl::json::write(src));
        REQUIRE(result);
        CHECK(result.value()._GetGlobalPositionCacheDirtyFlag());
        CHECK(result.value()._GetGlobalScaleCacheDirtyFlag());
        CHECK(result.value()._GetGlobalRotationCacheDirtyFlag());

        // Cache fields written by hand into the JSON are skipped on read.
        auto injected = rfl::json::read<Transform3D>(R"({
            "position": {"x": 1.0, "y": 2.0, "z": 3.0},
            "scale":    {"x": 1.0, "y": 1.0, "z": 1.0},
            "rotation": {"x": 0.0, "y": 0.0, "z": 0.0, "w": 1.0},
            "globalPositionCache": {"x": 9.0, "y": 9.0, "z": 9.0},
            "globalPositionCacheValid": true
        })");
        REQUIRE(injected);
        CHECK(injected.value()._GetGlobalPositionCacheDirtyFlag());
        CHECK(Near(injected.value()._GetGlobalPositionCache(), Vector3(0.0f, 0.0f, 0.0f)));
    }

    TEST_CASE("Malformed JSON fails")
    {
        CHECK_FALSE(rfl::json::read<Velocity3D>(R"({"value": {"x": 1.0,)"));
        CHECK_FALSE(rfl::json::read<Transform3D>("not json"));
    }

    TEST_CASE("Missing required field fails")
    {
        CHECK_FALSE(rfl::json::read<Velocity3D>("{}"));
        CHECK_FALSE(rfl::json::read<CubeComponent>(R"({"width":1.0,"height":2.0})"));
        CHECK_FALSE(rfl::json::read<Transform3D>(R"({"position":{"x":0.0,"y":0.0,"z":0.0}})"));
    }

    TEST_CASE("Wrong field type fails")
    {
        CHECK_FALSE(rfl::json::read<Velocity3D>(R"({"value":"fast"})"));
        CHECK_FALSE(rfl::json::read<Rotation2D>(R"({"value":{"x":1.0}})"));
    }

    TEST_CASE("Unknown extra fields are ignored")
    {
        // rfl ignores unknown fields unless rfl::NoExtraFields is used; the "type"
        // key written by AddStructName relies on this.
        auto result = rfl::json::read<Velocity3D>(R"({"value":{"x":1.0,"y":2.0,"z":3.0},"extra":42})");
        REQUIRE(result);
        CHECK(Near(result.value().value, Vector3(1.0f, 2.0f, 3.0f)));
    }

    TEST_CASE("The old pre-aggregate format no longer reads")
    {
        CHECK_FALSE(rfl::json::read<Velocity3D>(R"({"type":"Velocity3DImpl","v":{"x":1.0,"y":2.0,"z":3.0}})"));
        CHECK_FALSE(rfl::json::read<Transform3D>(R"({
            "type": "Transform3DImpl",
            "pos":   {"x": 0.0, "y": 0.0, "z": 0.0},
            "scale": {"x": 1.0, "y": 1.0, "z": 1.0},
            "rot":   {"x": 0.0, "y": 0.0, "z": 0.0, "w": 1.0}
        })"));
    }
}

// ===================== through ComponentSerializer =====================

TEST_SUITE("ECSComponents - ComponentSerializer")
{
    TEST_CASE_TEMPLATE("Serialize then Deserialize copies the component", T, DATA_COMPONENTS)
    {
        duin::World w;
        duin::ComponentSerializer s;
        std::string name = Registered<T>(w, s);

        duin::Entity src = w.Entity("Src");
        duin::Entity dst = w.Entity("Dst");
        src.Set<T>(Sample<T>());

        std::string json = s.Serialize(name, src.TryGet<T>());
        CHECK(duin::JSONValue::Parse(json).GetMember("type").GetString() == name);

        s.Deserialize(dst, name, nullptr, json);
        const T *out = dst.TryGet<T>();
        REQUIRE(out != nullptr);
        CHECK(Same(*out, Sample<T>()));
    }

    TEST_CASE("Component names are the short type names")
    {
        duin::World w;
        duin::ComponentSerializer s;
        CHECK(Registered<Position2D>(w, s) == "Position2D");
        CHECK(Registered<Rotation2D>(w, s) == "Rotation2D");
        CHECK(Registered<Scale2D>(w, s) == "Scale2D");
        CHECK(Registered<Transform2D>(w, s) == "Transform2D");
        CHECK(Registered<Velocity2D>(w, s) == "Velocity2D");
        CHECK(Registered<Position3D>(w, s) == "Position3D");
        CHECK(Registered<Rotation3D>(w, s) == "Rotation3D");
        CHECK(Registered<Scale3D>(w, s) == "Scale3D");
        CHECK(Registered<Transform3D>(w, s) == "Transform3D");
        CHECK(Registered<Velocity3D>(w, s) == "Velocity3D");
        CHECK(Registered<CubeComponent>(w, s) == "CubeComponent");
    }

    TEST_CASE("Transform3D through the serializer: no cache, loads dirty, global transform works")
    {
        duin::World w;
        duin::ComponentSerializer s;
        std::string name = Registered<Transform3D>(w, s);

        duin::Entity src = w.Entity("Src");
        src.Set<Transform3D>(Sample<Transform3D>());
        duin::transform::GetGlobalTransform(src); // fills the cache

        const Transform3D *cached = src.TryGet<Transform3D>();
        REQUIRE(cached != nullptr);
        REQUIRE_FALSE(cached->_GetGlobalPositionCacheDirtyFlag());
        REQUIRE_FALSE(cached->_GetGlobalScaleCacheDirtyFlag());
        REQUIRE_FALSE(cached->_GetGlobalRotationCacheDirtyFlag());

        std::string json = s.Serialize(name, cached);
        CHECK_FALSE(Contains(json, "Cache"));

        duin::Entity dst = w.Entity("Dst");
        s.Deserialize(dst, name, nullptr, json);
        const Transform3D *out = dst.TryGet<Transform3D>();
        REQUIRE(out != nullptr);
        CHECK(out->_GetGlobalPositionCacheDirtyFlag());
        CHECK(out->_GetGlobalScaleCacheDirtyFlag());
        CHECK(out->_GetGlobalRotationCacheDirtyFlag());
        CHECK(Near(duin::transform::GetGlobalPosition(dst), Vector3(1.0f, 2.0f, 3.0f)));
    }

    TEST_CASE("Blocks in the .pscn scene format deserialize")
    {
        duin::World w;
        duin::ComponentSerializer s;
        std::string txName = Registered<Transform3D>(w, s);
        std::string velName = Registered<Velocity3D>(w, s);
        duin::Entity e = w.Entity("Player");

        // Copied from ExampleProjects/DuinFPS/data/playerScene.pscn.
        s.Deserialize(e, txName, nullptr, R"({
            "type": "Transform3D",
            "position": {"type": "Vector3Impl", "x": 0.0, "y": 1.0, "z": 5.0},
            "scale":    {"type": "Vector3Impl", "x": 1.0, "y": 1.0, "z": 1.0},
            "rotation": {"type": "Vector4Impl", "x": 0.0, "y": 0.0, "z": 0.0, "w": 1.0}
        })");
        s.Deserialize(e, velName, nullptr, R"({
            "type": "Velocity3D",
            "value": {"type": "Vector3Impl", "x": 0.0, "y": 2.5485321318574616e-13, "z": 2.2841164968494522e-43}
        })");

        const Transform3D *tx = e.TryGet<Transform3D>();
        REQUIRE(tx != nullptr);
        CHECK(Near(tx->GetPosition(), Vector3(0.0f, 1.0f, 5.0f)));
        CHECK(Near(tx->GetScale(), Vector3(1.0f, 1.0f, 1.0f)));
        CHECK(Near(tx->GetRotation(), duin::QuaternionIdentity()));

        const Velocity3D *vel = e.TryGet<Velocity3D>();
        REQUIRE(vel != nullptr);
        CHECK(Near(vel->value, Vector3(0.0f, 0.0f, 0.0f)));
    }

    TEST_CASE("Old Impl type names and fields add nothing")
    {
        duin::World w;
        duin::ComponentSerializer s;
        std::string velName = Registered<Velocity3D>(w, s);
        Registered<Transform3D>(w, s);
        duin::Entity e = w.Entity("Old");

        s.Deserialize(e, "Transform3DImpl", nullptr,
                      R"({"type":"Transform3DImpl","pos":{"x":0.0,"y":0.0,"z":0.0},"scale":{"x":1.0,"y":1.0,"z":1.0},"rot":{"x":0.0,"y":0.0,"z":0.0,"w":1.0}})");
        s.Deserialize(e, "Velocity3DImpl", nullptr, R"({"type":"Velocity3DImpl","v":{"x":1.0,"y":2.0,"z":3.0}})");
        // Right name, old field name.
        s.Deserialize(e, velName, nullptr, R"({"type":"Velocity3D","v":{"x":1.0,"y":2.0,"z":3.0}})");

        CHECK_FALSE(e.Has<Transform3D>());
        CHECK_FALSE(e.Has<Velocity3D>());
    }

    TEST_CASE("Transform2D tag through the serializer")
    {
        duin::World w;
        duin::ComponentSerializer s;
        std::string name = Registered<Transform2D>(w, s);

        std::string json = s.Serialize(name, nullptr);
        CHECK(Norm(json) == Norm(R"({"type":"Transform2D"})"));

        duin::Entity e = w.Entity("Tagged");
        s.Deserialize(e, name, nullptr, json);
        CHECK(e.Has<Transform2D>());
    }
}

#undef DATA_COMPONENTS

} // namespace TestECSComponentsReflection
