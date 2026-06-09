#pragma once

#include "ValueEntry.h"
#include "LRUCache.h"
#include "TTLManager.h"
#include "SnapshotManager.h"

#include <string>
#include <optional>
#include <unordered_map>
#include <shared_mutex>
#include <functional>
#include <cstddef>

/**
 * @brief Production-style thread-safe in-memory key-value store.
 *
 * Concurrency model
 * -----------------
 *  - Multiple concurrent readers via std::shared_lock (shared_mutex).
 *  - Single exclusive writer via std::unique_lock (shared_mutex).
 *
 * Eviction
 * --------
 *  LRU eviction kicks in automatically when the store reaches `maxCapacity`.
 *  Pass `maxCapacity = 0` (default) to disable capacity limits.
 *
 * TTL / expiry
 * ------------
 *  Keys set with a positive `ttlSeconds` argument will expire automatically.
 *  Expired keys are lazily removed on access AND periodically by a background
 *  GC thread inside TTLManager.
 */
class KeyValueStore
{
public:
    /**
     * @param maxCapacity  Maximum number of keys before LRU eviction.
     *                     0 = unlimited.
     */
    explicit KeyValueStore(std::size_t maxCapacity = 0,
                           std::chrono::milliseconds gcInterval =
                               std::chrono::milliseconds(500));

    ~KeyValueStore() = default;

    // Non-copyable (owns mutex, thread resources).
    KeyValueStore(const KeyValueStore&)            = delete;
    KeyValueStore& operator=(const KeyValueStore&) = delete;

    // ─── Core operations ──────────────────────────────────────────────────────

    /**
     * @brief Set a key.
     *
     * @param key           Key string.
     * @param value         Value string.
     * @param ttlSeconds    0 = no expiry; > 0 = expire after N seconds.
     */
    void set(const std::string& key,
             const std::string& value,
             long long          ttlSeconds = 0);

    /**
     * @brief Retrieve a key's value.
     *
     * Returns std::nullopt if the key does not exist or has expired.
     */
    [[nodiscard]] std::optional<std::string> get(const std::string& key);

    /**
     * @brief Delete a key.
     * @return true if the key existed and was removed.
     */
    bool del(const std::string& key);

    /**
     * @brief Check existence without updating LRU order.
     */
    [[nodiscard]] bool exists(const std::string& key);

    /**
     * @brief Return the remaining TTL of a key in seconds.
     * @return -2 if key doesn't exist; -1 if no expiry; 0+ seconds remaining.
     */
    [[nodiscard]] long long ttl(const std::string& key);

    /**
     * @brief Number of live (non-expired) keys.
     */
    [[nodiscard]] std::size_t size();

    // ─── Persistence ──────────────────────────────────────────────────────────

    /**
     * @brief Save snapshot to disk.
     * @param filepath  Path to write JSON file (default: snapshots/snapshot.json).
     */
    void save(const std::string& filepath = "snapshots/snapshot.json");

    /**
     * @brief Load snapshot from disk, replacing current state.
     * @param filepath  Path to read JSON file.
     */
    void load(const std::string& filepath = "snapshots/snapshot.json");

    // ─── Configuration ────────────────────────────────────────────────────────

    void setMaxCapacity(std::size_t cap);

    [[nodiscard]] std::size_t maxCapacity() const noexcept { return maxCapacity_; }

private:
    // Called by TTLManager GC thread when a key expires in background.
    void onExpired(const std::string& key);

    // Evict LRU keys until we have room for one more entry (called under write lock).
    void evictIfNeeded();

    // ─── State ────────────────────────────────────────────────────────────────

    std::size_t                                     maxCapacity_;

    mutable std::shared_mutex                       rwMutex_;
    std::unordered_map<std::string, ValueEntry>     data_;

    LRUCache                                        lru_;
    TTLManager                                      ttlMgr_;
    SnapshotManager                                 snapMgr_;
};
