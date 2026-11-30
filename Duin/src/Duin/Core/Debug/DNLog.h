/**
 * @file DNLog.h
 * @brief Logging system and macros.
 * @ingroup Core_Debug
 *
 * Provides logging functionality via spdlog. Three loggers are available:
 * - Core logger (DN_CORE_*) for engine internals
 * - Client logger (DN_*) for application code
 * - Daslang logger (DN_DAS_*) for daslang compiler and script output
 *
 * Log levels from most to least severe: FATAL, ERROR, WARN, DEBUG, INFO, TRACE
 *
 * Define DN_DISABLE_ALL_LOGGING before including to disable logging.
 *
 * @code
 * DN_INFO("Player {} scored {} points", playerName, score);
 * DN_CORE_ERROR("Failed to load resource: {}", path);
 * @endcode
 */

#pragma once

#include "Duin/Core/Core.h"
#include <spdlog/spdlog.h>
#include <vector>

namespace duin
{

/**
 * @class Log
 * @brief Logging system manager.
 * @ingroup Core_Debug
 *
 * Initializes and provides access to spdlog loggers. The engine calls
 * Init() automatically; user code should use the DN_* macros.
 */
class DAPI Log
{
  public:
    /** @brief Initializes the logging system. Called automatically. */
    static void Init();

    /** @brief Returns the engine/core logger. */
    inline static std::shared_ptr<spdlog::logger> &GetCoreLogger()
    {
        if (s_CoreLogger == nullptr)
        {
            std::printf("Duin: DNLog was not initialised, running Init() now.\n");
            Init();
        }
        return s_CoreLogger;
    }

    /** @brief Returns the client/application logger. */
    inline static std::shared_ptr<spdlog::logger> &GetClientLogger()
    {
        if (s_ClientLogger == nullptr)
        {
            std::printf("Duin: DNLog was not initialised, running Init() now.\n");
            Init();
        }
        return s_ClientLogger;
    }

    /** @brief Returns the daslang logger (compiler and script output). */
    inline static std::shared_ptr<spdlog::logger> &GetDasLogger()
    {
        if (s_DasLogger == nullptr)
        {
            std::printf("Duin: DNLog was not initialised, running Init() now.\n");
            Init();
        }
        return s_DasLogger;
    }

  private:
    static std::shared_ptr<spdlog::logger> s_CoreLogger;
    static std::shared_ptr<spdlog::logger> s_ClientLogger;
    static std::shared_ptr<spdlog::logger> s_DasLogger;
};

} // namespace duin

#ifdef DN_DISABLE_ALL_LOGGING

/**
 * @name Core Log Macros (Disabled)
 * @{
 */
#define DN_CORE_FATAL(...)
#define DN_CORE_ERROR(...)
#define DN_CORE_WARN(...)
#define DN_CORE_DEBUG(...)
#define DN_CORE_INFO(...)
#define DN_CORE_TRACE(...)
/** @} */

/**
 * @name Client Log Macros (Disabled)
 * @{
 */
#define DN_FATAL(...)
#define DN_ERROR(...)
#define DN_WARN(...)
#define DN_DEBUG(...)
#define DN_INFO(...)
#define DN_TRACE(...)
/** @} */

/**
 * @name Daslang Log Macros (Disabled)
 * @{
 */
#define DN_DAS_FATAL(...)
#define DN_DAS_ERROR(...)
#define DN_DAS_WARN(...)
#define DN_DAS_DEBUG(...)
#define DN_DAS_INFO(...)
#define DN_DAS_TRACE(...)
/** @} */

/**
 * @name Core Conditional Log Macros (Disabled)
 * @{
 */
#define DN_CORE_FATAL_IF(condition, ...)
#define DN_CORE_ERROR_IF(condition, ...)
#define DN_CORE_WARN_IF(condition, ...)
#define DN_CORE_DEBUG_IF(condition, ...)
#define DN_CORE_INFO_IF(condition, ...)
#define DN_CORE_TRACE_IF(condition, ...)
/** @} */

/**
 * @name Client Conditional Log Macros (Disabled)
 * @{
 */
#define DN_FATAL_IF(condition, ...)
#define DN_ERROR_IF(condition, ...)
#define DN_WARN_IF(condition, ...)
#define DN_DEBUG_IF(condition, ...)
#define DN_INFO_IF(condition, ...)
#define DN_TRACE_IF(condition, ...)
/** @} */

/**
 * @name Daslang Conditional Log Macros (Disabled)
 * @{
 */
#define DN_DAS_FATAL_IF(condition, ...)
#define DN_DAS_ERROR_IF(condition, ...)
#define DN_DAS_WARN_IF(condition, ...)
#define DN_DAS_DEBUG_IF(condition, ...)
#define DN_DAS_INFO_IF(condition, ...)
#define DN_DAS_TRACE_IF(condition, ...)
/** @} */

#else

/**
 * @name Core Log Macros
 * For engine/core code logging.
 * @{
 */
#define DN_CORE_FATAL(...) SPDLOG_LOGGER_CRITICAL(::duin::Log::GetCoreLogger(), __VA_ARGS__)
#define DN_CORE_ERROR(...) SPDLOG_LOGGER_ERROR(::duin::Log::GetCoreLogger(), __VA_ARGS__)
#define DN_CORE_WARN(...) SPDLOG_LOGGER_WARN(::duin::Log::GetCoreLogger(), __VA_ARGS__)
#define DN_CORE_DEBUG(...) SPDLOG_LOGGER_DEBUG(::duin::Log::GetCoreLogger(), __VA_ARGS__)
#define DN_CORE_INFO(...) SPDLOG_LOGGER_INFO(::duin::Log::GetCoreLogger(), __VA_ARGS__)
#define DN_CORE_TRACE(...) SPDLOG_LOGGER_TRACE(::duin::Log::GetCoreLogger(), __VA_ARGS__)
/** @} */

/**
 * @name Core Conditional Log Macros
 * Log at the given level only when @p condition is true.
 * @{
 */
#define DN_CORE_FATAL_IF(condition, ...)                                                                               \
    if (condition)                                                                                                     \
    DN_CORE_FATAL(__VA_ARGS__)
#define DN_CORE_ERROR_IF(condition, ...)                                                                               \
    if (condition)                                                                                                     \
    DN_CORE_ERROR(__VA_ARGS__)
#define DN_CORE_WARN_IF(condition, ...)                                                                                \
    if (condition)                                                                                                     \
    DN_CORE_WARN(__VA_ARGS__)
#define DN_CORE_DEBUG_IF(condition, ...)                                                                                \
    if (condition)                                                                                                     \
    DN_CORE_DEBUG(__VA_ARGS__)
#define DN_CORE_INFO_IF(condition, ...)                                                                                \
    if (condition)                                                                                                     \
    DN_CORE_INFO(__VA_ARGS__)
#define DN_CORE_TRACE_IF(condition, ...)                                                                               \
    if (condition)                                                                                                     \
    DN_CORE_TRACE(__VA_ARGS__)
/** @} */

/**
 * @name Client Log Macros
 * For application code logging.
 * @{
 */
#define DN_FATAL(...) SPDLOG_LOGGER_CRITICAL(::duin::Log::GetClientLogger(), __VA_ARGS__)
#define DN_ERROR(...) SPDLOG_LOGGER_ERROR(::duin::Log::GetClientLogger(), __VA_ARGS__)
#define DN_WARN(...) SPDLOG_LOGGER_WARN(::duin::Log::GetClientLogger(), __VA_ARGS__)
#define DN_DEBUG(...) SPDLOG_LOGGER_DEBUG(::duin::Log::GetClientLogger(), __VA_ARGS__)
#define DN_INFO(...) SPDLOG_LOGGER_INFO(::duin::Log::GetClientLogger(), __VA_ARGS__)
#define DN_TRACE(...) SPDLOG_LOGGER_TRACE(::duin::Log::GetClientLogger(), __VA_ARGS__)
/** @} */

/**
 * @name Client Conditional Log Macros
 * Log at the given level only when @p condition is true.
 * @{
 */
#define DN_FATAL_IF(condition, ...)                                                                                    \
    if (condition)                                                                                                     \
    DN_FATAL(__VA_ARGS__)
#define DN_ERROR_IF(condition, ...)                                                                                    \
    if (condition)                                                                                                     \
    DN_ERROR(__VA_ARGS__)
#define DN_WARN_IF(condition, ...)                                                                                     \
    if (condition)                                                                                                     \
    DN_WARN(__VA_ARGS__)
#define DN_DEBUG_IF(condition, ...)                                                                                     \
    if (condition)                                                                                                     \
    DN_DEBUG(__VA_ARGS__)
#define DN_INFO_IF(condition, ...)                                                                                     \
    if (condition)                                                                                                     \
    DN_INFO(__VA_ARGS__)
#define DN_TRACE_IF(condition, ...)                                                                                    \
    if (condition)                                                                                                     \
    DN_TRACE(__VA_ARGS__)
/** @} */

/**
 * @name Daslang Log Macros
 * For forwarding daslang compiler/runtime output. Calls the logger directly instead of
 * SPDLOG_LOGGER_*, since the C++ source location would always be the forwarding hook.
 * @{
 */
#define DN_DAS_FATAL(...) ::duin::Log::GetDasLogger()->critical(__VA_ARGS__)
#define DN_DAS_ERROR(...) ::duin::Log::GetDasLogger()->error(__VA_ARGS__)
#define DN_DAS_WARN(...) ::duin::Log::GetDasLogger()->warn(__VA_ARGS__)
#define DN_DAS_DEBUG(...) ::duin::Log::GetDasLogger()->debug(__VA_ARGS__)
#define DN_DAS_INFO(...) ::duin::Log::GetDasLogger()->info(__VA_ARGS__)
#define DN_DAS_TRACE(...) ::duin::Log::GetDasLogger()->trace(__VA_ARGS__)
/** @} */

/**
 * @name Daslang Conditional Log Macros
 * Log at the given level only when @p condition is true.
 * @{
 */
#define DN_DAS_FATAL_IF(condition, ...)                                                                                \
    if (condition)                                                                                                     \
    DN_DAS_FATAL(__VA_ARGS__)
#define DN_DAS_ERROR_IF(condition, ...)                                                                                \
    if (condition)                                                                                                     \
    DN_DAS_ERROR(__VA_ARGS__)
#define DN_DAS_WARN_IF(condition, ...)                                                                                 \
    if (condition)                                                                                                     \
    DN_DAS_WARN(__VA_ARGS__)
#define DN_DAS_DEBUG_IF(condition, ...)                                                                                \
    if (condition)                                                                                                     \
    DN_DAS_DEBUG(__VA_ARGS__)
#define DN_DAS_INFO_IF(condition, ...)                                                                                 \
    if (condition)                                                                                                     \
    DN_DAS_INFO(__VA_ARGS__)
#define DN_DAS_TRACE_IF(condition, ...)                                                                                \
    if (condition)                                                                                                     \
    DN_DAS_TRACE(__VA_ARGS__)
/** @} */

#endif
