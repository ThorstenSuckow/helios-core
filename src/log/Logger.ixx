/**
 * @file Logger.ixx
 * @brief Simple synchronous logger with configurable output sinks.
 */
module;

#include <cstddef>
#include <format>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
#include <unordered_map>
#include <unordered_set>

export module helios.core.log.Logger;

import helios.core.log.LogSink;

export namespace helios::core::log {

/**
 * @brief Logger implementation with configurable output sinks.
 *
 * This logger supports multiple output destinations through LogSink instances.
 * By default, it writes to stdout, but sinks can be added or replaced to redirect
 * output to ImGui widgets, files, or other destinations. In addition to plain
 * string messages, the logger also supports `std::format`-based message creation.
 *
 * ```cpp
 * // Add ImGui sink while keeping console output
 * logger.addSink(imguiSink);
 *
 * // Replace all sinks (ImGui only)
 * logger.clearSinks();
 * logger.addSink(imguiSink);
 *
 * // Format a message lazily at the call site
 * logger.error("Missing resource {0} for entity {1}", resourceId, entityId);
 * ```
 */
class Logger {

private:
    const std::string scope_ = "default";

    /**
     * @brief Flag to indicate whether this Logger's output is enabled.
     */
    bool enabled_ = true;

    /**
     * @brief Collection of output sinks.
     */
    std::vector<std::shared_ptr<LogSink>> sinks_;

    /**
     * @brief Mutex for thread-safe sink access.
     */
    mutable std::mutex sinkMutex_;

    mutable std::uint64_t onceId_ = 0;

    mutable std::unordered_map<std::uint64_t, std::unordered_set<std::string>> onceLogged_;

    /**
     * @brief Dispatches a message to all registered sinks.
     *
     * @param level The log level of the message.
     * @param msg The message to dispatch.
     */
    void dispatch(const LogLevel level, const std::string& msg) const noexcept {
        if (!enabled_) {
            return;
        }

        if (const auto id = std::exchange(onceId_, 0);
            id != 0 && !onceLogged_[id].insert(msg).second) {
            return;
        }

        std::scoped_lock lock(sinkMutex_);
        if (sinks_.empty()) {
            // Fallback to stdout if no sinks configured
            const char* levelStr = "";
            switch (level) {
            case LogLevel::Debug:
                levelStr = "[DEBUG]";
                break;
            case LogLevel::Info:
                levelStr = "[INFO]";
                break;
            case LogLevel::Warn:
                levelStr = "[WARN]";
                break;
            case LogLevel::Error:
                levelStr = "[ERROR]";
                break;
            }
            std::cout << levelStr << "[" << scope_ << "] " << msg << '\n';
        } else {
            for (const auto& sink : sinks_) {
                if (sink) {
                    sink->write(level, scope_, msg);
                }
            }
        }
    }

    /**
     * @brief Formats a message and dispatches it to all sinks.
     *
     * @tparam TArgs Format argument types.
     * @param level Log level of the message.
     * @param fmt Checked format string.
     * @param args Format arguments.
     */
    template <typename... TArgs>
    void dispatchFormatted(LogLevel level, std::string_view fmt, TArgs&&... args) const {
        dispatch(level, std::vformat(fmt, std::make_format_args(args...)));
    }

public:
    /**
     * @brief Creates a new Logger, tagged with a specific scope.
     *
     * @param scope The textual scope used as a prefix in log output (e.g. "helios::engine::rendering").
     */
    explicit Logger(std::string scope) : scope_(std::move(scope)) {}



    /**
     * @brief Writes a message only once if logging is enabled.
     *
     * @return A reference to the logger for chaining.
     */
    const Logger& once(const std::uint64_t id) const noexcept {
        onceId_ = id;
        return *this;
    }

    /**
     * @brief Enables or disables log output for this Logger instance.
     *
     * @param enable true to enable output, false to disable it.
     */
    void enable(bool enable) noexcept {
        enabled_ = enable;
    }

    /**
     * @brief Adds an output sink to this logger.
     *
     * @param sink Shared pointer to the sink to add.
     */
    void addSink(std::shared_ptr<LogSink> sink) {
        std::scoped_lock lock(sinkMutex_);
        sinks_.push_back(std::move(sink));
    }

    /**
     * @brief Removes all sinks from this logger.
     */
    void clearSinks() noexcept {
        std::scoped_lock lock(sinkMutex_);
        sinks_.clear();
    }

    /**
     * @brief Returns the number of attached sinks.
     *
     * @return The number of sinks currently attached to this logger.
     */
    [[nodiscard]] std::size_t sinkCount() const noexcept {
        std::scoped_lock lock(sinkMutex_);
        return sinks_.size();
    }

    /**
     * @brief Writes a warning message if logging is enabled.
     *
     * @param msg The message to write.
     */
    void warn(const std::string& msg) const noexcept {
        dispatch(LogLevel::Warn, msg);
    }

    /**
     * @brief Writes a formatted warning message if logging is enabled.
     *
     * @tparam TArgs Format argument types.
     * @param fmt Checked format string.
     * @param args Format arguments.
     */
    template <typename... TArgs>
    void warn(std::string_view fmt, TArgs&&... args) const {
        dispatchFormatted(LogLevel::Warn, fmt, std::forward<TArgs>(args)...);
    }

    /**
     * @brief Writes a debug message if logging is enabled.
     *
     * @param msg The message to write.
     */
    void debug(const std::string& msg) const noexcept {
        dispatch(LogLevel::Debug, msg);
    }

    /**
     * @brief Writes a formatted debug message if logging is enabled.
     *
     * @tparam TArgs Format argument types.
     * @param fmt Checked format string.
     * @param args Format arguments.
     */
    template <typename... TArgs>
    void debug(std::string_view fmt, TArgs&&... args) const {
        dispatchFormatted(LogLevel::Debug, fmt, std::forward<TArgs>(args)...);
    }

    /**
     * @brief Writes an info message if logging is enabled.
     *
     * @param msg The message to write.
     */
    void info(const std::string& msg) const noexcept {
        dispatch(LogLevel::Info, msg);
    }

    /**
     * @brief Writes a formatted info message if logging is enabled.
     *
     * @tparam TArgs Format argument types.
     * @param fmt Checked format string.
     * @param args Format arguments.
     */
    template <typename... TArgs>
    void info(std::string_view fmt, TArgs&&... args) const {
        dispatchFormatted(LogLevel::Info, fmt, std::forward<TArgs>(args)...);
    }

    /**
     * @brief Writes an error message if logging is enabled.
     *
     * @param msg The message to write.
     */
    void error(const std::string& msg) const noexcept {
        dispatch(LogLevel::Error, msg);
    }

    /**
     * @brief Writes a formatted error message if logging is enabled.
     *
     * @tparam TArgs Format argument types.
     * @param fmt Checked format string.
     * @param args Format arguments.
     */
    template <typename... TArgs>
    void error(std::string_view fmt, TArgs&&... args) const {
        dispatchFormatted(LogLevel::Error, fmt, std::forward<TArgs>(args)...);
    }
};

} // namespace helios::core::log