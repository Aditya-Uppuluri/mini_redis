#pragma once

#include "ValueEntry.h"

#include <string>
#include <unordered_map>
#include <stdexcept>

/**
 * @brief Persists and restores the key-value store state as JSON.
 *
 * Snapshot format (snapshot.json):
 * @code
 * {
 *   "user:1": {
 *     "value": "aditya",
 *     "has_expiry": true,
 *     "expiry_epoch_ms": 1718000000000
 *   }
 * }
 * @endcode
 *
 * TTL is stored as absolute wall-clock epoch milliseconds so it can be
 * correctly interpreted after a restart.  Keys that have already expired at
 * load time are silently discarded.
 *
 * The implementation depends on nlohmann/json (pulled via CMake FetchContent).
 */
class SnapshotManager
{
public:
    SnapshotManager() = default;

    /**
     * @brief Serialize `data` to `filepath`.
     * @throws std::runtime_error if the file cannot be opened for writing.
     */
    void save(const std::unordered_map<std::string, ValueEntry>& data,
              const std::string& filepath = "snapshots/snapshot.json");

    /**
     * @brief Deserialize `filepath` and return a fresh key-value map.
     *
     * Keys whose TTL has already elapsed are silently dropped.
     *
     * @throws std::runtime_error if the file cannot be opened or is malformed.
     */
    [[nodiscard]]
    std::unordered_map<std::string, ValueEntry>
    load(const std::string& filepath = "snapshots/snapshot.json");
};
