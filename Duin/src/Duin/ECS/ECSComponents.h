/**
 * @file ECSComponents.h
 * @brief Data components for entities (spatial transforms, velocity).
 * @ingroup ECS_Components
 */

#pragma once

#include <flecs.h>
#include <rfl/Skip.hpp>
#include "Duin/ECS/DECS/World.h"
#include "Duin/Core/Maths/DuinMaths.h"
#include "Duin/Core/Debug/DNLog.h"

namespace duin
{

/**
 * @namespace ECSComponent
 * @brief Data components for entities.
 * @ingroup ECS_Components
 *
 * Components are pure data structures attached to entities.
 * They define entity properties like position, rotation, velocity,
 * physics bodies, and visual appearance.
 */
namespace ECSComponent
{

/**
 * @name 2D Components
 * Components for 2D transforms and movement.
 * @{
 */

/** @brief 2D position component. */
struct Position2D
{
    Vector2 value;

    [[nodiscard]] static Position2D FromVector2(Vector2 vec)
    {
        return Position2D{.value = vec};
    }

    [[nodiscard]] static Position2D FromFloats(float x, float y)
    {
        return Position2D{.value = {x, y}};
    }
};

/** @brief 2D rotation component (angle in radians). */
struct Rotation2D
{
    float value = 0.0f;

    [[nodiscard]] static Rotation2D FromRadians(float radians)
    {
        return Rotation2D{.value = radians};
    }
};

/** @brief 2D scale component. */
struct Scale2D
{
    Vector2 value = Vector2Zero();

    [[nodiscard]] static Scale2D FromVector2(Vector2 vec)
    {
        return Scale2D{.value = vec};
    }

    [[nodiscard]] static Scale2D FromFloats(float x, float y)
    {
        return Scale2D{.value = {x, y}};
    }
};

/** @brief Composite 2D transform marker. */
struct Transform2D
{
};
/** @} */

/**
 * @struct Velocity2D
 * @brief 2D velocity component (always in global coordinates).
 */
struct Velocity2D
{
    Vector2 value = Vector2Zero();

    [[nodiscard]] static Velocity2D FromVector2(Vector2 vec)
    {
        return Velocity2D{.value = vec};
    }

    [[nodiscard]] static Velocity2D FromFloats(float x, float y)
    {
        return Velocity2D{.value = {x, y}};
    }
};

/**
 * @name 3D Transform Components
 * Components for 3D transforms.
 * @{
 */

/** @brief 3D position component. */
struct Position3D
{
    Vector3 value = Vector3Zero();

    [[nodiscard]] static Position3D FromVector3(Vector3 vec)
    {
        return Position3D{.value = vec};
    }

    [[nodiscard]] static Position3D FromFloats(float x, float y, float z)
    {
        return Position3D{.value = {x, y, z}};
    }
};

/** @brief 3D rotation component (quaternion). */
struct Rotation3D
{
    Quaternion value = Vector4Zero();

    [[nodiscard]] static Rotation3D FromQuaternion(Quaternion quat)
    {
        return Rotation3D{.value = quat};
    }

    [[nodiscard]] static Rotation3D FromFloats(float x, float y, float z, float w)
    {
        return Rotation3D{.value = {x, y, z, w}};
    }
};

/** @brief 3D scale component. */
struct Scale3D
{
    Vector3 value = Vector3Zero();

    [[nodiscard]] static Scale3D FromVector3(Vector3 vec)
    {
        return Scale3D{.value = vec};
    }

    [[nodiscard]] static Scale3D FromFloats(float x, float y, float z)
    {
        return Scale3D{.value = {x, y, z}};
    }
};

/**
 * @struct Transform3D
 * @brief Hierarchical 3D transform with caching.
 *
 * Combines position, rotation, and scale with automatic global transform
 * computation through the entity hierarchy. Uses dirty flags for
 * efficient cache invalidation.
 *
 * Local values are relative to parent. Use GetGlobal/SetGlobal methods
 * for world-space operations.
 */
struct Transform3D
{
    Vector3 position = Vector3Zero();
    Vector3 scale = Vector3One();
    Quaternion rotation = QuaternionIdentity();

    rfl::Skip<Vector3> globalPositionCache;
    rfl::Skip<Vector3> globalScaleCache;
    rfl::Skip<Quaternion> globalRotationCache;
    rfl::Skip<bool> globalPositionCacheValid = false;
    rfl::Skip<bool> globalScaleCacheValid = false;
    rfl::Skip<bool> globalRotationCacheValid = false;

    [[nodiscard]] static Transform3D FromPositionScaleRotation(
        Vector3 position, Vector3 scale = Vector3One(), Quaternion rotation = QuaternionIdentity())
    {
        return Transform3D{.position = position, .scale = scale, .rotation = rotation};
    }

    [[nodiscard]] static Transform3D FromPositionRotation(Vector3 position, Quaternion rotation)
    {
        return Transform3D{.position = position, .scale = Vector3One(), .rotation = rotation};
    }

    void InvalidateCacheFlags()
    {
        globalPositionCacheValid = false;
        globalScaleCacheValid = false;
        globalRotationCacheValid = false;
    }

    Vector3 SetPosition(Vector3 newPosition)
    {
        position = newPosition;
        InvalidateCacheFlags();

        return position;
    }

    Vector3 GetPosition() const
    {
        return position;
    }

    Vector3 SetScale(Vector3 newScale)
    {
        scale = newScale;
        InvalidateCacheFlags();

        return scale;
    }

    Vector3 GetScale() const
    {
        return scale;
    }

    Quaternion SetRotation(Quaternion newRotation)
    {
        rotation = newRotation;
        InvalidateCacheFlags();

        return rotation;
    }

    Quaternion GetRotation() const
    {
        return rotation;
    }

    void _UpdateGlobalPositionCache(Vector3 newGlobalPosition)
    {
        globalPositionCache = newGlobalPosition;
        globalPositionCacheValid = true;
    }

    void _UpdateGlobalScaleCache(Vector3 newGlobalScale)
    {
        globalScaleCache = newGlobalScale;
        globalScaleCacheValid = true;
    }

    void _UpdateGlobalRotationCache(Quaternion newGlobalRotation)
    {
        globalRotationCache = newGlobalRotation;
        globalRotationCacheValid = true;
    }

    Vector3 _GetGlobalPositionCache() const
    {
        return globalPositionCache.value();
    }

    Vector3 _GetGlobalScaleCache() const
    {
        return globalScaleCache.value();
    }

    Quaternion _GetGlobalRotationCache() const
    {
        return globalRotationCache.value();
    }

    void _SetGlobalPositionCacheDirtyFlag(bool isDirty)
    {
        globalPositionCacheValid = !isDirty;
    }

    bool _GetGlobalPositionCacheDirtyFlag() const
    {
        return !globalPositionCacheValid.value();
    }

    void _SetGlobalScaleCacheDirtyFlag(bool isDirty)
    {
        globalScaleCacheValid = !isDirty;
    }

    bool _GetGlobalScaleCacheDirtyFlag() const
    {
        return !globalScaleCacheValid.value();
    }

    void _SetGlobalRotationCacheDirtyFlag(bool isDirty)
    {
        globalRotationCacheValid = !isDirty;
    }

    bool _GetGlobalRotationCacheDirtyFlag() const
    {
        return !globalRotationCacheValid.value();
    }
};

/** @} */

/**
 * @struct Velocity3D
 * @brief 3D velocity component (always in global coordinates).
 */
struct Velocity3D
{
    Vector3 value = Vector3Zero();

    [[nodiscard]] static Velocity3D FromVector3(Vector3 vec)
    {
        return Velocity3D{.value = vec};
    }

    [[nodiscard]] static Velocity3D FromFloats(float x, float y, float z)
    {
        return Velocity3D{.value = {x, y, z}};
    }
};

/**
 * @name Visual Components
 * @{
 */

/** @brief Cube geometry component. */
struct CubeComponent
{
    float width = 0.0f;
    float height = 0.0f;
    float length = 0.0f;
    // TODO REPLACE_RAYLIB
    // ::Color color;
};

/** @} */

void RegisterComponents(duin::World &world);

}; // namespace ECSComponent

} // namespace duin
