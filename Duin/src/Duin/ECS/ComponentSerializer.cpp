#include "dnpch.h"
#include "ComponentSerializer.h"

duin::ComponentSerializer &duin::ComponentSerializer::Get()
{
    static ComponentSerializer instance;
    return instance;
}

bool duin::ComponentSerializer::IsRegistered(const std::string &typeName) const
{
    return serializers_.find(typeName) != serializers_.end();
}

std::vector<std::string> duin::ComponentSerializer::GetAllComponents()
{
    std::vector<std::string> v;
    for (auto it = serializers_.begin(); it != serializers_.end(); it++)
    {
        v.push_back(it->first);
    }
    return v;
}

std::optional<std::string> duin::ComponentSerializer::Serialize(const std::string &typeName, const void *componentPtr) const
{
    auto it = serializers_.find(typeName);
    if (it != serializers_.end())
    {
        return it->second(componentPtr);
    }
    return std::nullopt;
}

bool duin::ComponentSerializer::Deserialize(Entity e, const std::string &typeName, const std::string &json)
{
    auto it = deserializers_.find(ResolveTypeName(typeName));
    if (it != deserializers_.end())
    {
        return it->second(e, json);
    }
    return false;
}

bool duin::ComponentSerializer::SetComponentByString(Entity e, const std::string &typeName)
{
    const std::string resolvedTypeName = ResolveTypeName(typeName);
    auto it = plainDeserializers_.find(resolvedTypeName);
    if (it != plainDeserializers_.end())
    {
        it->second(e, resolvedTypeName);
        return true;
    }
    return false;
}

bool duin::ComponentSerializer::RemoveComponentByString(Entity e, const std::string &typeName)
{
    const std::string resolvedTypeName = ResolveTypeName(typeName);
    auto it = remove_.find(resolvedTypeName);
    if (it != remove_.end())
    {
        it->second(e, resolvedTypeName);
        return true;
    }
    return false;
}

void duin::ComponentSerializer::ForComponent(
    Entity e, const std::string &typeName, std::function<void(Entity e, const std::string &resolvedTypeName)> fn)
{
    // TODO Generalize for general lambdas
    fn(e, ResolveTypeName(typeName));
}

std::string duin::ComponentSerializer::ResolveTypeName(const std::string &typeName) const
{
    auto it = typeAliases_.find(typeName);
    return it != typeAliases_.end() ? it->second : typeName;
}
