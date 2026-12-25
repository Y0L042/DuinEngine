#include "PackedSceneSandbox.h"

#include <Duin/ECS/DECS/DECS.h>
#include <Duin/ECS/ECSComponents.h>

#include <rapidjson/document.h>
#include <rapidjson/writer.h>
#include <rapidjson/stringbuffer.h>

#include <rfl/json.hpp>
#include <rfl.hpp>

struct Health
{
    float health = 0.0f;
    std::optional<float> powerArmour = 0.0f;
    float armour = 0.0f;
    bool canRespawn = false;
    rfl::ExtraFields<rfl::Generic> extra_fields;
};

void BasicRJSONTest();
void BasicReflectCPPTest();
void BasicECSWorld();
void HierarchyECSWorld();

PackedSceneSandbox::PackedSceneSandbox(duin::GameStateMachine &sm) : duin::GameState(sm)
{
}

PackedSceneSandbox::~PackedSceneSandbox()
{
}

void PackedSceneSandbox::Enter()
{
    Tests();
}

void PackedSceneSandbox::OnEvent(duin::Event e)
{
}

void PackedSceneSandbox::Update(double delta)
{
}

void PackedSceneSandbox::PhysicsUpdate(double delta)
{
}

void PackedSceneSandbox::Draw()
{
}

void PackedSceneSandbox::DrawUI()
{
}

void PackedSceneSandbox::Exit()
{
}

void PackedSceneSandbox::SetPause()
{
}

void PackedSceneSandbox::SetUnpause()
{
}

void PackedSceneSandbox::Tests()
{
    // BasicRJSONTest();
    // BasicReflectCPPTest();
    // BasicECSWorld();
    HierarchyECSWorld();
}

void BasicRJSONTest()
{
    // 1. Parse a JSON string into DOM.
    const char *json = "{\"project\":\"rapidjson\",\"stars\":10}";
    rapidjson::Document d;
    d.Parse(json);

    // 2. Modify it by DOM.
    rapidjson::Value &s = d["stars"];
    s.SetInt(s.GetInt() + 1);

    // 3. Stringify the DOM
    rapidjson::StringBuffer buffer;
    rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
    d.Accept(writer);

    // Output {"project":"rapidjson","stars":11}
    DN_DEBUG(buffer.GetString());
}

void BasicReflectCPPTest()
{
    const auto playerHealth = Health{.health = 10.1f, .armour = 2.5f, .canRespawn = false};

    // We can now write into and read from a JSON string.
    const std::string json_string = rfl::json::write(playerHealth);
    DN_DEBUG("Health JSON {}", json_string);
    auto player2Health = rfl::json::read<Health>(json_string).value();
    DN_DEBUG("Player2Health: {}", rfl::json::write(player2Health));
    // std::string readHealth = "{\"health\":10.100000381469727,\"armour\":2.5,\"canRespawn\":false}";
    std::string readHealth = "{\"health\":10.100000381469727,\"powerArmour\":100.5,\"canRespawn\":false}";
    auto player3Health = rfl::json::read<Health, rfl::DefaultIfMissing>(readHealth).value();
    DN_DEBUG("Player3Health: {}", rfl::json::write(player3Health));
}

void BasicECSWorld()
{
    duin::World world;

    duin::Entity e1 =
        world.Entity("e1")
            .Add<Health>(Health{.health = 10.0f, .powerArmour = 100.0f, .armour = 20.0f, .canRespawn = false})
            .Add<duin::ECSComponent::Transform3D>(
                duin::ECSComponent::Transform3D::FromPositionRotation(duin::Vector3Zero(), duin::QuaternionIdentity()));

    auto &serializer = duin::ComponentSerializer::Get();

    world.IterateChildren([&](duin::Entity &child) {
        DN_INFO("Entity: {}", child.GetID());
        child.ForEachComponent([&serializer, &child](duin::Entity::ID &id) {
            if (!id.IsEntity())
                return;

            duin::Entity cmp = id.GetEntity();
            DN_INFO("\tCMP: [{}] {}", cmp.GetID(), cmp.GetName());

            if (!cmp.IsTag() && serializer.IsRegistered(cmp.GetName()))
            {
                DN_INFO("\tCMP Values: {}", serializer.Serialize(cmp.GetName(), child.Get(cmp)).value_or("{}"));
            }
        });
    });

    e1.Clear();

    std::string json =
        R"({"type":"Transform3D","position":{"type":"Vector3","x":0.0,"y":0.0,"z":0.0},"scale":{"type":"Vector3","x":1.0,"y":1.0,"z":1.0},"rotation":{"type":"Vector4","x":0.0,"y":0.0,"z":0.0,"w":1.0}})";

    serializer.Deserialize(e1, "Transform3D", json);

    world.IterateChildren([&](duin::Entity &child) {
        DN_INFO("Entity: {}", child.GetID());
        child.ForEachComponent([&serializer, &child](duin::Entity::ID &id) {
            if (!id.IsEntity())
                return;

            duin::Entity cmp = id.GetEntity();
            DN_INFO("\tCMP: [{}] {}", cmp.GetID(), cmp.GetName());
            DN_INFO("\tCMP Values: {}", serializer.Serialize(cmp.GetName(), child.Get(cmp)).value_or("{}"));
        });
    });
}

void HierarchyECSWorld()
{
    // ParentA
    // |- ChildA1
    // |  |- GrandchildA1a
    // |  |  |- GreatGrandchildA1a1
    // |  |  |  `- GreatGreatGrandchildA1a1a
    // |  |  `- GreatGrandchildA1a2
    // |  `- GrandchildA1b
    // |- ChildA2
    // |  `- GrandchildA2a
    // `- ChildA3
    // ParentB
    // |- ChildB1
    // |  `- GrandchildB1a
    // |     `- GreatGrandchildB1a1
    // `- ChildB2
    // ParentC (no children)

    duin::World world;

    // Parents
    duin::Entity parentA = world.Entity("ParentA");
    duin::Entity parentB = world.Entity("ParentB");
    duin::Entity parentC = world.Entity("ParentC");

    // Children
    duin::Entity childA1 = world.Entity("ChildA1").ChildOf(parentA);
    duin::Entity childA2 = world.Entity("ChildA2").ChildOf(parentA);
    duin::Entity childA3 = world.Entity("ChildA3").ChildOf(parentA);
    duin::Entity childB1 = world.Entity("ChildB1").ChildOf(parentB);
    duin::Entity childB2 = world.Entity("ChildB2").ChildOf(parentB);

    // Grandchildren
    duin::Entity grandchildA1a = world.Entity("GrandchildA1a").ChildOf(childA1);
    duin::Entity grandchildA1b = world.Entity("GrandchildA1b").ChildOf(childA1);
    duin::Entity grandchildA2a = world.Entity("GrandchildA2a").ChildOf(childA2);
    duin::Entity grandchildB1a = world.Entity("GrandchildB1a").ChildOf(childB1);

    // Great-grandchildren
    duin::Entity greatGrandchildA1a1 = world.Entity("GreatGrandchildA1a1").ChildOf(grandchildA1a);
    duin::Entity greatGrandchildA1a2 = world.Entity("GreatGrandchildA1a2").ChildOf(grandchildA1a);
    duin::Entity greatGrandchildB1a1 = world.Entity("GreatGrandchildB1a1").ChildOf(grandchildB1a);

    // Great-great-grandchildren
    duin::Entity greatGreatGrandchildA1a1a = world.Entity("GreatGreatGrandchildA1a1a").ChildOf(greatGrandchildA1a1);
    world.Entity().ChildOf(greatGreatGrandchildA1a1a);

    DN_INFO("Iterating through all entities:");

    world.Each([&](duin::Entity e) {
        if (duin::Entity::IsBuiltin(e))
            return;
        DN_INFO("Entity: [{}] {}", e.GetID(), e.GetName());
    });
}
