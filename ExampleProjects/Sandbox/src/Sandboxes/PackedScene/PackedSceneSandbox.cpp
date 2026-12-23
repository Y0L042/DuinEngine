#include "PackedSceneSandbox.h"

#include <Duin/ECS/DECS/DECS.h>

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
    BasicECSWorld();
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
    auto &e1 = world.Entity("e1").Add<Health>(
        Health{.health = 10.0f, .powerArmour = 100.0f, .armour = 20.0f, .canRespawn = false});
    world.IterateChildren([&](duin::Entity &child) {
        DN_INFO("ENtitooty: {}", child.GetID());
        child.ForEachComponent([](duin::Entity::ID &id) { 
            if (auto e = id.IsEntity() ? id.GetEntity() : duin::Entity())
            {
                DN_INFO("\tCMP: {}", e.GetID());
                DN_INFO("\tCMP Name: {}", e.GetName());
                //DN_INFO("\tCMP Values: {}", e.)

                
                
            }
        });
    });
}
