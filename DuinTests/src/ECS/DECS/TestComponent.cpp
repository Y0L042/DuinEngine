#include "doctest.h"
#include <Duin/ECS/DECS/World.h>
#include <Duin/ECS/DECS/Entity.h>
#include <Duin/ECS/DECS/Component.h>
#include <string>
#include <vector>

namespace TestComponent
{
struct MetaPoint
{
    float x;
    float y;
};

struct MetaPair
{
    float a;
    float b;
};

struct MetaRanged
{
    float v;
};

struct MetaPlain
{
    float v;
};

TEST_SUITE("Component")
{
    TEST_CASE("Member<M>(name) makes a component serializable")
    {
        duin::World w;
        w.Component<MetaPoint>().Member<float>("x").Member<float>("y");

        std::string json = w.ToJson(MetaPoint{10.0f, 20.0f});
        CHECK(json.find("\"x\":10") != std::string::npos);
        CHECK(json.find("\"y\":20") != std::string::npos);
    }

    TEST_CASE("World::FromJson overlays only the members present")
    {
        duin::World w;
        w.Component<MetaPoint>().Member<float>("x").Member<float>("y");

        MetaPoint p{10.0f, 20.0f};
        CHECK(w.FromJson(p, "{\"y\": 5}"));
        CHECK(p.x == doctest::Approx(10.0f));
        CHECK(p.y == doctest::Approx(5.0f));
    }

    TEST_CASE("Entity SetJson/GetJson on a typed component")
    {
        duin::World w;
        auto point = w.Component<MetaPoint>();
        point.Member<float>("x").Member<float>("y");

        duin::Entity e = w.Entity("Mover");
        e.Set<MetaPoint>(MetaPoint{10.0f, 20.0f});

        // Partial delta: only y changes
        e.SetJson<MetaPoint>("{\"y\": 5}");
        CHECK(e.Get<MetaPoint>().x == doctest::Approx(10.0f));
        CHECK(e.Get<MetaPoint>().y == doctest::Approx(5.0f));

        // By component entity, as a loader that only has the type name would do
        e.SetJson(point, "{\"x\": 1}");
        CHECK(e.Get<MetaPoint>().x == doctest::Approx(1.0f));

        std::string json = e.GetJson<MetaPoint>();
        CHECK(json.find("\"x\":1") != std::string::npos);
        CHECK(json.find("\"y\":5") != std::string::npos);
        CHECK(e.GetJson(point) == json);
    }

    TEST_CASE("SetJson adds the component when missing")
    {
        duin::World w;
        w.Component<MetaPoint>().Member<float>("x").Member<float>("y");

        duin::Entity e = w.Entity();
        CHECK_FALSE(e.Has<MetaPoint>());
        e.SetJson<MetaPoint>("{\"x\": 3, \"y\": 4}");
        REQUIRE(e.Has<MetaPoint>());
        CHECK(e.Get<MetaPoint>().x == doctest::Approx(3.0f));
        CHECK(e.Get<MetaPoint>().y == doctest::Approx(4.0f));
    }

    TEST_CASE("GetJson is empty when the entity lacks the component")
    {
        duin::World w;
        w.Component<MetaPoint>().Member<float>("x").Member<float>("y");

        duin::Entity e = w.Entity();
        CHECK(e.GetJson<MetaPoint>().empty());
    }

    TEST_CASE("Member(&T::field, name) uses the member's offset")
    {
        duin::World w;
        auto pair = w.Component<MetaPair>();
        pair.Member(&MetaPair::b, "b"); // offset 4, not 0

        std::vector<duin::ComponentMember> members = pair.GetMembers();
        REQUIRE(members.size() == 1);
        CHECK(members[0].name == "b");
        CHECK(members[0].offset == static_cast<int32_t>(sizeof(float)));

        std::string json = w.ToJson(MetaPair{1.0f, 2.0f});
        CHECK(json.find("\"b\":2") != std::string::npos);
        CHECK(json.find("\"a\"") == std::string::npos);
    }

    TEST_CASE("GetMembers lists members in order with their types")
    {
        duin::World w;
        auto point = w.Component<MetaPoint>();
        point.Member<float>("x").Member<float>("y");

        CHECK(point.HasMembers());
        std::vector<duin::ComponentMember> members = point.GetMembers();
        REQUIRE(members.size() == 2);
        CHECK(members[0].name == "x");
        CHECK(members[1].name == "y");
        CHECK(members[0].offset == 0);
        CHECK(members[1].offset == static_cast<int32_t>(sizeof(float)));
        CHECK(members[0].type.IsValid());
        CHECK(members[0].type == members[1].type);
    }

    TEST_CASE("A component without Member() has no members")
    {
        duin::World w;
        auto plain = w.Component<MetaPlain>();
        CHECK_FALSE(plain.HasMembers());
        CHECK(plain.GetMembers().empty());
    }

    TEST_CASE("Range/WarningRange/ErrorRange apply to the last added member")
    {
        duin::World w;
        auto ranged = w.Component<MetaRanged>();
        ranged.Member<float>("v").Range(0.0, 1.0).WarningRange(0.1, 0.9).ErrorRange(0.05, 0.95);

        std::vector<duin::ComponentMember> members = ranged.GetMembers();
        REQUIRE(members.size() == 1);
        CHECK(members[0].range.min == doctest::Approx(0.0));
        CHECK(members[0].range.max == doctest::Approx(1.0));
        CHECK(members[0].warningRange.min == doctest::Approx(0.1));
        CHECK(members[0].warningRange.max == doctest::Approx(0.9));
        CHECK(members[0].errorRange.min == doctest::Approx(0.05));
        CHECK(members[0].errorRange.max == doctest::Approx(0.95));
    }

    TEST_CASE("Runtime component: World::Component(name) + Member + SetJson")
    {
        duin::World w;
        duin::UntypedComponent health = w.Component("RtHealth");
        health.Member<float>("hp").Member<int32_t>("lives");
        CHECK(health.IsValid());
        CHECK(health.GetName() == "RtHealth");
        CHECK(w.Component("RtHealth") == health); // finds the existing one

        duin::Entity e = w.Entity("Player");
        e.SetJson(health, "{\"hp\": 75, \"lives\": 3}");
        REQUIRE(e.Has(health));

        const float *hp = static_cast<const float *>(e.Get(health));
        REQUIRE(hp != nullptr);
        CHECK(*hp == doctest::Approx(75.0f));

        std::string json = e.GetJson(health);
        CHECK(json.find("\"hp\":75") != std::string::npos);
        CHECK(json.find("\"lives\":3") != std::string::npos);
    }

    TEST_CASE("Runtime enum: Constant(name, value)")
    {
        duin::World w;
        duin::UntypedComponent color = w.Component("RtColor");
        color.Constant("Red", 0).Constant("Green", 1);

        int32_t value = 1;
        CHECK(w.ToJson(color, &value).find("Green") != std::string::npos);

        CHECK(w.FromJson(color, &value, "\"Red\""));
        CHECK(value == 0);
    }

    TEST_CASE("Component<T> is still usable as an Entity")
    {
        duin::World w;
        auto point = w.Component<MetaPoint>();
        duin::Entity asEntity = w.Component<MetaPoint>();
        CHECK(asEntity.IsValid());
        CHECK(asEntity == point);
        CHECK(asEntity.GetID() == w.IDIfRegistered<MetaPoint>().GetID());
    }
}
} // namespace TestComponent
