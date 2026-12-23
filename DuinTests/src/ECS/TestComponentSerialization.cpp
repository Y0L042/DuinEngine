#include <doctest.h>
#include <Duin/ECS/DECS/World.h>
#include <Duin/ECS/DECS/Entity.h>
#include <Duin/ECS/ComponentSerializer.h>
#include <Duin/ECS/ECSComponents.h>
#include <Duin/Core/Maths/DuinMaths.h>
#include <string>

namespace TestComponentSerialization
{
using duin::Vector2;
using duin::Vector3;
using duin::ECSComponent::Position2D;
using duin::ECSComponent::Transform3D;
using duin::ECSComponent::Velocity3D;

static bool Contains(const std::string &s, const std::string &needle)
{
    return s.find(needle) != std::string::npos;
}

/** Serialize T from src, deserialize into dst, and return the JSON. */
template <typename T>
static std::string RoundTrip(duin::World &w, duin::Entity src, duin::Entity dst)
{
    std::string name = w.Component<T>().GetName();
    auto &serializer = duin::ComponentSerializer::Get();
    std::string json = serializer.Serialize(name, src.TryGet<T>());
    serializer.Deserialize(dst, name, nullptr, json);
    return json;
}

TEST_SUITE("ECSComponents - Serialization")
{
    TEST_CASE("Velocity3D round-trips through ComponentSerializer")
    {
        duin::World w;
        duin::Entity src = w.Entity("Src");
        duin::Entity dst = w.Entity("Dst");
        src.Set<Velocity3D>(Velocity3D::FromFloats(1.0f, 2.0f, 3.0f));

        std::string json = RoundTrip<Velocity3D>(w, src, dst);

        CHECK(Contains(json, "\"value\""));
        const Velocity3D *v = dst.TryGet<Velocity3D>();
        REQUIRE(v != nullptr);
        CHECK(v->value.x == doctest::Approx(1.0f));
        CHECK(v->value.y == doctest::Approx(2.0f));
        CHECK(v->value.z == doctest::Approx(3.0f));
    }

    TEST_CASE("Position2D round-trips through ComponentSerializer")
    {
        duin::World w;
        duin::Entity src = w.Entity("Src");
        duin::Entity dst = w.Entity("Dst");
        src.Set<Position2D>(Position2D::FromFloats(4.0f, -5.0f));

        RoundTrip<Position2D>(w, src, dst);

        const Position2D *p = dst.TryGet<Position2D>();
        REQUIRE(p != nullptr);
        CHECK(p->value.x == doctest::Approx(4.0f));
        CHECK(p->value.y == doctest::Approx(-5.0f));
    }

    TEST_CASE("Transform3D round-trips without its cache, and loads dirty")
    {
        duin::World w;
        duin::Entity src = w.Entity("Src");
        duin::Entity dst = w.Entity("Dst");

        Transform3D tx = Transform3D::FromPositionScaleRotation(
            Vector3(1.0f, 2.0f, 3.0f), Vector3(2.0f, 2.0f, 2.0f), duin::QuaternionIdentity());
        tx._UpdateGlobalPositionCache(Vector3(9.0f, 9.0f, 9.0f));
        tx._UpdateGlobalScaleCache(Vector3(9.0f, 9.0f, 9.0f));
        tx._UpdateGlobalRotationCache(duin::QuaternionIdentity());
        src.Set<Transform3D>(tx);

        std::string json = RoundTrip<Transform3D>(w, src, dst);

        CHECK(Contains(json, "\"position\""));
        CHECK(Contains(json, "\"scale\""));
        CHECK(Contains(json, "\"rotation\""));
        CHECK_FALSE(Contains(json, "Cache"));

        const Transform3D *out = dst.TryGet<Transform3D>();
        REQUIRE(out != nullptr);
        CHECK(out->GetPosition().x == doctest::Approx(1.0f));
        CHECK(out->GetPosition().y == doctest::Approx(2.0f));
        CHECK(out->GetPosition().z == doctest::Approx(3.0f));
        CHECK(out->GetScale().x == doctest::Approx(2.0f));
        CHECK(out->_GetGlobalPositionCacheDirtyFlag());
        CHECK(out->_GetGlobalScaleCacheDirtyFlag());
        CHECK(out->_GetGlobalRotationCacheDirtyFlag());
    }

    TEST_CASE("Default-constructed components keep their defaults")
    {
        Transform3D tx{};
        CHECK(tx.GetScale().x == doctest::Approx(1.0f));
        CHECK(tx.GetRotation().w == doctest::Approx(1.0f));
        CHECK(tx._GetGlobalPositionCacheDirtyFlag());

        Velocity3D v{};
        CHECK(v.value.x == doctest::Approx(0.0f));
    }
}
} // namespace TestComponentSerialization
