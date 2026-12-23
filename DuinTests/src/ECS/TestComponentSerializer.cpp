// Tests for duin::ComponentSerializer (Duin/ECS/ComponentSerializer.h).
// Every case uses a local ComponentSerializer instance, not the process-wide Get() singleton.

#include <doctest.h>
#include <rfl.hpp>
#include <Duin/ECS/DECS/World.h>
#include <Duin/ECS/DECS/Entity.h>
#include <Duin/ECS/ComponentSerializer.h>
#include <Duin/IO/JSONValue.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace TestComponentSerializer
{

// ---- Test component types (unique short names, prefix CS) ----

struct CSPlain
{
    int a = 0;
    float b = 0.0f;
    std::string c;
};

struct CSNested
{
    CSPlain inner;
    std::vector<int> list;
};

struct CSTag
{
};

struct CSOther
{
    int x = 0;
};

/** Uses the ReflectionType pattern, so the serializer's alias path stays covered. */
struct CSReflected
{
    int a = 0;
    std::string label;

    struct CSReflectedImpl
    {
        int a;
        std::string label;
    };
    using ReflectionType = CSReflectedImpl;

    CSReflected() = default;
    CSReflected(const ReflectionType &impl) : a(impl.a), label(impl.label)
    {
    }
    ReflectionType reflection() const
    {
        return CSReflectedImpl{a, label};
    }
};

// ---- Helpers ----

static std::string Norm(const std::string &json)
{
    return duin::JSONValue::Parse(json).Write();
}

template <typename T>
static std::string Registered(duin::World &w, duin::ComponentSerializer &s)
{
    duin::Component<T> c = w.Component<T>();
    s.RegisterComponent<T>(c);
    return c.GetName();
}

static std::vector<std::string> Sorted(std::vector<std::string> v)
{
    std::sort(v.begin(), v.end());
    return v;
}

static CSPlain MakePlain(int a, float b, const std::string &c)
{
    return CSPlain{.a = a, .b = b, .c = c};
}

static bool Same(const CSPlain &x, const CSPlain &y)
{
    return x.a == y.a && std::fabs(x.b - y.b) < 1e-5f && x.c == y.c;
}

// ===================== Registration =====================

TEST_SUITE("ComponentSerializer - Registration")
{
    TEST_CASE("IsRegistered is false before and true after registration")
    {
        duin::World w;
        duin::ComponentSerializer s;
        CHECK_FALSE(s.IsRegistered("CSPlain"));

        Registered<CSPlain>(w, s);
        CHECK(s.IsRegistered("CSPlain"));
        CHECK_FALSE(s.IsRegistered("CSNested"));
    }

    TEST_CASE("The registered name is the short type name")
    {
        duin::World w;
        duin::ComponentSerializer s;
        CHECK(Registered<CSPlain>(w, s) == "CSPlain");
        CHECK(Registered<CSTag>(w, s) == "CSTag");
        CHECK(Registered<CSReflected>(w, s) == "CSReflected");
    }

    TEST_CASE("Instances are isolated from each other")
    {
        duin::World w;
        duin::ComponentSerializer s1;
        duin::ComponentSerializer s2;
        Registered<CSPlain>(w, s1);

        CHECK(s1.IsRegistered("CSPlain"));
        CHECK_FALSE(s2.IsRegistered("CSPlain"));
        CHECK(s2.GetAllComponents().empty());
        CHECK(s2.Serialize("CSPlain", nullptr) == "{}");
    }

    TEST_CASE("Registering twice is harmless")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);
        Registered<CSPlain>(w, s);

        std::vector<std::string> all = s.GetAllComponents();
        CHECK(std::count(all.begin(), all.end(), "CSPlain") == 1);

        duin::Entity e = w.Entity("E");
        s.Deserialize(e, "CSPlain", nullptr, R"({"type":"CSPlain","a":1,"b":2.0,"c":"x"})");
        REQUIRE(e.Has<CSPlain>());
        CHECK(Same(*e.TryGet<CSPlain>(), MakePlain(1, 2.0f, "x")));
    }

    TEST_CASE("Registering from two worlds keeps one entry")
    {
        duin::World w1;
        duin::World w2;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w1, s);
        Registered<CSPlain>(w2, s);
        CHECK(s.GetAllComponents() == std::vector<std::string>{"CSPlain"});
    }

    TEST_CASE("GetAllComponents lists exactly the registered names")
    {
        duin::World w;
        duin::ComponentSerializer s;
        CHECK(s.GetAllComponents().empty());

        Registered<CSPlain>(w, s);
        Registered<CSNested>(w, s);
        Registered<CSTag>(w, s);
        Registered<CSReflected>(w, s);

        // Aliases (CSReflectedImpl) are not listed; only real component names.
        CHECK(Sorted(s.GetAllComponents()) ==
              Sorted({"CSPlain", "CSNested", "CSTag", "CSReflected"}));
    }
}

// ===================== Serialize =====================

TEST_SUITE("ComponentSerializer - Serialize")
{
    TEST_CASE("Plain component JSON")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        CSPlain value = MakePlain(3, 2.5f, "hi");
        CHECK(Norm(s.Serialize("CSPlain", &value)) == Norm(R"({"type":"CSPlain","a":3,"b":2.5,"c":"hi"})"));
    }

    TEST_CASE("Nested component JSON names the nested struct too")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSNested>(w, s);

        CSNested value{.inner = MakePlain(1, 0.5f, "in"), .list = {1, 2, 3}};
        CHECK(Norm(s.Serialize("CSNested", &value)) ==
              Norm(R"({"type":"CSNested","inner":{"type":"CSPlain","a":1,"b":0.5,"c":"in"},"list":[1,2,3]})"));
    }

    TEST_CASE("Serializing a component read from an entity")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity e = w.Entity("E");
        e.Set<CSPlain>(MakePlain(7, 1.0f, "e"));
        CHECK(Norm(s.Serialize("CSPlain", e.TryGet<CSPlain>())) ==
              Norm(R"({"type":"CSPlain","a":7,"b":1.0,"c":"e"})"));
    }

    TEST_CASE("Unknown type name returns {}")
    {
        duin::ComponentSerializer s;
        CSPlain value{};
        CHECK(s.Serialize("CSPlain", &value) == "{}");
        CHECK(s.Serialize("", nullptr) == "{}");
    }

    TEST_CASE("nullptr for a tag writes only its type")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSTag>(w, s);
        CHECK(Norm(s.Serialize("CSTag", nullptr)) == Norm(R"({"type":"CSTag"})"));
    }

    TEST_CASE("nullptr for a data component writes the default-constructed value")
    {
        // Current behaviour: the nullptr ("tag") branch serializes T{} for any T.
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);
        CHECK(Norm(s.Serialize("CSPlain", nullptr)) == Norm(R"({"type":"CSPlain","a":0,"b":0.0,"c":""})"));
    }

    TEST_CASE("A ReflectionType component writes its Impl form")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSReflected>(w, s);

        CSReflected value;
        value.a = 5;
        value.label = "r";
        CHECK(Norm(s.Serialize("CSReflected", &value)) == Norm(R"({"type":"CSReflectedImpl","a":5,"label":"r"})"));
    }
}

// ===================== Deserialize =====================

TEST_SUITE("ComponentSerializer - Deserialize")
{
    TEST_CASE("Adds the component with its values")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity e = w.Entity("E");
        s.Deserialize(e, "CSPlain", nullptr, R"({"type":"CSPlain","a":4,"b":1.5,"c":"ok"})");
        REQUIRE(e.Has<CSPlain>());
        CHECK(Same(*e.TryGet<CSPlain>(), MakePlain(4, 1.5f, "ok")));
    }

    TEST_CASE("Nested values and containers")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSNested>(w, s);

        duin::Entity e = w.Entity("E");
        s.Deserialize(e, "CSNested", nullptr,
                      R"({"type":"CSNested","inner":{"type":"CSPlain","a":1,"b":0.5,"c":"in"},"list":[4,5]})");
        const CSNested *n = e.TryGet<CSNested>();
        REQUIRE(n != nullptr);
        CHECK(Same(n->inner, MakePlain(1, 0.5f, "in")));
        CHECK(n->list == std::vector<int>{4, 5});
    }

    TEST_CASE("Overwrites an existing component")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity e = w.Entity("E");
        e.Set<CSPlain>(MakePlain(1, 1.0f, "old"));
        s.Deserialize(e, "CSPlain", nullptr, R"({"type":"CSPlain","a":2,"b":2.0,"c":"new"})");
        CHECK(Same(*e.TryGet<CSPlain>(), MakePlain(2, 2.0f, "new")));
    }

    TEST_CASE("Unknown type name is a no-op")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity e = w.Entity("E");
        s.Deserialize(e, "NoSuchComponent", nullptr, R"({"type":"NoSuchComponent","a":1})");
        CHECK_FALSE(e.Has<CSPlain>());
    }

    TEST_CASE("Malformed JSON is a no-op")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity fresh = w.Entity("Fresh");
        s.Deserialize(fresh, "CSPlain", nullptr, R"({"a": 1,)");
        CHECK_FALSE(fresh.Has<CSPlain>());

        duin::Entity existing = w.Entity("Existing");
        existing.Set<CSPlain>(MakePlain(9, 9.0f, "keep"));
        s.Deserialize(existing, "CSPlain", nullptr, "not json");
        CHECK(Same(*existing.TryGet<CSPlain>(), MakePlain(9, 9.0f, "keep")));
    }

    TEST_CASE("Missing or wrongly typed fields are a no-op")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity e = w.Entity("E");
        s.Deserialize(e, "CSPlain", nullptr, R"({"type":"CSPlain","a":1})");
        CHECK_FALSE(e.Has<CSPlain>());

        s.Deserialize(e, "CSPlain", nullptr, R"({"type":"CSPlain","a":"one","b":1.0,"c":"x"})");
        CHECK_FALSE(e.Has<CSPlain>());
    }

    TEST_CASE("A tag is added whatever the JSON")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSTag>(w, s);

        duin::Entity a = w.Entity("A");
        s.Deserialize(a, "CSTag", nullptr, R"({"type":"CSTag"})");
        CHECK(a.Has<CSTag>());

        duin::Entity b = w.Entity("B");
        s.Deserialize(b, "CSTag", nullptr, "garbage");
        CHECK(b.Has<CSTag>());
    }

    TEST_CASE("A ReflectionType component reads by its name and by its Impl alias")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSReflected>(w, s);

        duin::Entity byName = w.Entity("ByName");
        s.Deserialize(byName, "CSReflected", nullptr, R"({"type":"CSReflectedImpl","a":1,"label":"n"})");
        REQUIRE(byName.Has<CSReflected>());
        CHECK(byName.TryGet<CSReflected>()->a == 1);
        CHECK(byName.TryGet<CSReflected>()->label == "n");

        duin::Entity byAlias = w.Entity("ByAlias");
        s.Deserialize(byAlias, "CSReflectedImpl", nullptr, R"({"type":"CSReflectedImpl","a":2,"label":"a"})");
        REQUIRE(byAlias.Has<CSReflected>());
        CHECK(byAlias.TryGet<CSReflected>()->a == 2);
        CHECK(byAlias.TryGet<CSReflected>()->label == "a");
    }

    TEST_CASE("The componentPtr argument is ignored")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        CSPlain dummy = MakePlain(-1, -1.0f, "dummy");
        duin::Entity e = w.Entity("E");
        s.Deserialize(e, "CSPlain", &dummy, R"({"type":"CSPlain","a":3,"b":3.0,"c":"set"})");

        CHECK(Same(dummy, MakePlain(-1, -1.0f, "dummy")));
        REQUIRE(e.Has<CSPlain>());
        CHECK(Same(*e.TryGet<CSPlain>(), MakePlain(3, 3.0f, "set")));
    }
}

// ===================== SetComponentByString =====================

TEST_SUITE("ComponentSerializer - SetComponentByString")
{
    TEST_CASE("Adds a default-valued component")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity e = w.Entity("E");
        s.SetComponentByString(e, "CSPlain");
        REQUIRE(e.Has<CSPlain>());
        CHECK(Same(*e.TryGet<CSPlain>(), CSPlain{}));
    }

    TEST_CASE("Adds a tag")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSTag>(w, s);

        duin::Entity e = w.Entity("E");
        s.SetComponentByString(e, "CSTag");
        CHECK(e.Has<CSTag>());
    }

    TEST_CASE("Resolves the Impl alias")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSReflected>(w, s);

        duin::Entity e = w.Entity("E");
        s.SetComponentByString(e, "CSReflectedImpl");
        CHECK(e.Has<CSReflected>());
    }

    TEST_CASE("Unknown name is a no-op")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity e = w.Entity("E");
        s.SetComponentByString(e, "NoSuchComponent");
        CHECK_FALSE(e.Has<CSPlain>());
    }

    TEST_CASE("Does not overwrite an existing value")
    {
        // flecs add<T>() on an entity that already has T keeps the value.
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity e = w.Entity("E");
        e.Set<CSPlain>(MakePlain(5, 5.0f, "kept"));
        s.SetComponentByString(e, "CSPlain");
        CHECK(Same(*e.TryGet<CSPlain>(), MakePlain(5, 5.0f, "kept")));
    }
}

// ===================== RemoveComponentByString =====================

TEST_SUITE("ComponentSerializer - RemoveComponentByString")
{
    TEST_CASE("Removes a component and a tag")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);
        Registered<CSTag>(w, s);

        duin::Entity e = w.Entity("E");
        e.Set<CSPlain>(MakePlain(1, 1.0f, "x"));
        e.Add<CSTag>();

        s.RemoveComponentByString(e, "CSPlain");
        CHECK_FALSE(e.Has<CSPlain>());
        CHECK(e.Has<CSTag>());

        s.RemoveComponentByString(e, "CSTag");
        CHECK_FALSE(e.Has<CSTag>());
    }

    TEST_CASE("Resolves the Impl alias")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSReflected>(w, s);

        duin::Entity e = w.Entity("E");
        e.Set<CSReflected>(CSReflected{});
        s.RemoveComponentByString(e, "CSReflectedImpl");
        CHECK_FALSE(e.Has<CSReflected>());
    }

    TEST_CASE("Unknown name is a no-op")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);

        duin::Entity e = w.Entity("E");
        e.Set<CSPlain>(MakePlain(1, 1.0f, "x"));
        s.RemoveComponentByString(e, "NoSuchComponent");
        CHECK(e.Has<CSPlain>());
    }

    TEST_CASE("Removing a component the entity lacks is a no-op")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);
        Registered<CSOther>(w, s);

        duin::Entity e = w.Entity("E");
        e.Set<CSOther>(CSOther{.x = 3});
        s.RemoveComponentByString(e, "CSPlain");
        CHECK_FALSE(e.Has<CSPlain>());
        REQUIRE(e.Has<CSOther>());
        CHECK(e.TryGet<CSOther>()->x == 3);
    }
}

// ===================== ForComponent =====================

TEST_SUITE("ComponentSerializer - ForComponent")
{
    TEST_CASE("Passes the entity and the resolved name, once")
    {
        duin::World w;
        duin::ComponentSerializer s;
        Registered<CSPlain>(w, s);
        Registered<CSReflected>(w, s);
        duin::Entity e = w.Entity("E");

        struct Call
        {
            int count = 0;
            std::string name;
            bool sameEntity = false;
        };

        auto run = [&](const std::string &typeName) {
            Call call;
            s.ForComponent(e, typeName, [&](duin::Entity got, const std::string &resolved) {
                ++call.count;
                call.name = resolved;
                call.sameEntity = got.GetID() == e.GetID();
            });
            return call;
        };

        Call alias = run("CSReflectedImpl");
        CHECK(alias.count == 1);
        CHECK(alias.name == "CSReflected");
        CHECK(alias.sameEntity);

        Call plain = run("CSPlain");
        CHECK(plain.count == 1);
        CHECK(plain.name == "CSPlain");
        CHECK(plain.sameEntity);

        Call unknown = run("NoSuchComponent");
        CHECK(unknown.count == 1);
        CHECK(unknown.name == "NoSuchComponent");
    }
}

// ===================== Round trip =====================

TEST_SUITE("ComponentSerializer - Round trip")
{
    TEST_CASE("Serialize an entity's components and rebuild them in another world")
    {
        duin::ComponentSerializer s;

        duin::World source;
        Registered<CSPlain>(source, s);
        Registered<CSNested>(source, s);
        Registered<CSTag>(source, s);
        Registered<CSReflected>(source, s);

        duin::Entity src = source.Entity("Src");
        src.Set<CSPlain>(MakePlain(1, 1.5f, "plain"));
        src.Set<CSNested>(CSNested{.inner = MakePlain(2, 2.5f, "inner"), .list = {7, 8, 9}});
        src.Add<CSTag>();
        CSReflected reflected;
        reflected.a = 10;
        reflected.label = "refl";
        src.Set<CSReflected>(reflected);

        std::string plainJson = s.Serialize("CSPlain", src.TryGet<CSPlain>());
        std::string nestedJson = s.Serialize("CSNested", src.TryGet<CSNested>());
        std::string tagJson = s.Serialize("CSTag", nullptr);
        std::string reflJson = s.Serialize("CSReflected", src.TryGet<CSReflected>());

        // The serializer's functions are not tied to the world they were registered from.
        duin::World target;
        duin::Entity dst = target.Entity("Dst");
        s.Deserialize(dst, "CSPlain", nullptr, plainJson);
        s.Deserialize(dst, "CSNested", nullptr, nestedJson);
        s.Deserialize(dst, "CSTag", nullptr, tagJson);
        // Scene files store the JSON "type"; for a ReflectionType component that is the Impl name.
        s.Deserialize(dst, duin::JSONValue::Parse(reflJson).GetMember("type").GetString(), nullptr, reflJson);

        REQUIRE(dst.Has<CSPlain>());
        CHECK(Same(*dst.TryGet<CSPlain>(), MakePlain(1, 1.5f, "plain")));

        REQUIRE(dst.Has<CSNested>());
        CHECK(Same(dst.TryGet<CSNested>()->inner, MakePlain(2, 2.5f, "inner")));
        CHECK(dst.TryGet<CSNested>()->list == std::vector<int>{7, 8, 9});

        CHECK(dst.Has<CSTag>());

        REQUIRE(dst.Has<CSReflected>());
        CHECK(dst.TryGet<CSReflected>()->a == 10);
        CHECK(dst.TryGet<CSReflected>()->label == "refl");
    }
}

} // namespace TestComponentSerializer
