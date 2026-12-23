#pragma once

#include <flecs.h>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>
#include "Entity.h"

namespace duin
{

/** @brief Numeric range of a reflected member (min == max == 0 when unset). */
struct MemberRange
{
    double min = 0.0;
    double max = 0.0;
};

/** @brief Reflection data of one member of a component, as registered with Member(). */
struct ComponentMember
{
    std::string name;
    Entity type;         ///< The member's type (a component entity, e.g. the f32 primitive).
    int32_t offset = 0;  ///< Byte offset in the component.
    int32_t count = 0;   ///< Array element count (0 or 1 for a scalar).
    MemberRange range;
    MemberRange warningRange;
    MemberRange errorRange;
};

/**
 * @brief Wrapper around flecs::opaque<T, Elem>: registers an opaque type interface.
 *
 * Mirrors flecs::opaque. flecs registers the interface (ecs_opaque_init) in the
 * builder's destructor, and flecs::opaque is copyable, so each copy would register
 * again. The flecs builder is therefore held in a unique_ptr and this wrapper is
 * move-only: registration happens exactly once, when the last owner is destroyed
 * (same reasoning as SystemBuilder in System.h).
 *
 * @tparam T    The opaque C++ type.
 * @tparam Elem Element type for collection-like opaque types (void otherwise).
 */
template <typename T, typename Elem = void>
class Opaque
{
  public:
    explicit Opaque(flecs::world_t *world) : flecsOpaque_(std::make_unique<flecs::opaque<T, Elem>>(world))
    {
    }

    Opaque(const Opaque &) = delete;
    Opaque &operator=(const Opaque &) = delete;
    Opaque(Opaque &&) noexcept = default;
    Opaque &operator=(Opaque &&) noexcept = default;

    /** @brief Set the type that describes the kind/structure of the opaque type. */
    Opaque &AsType(uint64_t typeId)
    {
        flecsOpaque_->as_type(typeId);
        return *this;
    }

    /** @brief Set the serialize function. */
    Opaque &Serialize(flecs::serialize<T> func)
    {
        flecsOpaque_->serialize(func);
        return *this;
    }

    /** @brief Set the serialize member function. */
    Opaque &SerializeMember(flecs::serialize_member<T> func)
    {
        flecsOpaque_->serialize_member(func);
        return *this;
    }

    /** @brief Set the serialize element function. */
    Opaque &SerializeElement(flecs::serialize_element<T> func)
    {
        flecsOpaque_->serialize_element(func);
        return *this;
    }

    Opaque &AssignBool(void (*func)(T *dst, bool value))
    {
        flecsOpaque_->assign_bool(func);
        return *this;
    }

    Opaque &AssignChar(void (*func)(T *dst, char value))
    {
        flecsOpaque_->assign_char(func);
        return *this;
    }

    Opaque &AssignInt(void (*func)(T *dst, int64_t value))
    {
        flecsOpaque_->assign_int(func);
        return *this;
    }

    Opaque &AssignUint(void (*func)(T *dst, uint64_t value))
    {
        flecsOpaque_->assign_uint(func);
        return *this;
    }

    Opaque &AssignFloat(void (*func)(T *dst, double value))
    {
        flecsOpaque_->assign_float(func);
        return *this;
    }

    Opaque &AssignString(void (*func)(T *dst, const char *value))
    {
        flecsOpaque_->assign_string(func);
        return *this;
    }

    Opaque &AssignEntity(void (*func)(T *dst, ecs_world_t *world, ecs_entity_t entity))
    {
        flecsOpaque_->assign_entity(func);
        return *this;
    }

    Opaque &AssignId(void (*func)(T *dst, ecs_world_t *world, ecs_id_t id))
    {
        flecsOpaque_->assign_id(func);
        return *this;
    }

    Opaque &AssignNull(void (*func)(T *dst))
    {
        flecsOpaque_->assign_null(func);
        return *this;
    }

    /** @brief Clear collection elements. */
    Opaque &Clear(void (*func)(T *dst))
    {
        flecsOpaque_->clear(func);
        return *this;
    }

    /** @brief Ensure and get a collection element. */
    Opaque &EnsureElement(Elem *(*func)(T *dst, size_t elem))
    {
        flecsOpaque_->ensure_element(func);
        return *this;
    }

    /** @brief Ensure and get a member. */
    Opaque &EnsureMember(void *(*func)(T *dst, const char *member))
    {
        flecsOpaque_->ensure_member(func);
        return *this;
    }

    /** @brief Return the number of elements. */
    Opaque &Count(size_t (*func)(const T *dst))
    {
        flecsOpaque_->count(func);
        return *this;
    }

    /** @brief Resize to the given number of elements. */
    Opaque &Resize(void (*func)(T *dst, size_t count))
    {
        flecsOpaque_->resize(func);
        return *this;
    }

  private:
    std::unique_ptr<flecs::opaque<T, Elem>> flecsOpaque_;
};

/**
 * @brief Untyped component: a component entity plus the flecs meta (reflection) API.
 *
 * Mirrors flecs::untyped_component. Returned by World::Component(name) for runtime
 * components that have no C++ type, and the base of Component<T>. Every method
 * forwards to a flecs::untyped_component handle built on the fly (cheap, stateless)
 * and returns *this so calls chain.
 *
 * @code
 * world.Component("ScriptHealth")
 *     .Member<float>("hp").Range(0, 100);
 * @endcode
 */
class UntypedComponent : public Entity
{
  public:
    UntypedComponent() : Entity()
    {
    }

    explicit UntypedComponent(const flecs::entity &entity) : Entity(entity)
    {
    }

    // ========== MEMBERS ==========

    /**
     * @brief Add a member by type id.
     * @param typeId  The member type (component entity id).
     * @param name    Member name.
     * @param count   Array element count (0 for a scalar).
     * @param offset  Byte offset in the struct (SIZE_MAX: computed from member order).
     */
    UntypedComponent &Member(uint64_t typeId, const char *name, int32_t count = 0, size_t offset = SIZE_MAX)
    {
        Flecs().member(typeId, name, count, offset);
        return *this;
    }

    /** @brief Add a member by type id, with a unit. */
    UntypedComponent &Member(
        uint64_t typeId, uint64_t unit, const char *name, int32_t count = 0, size_t offset = SIZE_MAX)
    {
        Flecs().member(typeId, unit, name, count, offset);
        return *this;
    }

    /** @brief Add a member whose type is a component entity. */
    UntypedComponent &Member(const Entity &type, const char *name, int32_t count = 0, size_t offset = SIZE_MAX)
    {
        return Member(type.GetID(), name, count, offset);
    }

    /**
     * @brief Add a member by C++ type.
     * @tparam MemberType The member's C++ type (must itself be registered/reflected for nested structs).
     * @tparam UnitType   Optional unit type.
     */
    template <typename MemberType, typename UnitType = void>
    UntypedComponent &Member(const char *name, int32_t count = 0, size_t offset = SIZE_MAX)
    {
        Flecs().template member<MemberType, UnitType>(name, count, offset);
        return *this;
    }

    /** @brief Add a member by C++ type, with a unit entity. */
    template <typename MemberType>
    UntypedComponent &Member(uint64_t unit, const char *name, int32_t count = 0, size_t offset = SIZE_MAX)
    {
        Flecs().template member<MemberType>(unit, name, count, offset);
        return *this;
    }

    /**
     * @brief Add a member from a pointer-to-member; the offset is computed from the pointer.
     * @code
     * world.Component<Vector2>().Member(&Vector2::x, "x").Member(&Vector2::y, "y");
     * @endcode
     */
    template <typename MemberType, typename ComponentType>
    UntypedComponent &Member(const MemberType ComponentType::*ptr, const char *name, uint64_t unit = 0)
    {
        Flecs().member(ptr, name, unit);
        return *this;
    }

    /** @brief Add a member from a pointer-to-member, with a unit type. */
    template <typename UnitType, typename MemberType, typename ComponentType>
    UntypedComponent &Member(const MemberType ComponentType::*ptr, const char *name)
    {
        Flecs().template member<UnitType>(ptr, name);
        return *this;
    }

    // ========== ENUMS / BITMASKS / ARRAYS ==========

    /** @brief Add an enum constant (marks the component as an enum). */
    template <typename U = int32_t>
    UntypedComponent &Constant(const char *name, U value)
    {
        Flecs().template constant<U>(name, value);
        return *this;
    }

    /** @brief Add a bitmask constant (marks the component as a bitmask). */
    template <typename U = uint32_t>
    UntypedComponent &Bit(const char *name, U value)
    {
        Flecs().template bit<U>(name, value);
        return *this;
    }

    /** @brief Register array metadata: the component is an array of elemCount Elem. */
    template <typename Elem>
    UntypedComponent &Array(int32_t elemCount)
    {
        Flecs().template array<Elem>(elemCount);
        return *this;
    }

    // ========== RANGES (apply to the last added member) ==========

    UntypedComponent &Range(double min, double max)
    {
        Flecs().range(min, max);
        return *this;
    }

    UntypedComponent &WarningRange(double min, double max)
    {
        Flecs().warning_range(min, max);
        return *this;
    }

    UntypedComponent &ErrorRange(double min, double max)
    {
        Flecs().error_range(min, max);
        return *this;
    }

    // ========== COMPARE HOOKS ==========

    UntypedComponent &OnCompare(ecs_cmp_t compareCallback)
    {
        Flecs().on_compare(compareCallback);
        return *this;
    }

    UntypedComponent &OnEquals(ecs_equals_t equalsCallback)
    {
        Flecs().on_equals(equalsCallback);
        return *this;
    }

    // ========== INTROSPECTION ==========

    /** @brief True if the component has reflected (struct) members. */
    bool HasMembers() const
    {
        const EcsStruct *st = GetFlecsEntity().try_get<EcsStruct>();
        return st && ecs_vec_count(&st->members) > 0;
    }

    /**
     * @brief Get the reflected members of this component, in declaration order.
     * @return Empty when the component has no struct reflection data.
     */
    std::vector<ComponentMember> GetMembers() const
    {
        std::vector<ComponentMember> out;
        flecs::entity self = GetFlecsEntity();
        const EcsStruct *st = self.try_get<EcsStruct>();
        if (!st)
            return out;

        flecs::world world = self.world();
        const int32_t n = ecs_vec_count(&st->members);
        const ecs_member_t *members = ecs_vec_first_t(&st->members, ecs_member_t);
        out.reserve(static_cast<size_t>(n));
        for (int32_t i = 0; i < n; i++)
        {
            const ecs_member_t &m = members[i];
            ComponentMember cm;
            cm.name = m.name ? m.name : "";
            cm.type = Entity(world, m.type);
            cm.offset = m.offset;
            cm.count = m.count;
            cm.range = {m.range.min, m.range.max};
            cm.warningRange = {m.warning_range.min, m.warning_range.max};
            cm.errorRange = {m.error_range.min, m.error_range.max};
            out.push_back(std::move(cm));
        }
        return out;
    }

  protected:
    /** @brief Build a flecs::untyped_component handle over this component entity. */
    flecs::untyped_component Flecs() const
    {
        flecs::entity e = GetFlecsEntity();
        return flecs::untyped_component(e.world().c_ptr(), e.id());
    }

    flecs::world_t *RawWorld() const
    {
        return GetFlecsEntity().world().c_ptr();
    }
};

/**
 * @brief Typed component: returned by World::Component<T>().
 *
 * Mirrors flecs::component<T>. Inherits the untyped meta API and adds the
 * operations that need T (enum constants of T, opaque type interfaces).
 *
 * @code
 * world.Component<Velocity2D>()
 *     .Member<float>("x")
 *     .Member<float>("y");
 * @endcode
 */
template <typename T>
class Component : public UntypedComponent
{
  public:
    Component() : UntypedComponent()
    {
    }

    explicit Component(const flecs::entity &entity) : UntypedComponent(entity)
    {
    }

    using UntypedComponent::Constant;

    /** @brief Add an enum constant of T (T must be an enum). */
    Component<T> &Constant(const char *name, T value)
        requires std::is_enum_v<T>
    {
        flecs::world(RawWorld()).component<T>().constant(name, value);
        return *this;
    }

    /**
     * @brief Register an opaque type interface from a type-support function.
     * @param typeSupport Callable taking flecs::world& and returning a flecs::opaque<T, ...>.
     */
    template <typename Func>
        requires std::is_invocable_v<const Func &, flecs::world &>
    Component<T> &Opaque(const Func &typeSupport)
    {
        flecs::world(RawWorld()).component<T>().opaque(typeSupport);
        return *this;
    }

    /** @brief Return an opaque type builder for T, serialized as the given type. */
    duin::Opaque<T> Opaque(uint64_t asType)
    {
        duin::Opaque<T> o(RawWorld());
        o.AsType(asType);
        return o;
    }

    /** @brief Return an opaque type builder for T, serialized as the given component. */
    duin::Opaque<T> Opaque(const Entity &asType)
    {
        return Opaque(asType.GetID());
    }

    /** @brief Return an opaque type builder for a collection type with element ElemType. */
    template <typename ElemType>
    duin::Opaque<T, ElemType> Opaque(uint64_t asType)
    {
        duin::Opaque<T, ElemType> o(RawWorld());
        o.AsType(asType);
        return o;
    }
};

} // namespace duin
