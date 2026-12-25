#pragma once
#include <flecs.h>
#include <rfl.hpp>
#include <rfl/json.hpp>
#include <rfl/type_name_t.hpp>
#include <unordered_map>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "./DECS/Entity.h"
#include "Duin/Core/Debug/DNLog.h"

namespace duin
{
class ComponentSerializer
{
  public:
    using SerializeFn = std::function<std::string(const void *component_ptr)>;
    using DeserializeFn = std::function<bool(Entity e, const std::string &json)>;
    using DeserializeAddFn = std::function<void(Entity e, const std::string &type)>;
    using DeserializeRemoveFn = std::function<void(Entity e, const std::string &type)>;

    static ComponentSerializer &Get();

    template <typename T>
    void RegisterComponent(flecs::world &world, flecs::entity typeEntity)
    {
        std::string typeName = static_cast<std::string>(typeEntity.name());

        // Prevent duplicate registration
        if (typeAliases_.contains(typeName))
        {
            return;
        }

        // Register type alias for types with ReflectionType (like Transform3D -> Transform3DImpl)
        if constexpr (requires { typename T::ReflectionType; })
        {
            std::string fullReflectionTypeName = rfl::type_name_t<typename T::ReflectionType>().str();

            // Extract unqualified name (e.g., "duin::ECSComponent::Velocity2D::Velocity2DImpl" -> "Velocity2DImpl")
            std::string unqualifiedName = fullReflectionTypeName;
            size_t lastColonPos = fullReflectionTypeName.find_last_of(':');
            if (lastColonPos != std::string::npos)
            {
                unqualifiedName = fullReflectionTypeName.substr(lastColonPos + 1);
            }

            typeAliases_[unqualifiedName] = typeName;
            // DN_CORE_INFO("Registered type alias: {} -> {}", unqualifiedName, typeName);
        }

        // Serialize function
        serializers_[typeName] = [](const void *ptr) -> std::string {
            if (ptr == nullptr) /* Tag */
            {
                const T tag{};
                return rfl::json::write<rfl::AddStructName<"type">>(tag);
            }
            else /* Component */
            {
                const T *typed_ptr = static_cast<const T *>(ptr);
                return rfl::json::write<rfl::AddStructName<"type">>(*typed_ptr);
            }
        };

        // PlainDeserialize function - simply adds component type, does not set data
        plainDeserializers_[typeName] = [](Entity e, const std::string &type) { e.Add<T>(); };

        // Full Deserialize function
        bool isTag = ecs_id_is_tag(world.c_ptr(), typeEntity.raw_id());
        if (isTag)
        {
            deserializers_[typeName] = [](Entity e, const std::string &json) {
                e.Add<T>();
                return true;
            };
        }
        else /* Component */
        {
            // Check if T has ReflectionType (uses the reflection pattern)
            if constexpr (requires { typename T::ReflectionType; })
            {
                deserializers_[typeName] = [](Entity e, const std::string &json) {
                    // Deserialize the ReflectionType (e.g., Transform3DImpl)
                    auto result = rfl::json::read<typename T::ReflectionType>(json);
                    if (!result)
                    {
                        return false;
                    }

                    // Construct T from ReflectionType using T(const ReflectionType&) constructor
                    T component(result.value());
                    e.Set<T>(component);
                    return true;
                };
            }
            else
            {
                deserializers_[typeName] = [](Entity e, const std::string &json) {
                    auto result = rfl::json::read<T>(json);
                    if (!result)
                    {
                        return false;
                    }

                    e.Set<T>(result.value());
                    return true;
                };
            }
        }

        // Removal function
        remove_[typeName] = [](Entity e, const std::string &typeName) { e.Remove<T>(); };
    }

    /**
     * @brief Register T using its component entity.
     * @code
     * serializer.RegisterComponent<Velocity3D>(world.Component<Velocity3D>());
     * @endcode
     */
    template <typename T>
    void RegisterComponent(const Entity &typeEntity)
    {
        flecs::entity fe = typeEntity.GetFlecsEntity();
        flecs::world fw = fe.world();
        RegisterComponent<T>(fw, fe);
    }

    bool IsRegistered(const std::string &typeName) const;
    std::vector<std::string> GetAllComponents();

    std::optional<std::string> Serialize(const std::string &typeName, const void *componentPtr) const;
    /** @brief Returns false, leaving the entity unchanged, if the type is unknown or the JSON does not match it. */
    bool Deserialize(Entity e, const std::string &typeName, const std::string &json);

    bool SetComponentByString(Entity e, const std::string &typeName);
    bool RemoveComponentByString(Entity e, const std::string &typeName);
    void ForComponent(
        Entity e, const std::string &typeName, std::function<void(Entity e, const std::string &resolvedTypeName)> fn);

  private:
    // Maps an aliased type name (e.g., "Transform3DImpl") to its component name; other names are returned unchanged
    std::string ResolveTypeName(const std::string &typeName) const;

    std::unordered_map<std::string, SerializeFn> serializers_;
    std::unordered_map<std::string, DeserializeFn> deserializers_;
    std::unordered_map<std::string, DeserializeAddFn> plainDeserializers_;
    std::unordered_map<std::string, DeserializeRemoveFn> remove_;
    std::unordered_map<std::string, std::string> typeAliases_; // Maps reflection type name to component name
};

} // namespace duin