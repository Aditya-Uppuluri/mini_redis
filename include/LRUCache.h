#pragma once

#include <list>
#include <string>
#include <optional>
#include <unordered_map>
#include <stdexcept>
#include <cstddef>

/**
 * @brief O(1) LRU eviction tracker.
 *
 * Maintains an ordered list where the front is MRU (most-recently used) and
 * the back is LRU (least-recently used).  A parallel hash map provides O(1)
 * access to list iterators so we can splice/promote in constant time.
 *
 * This class is NOT thread-safe — the owning KeyValueStore holds the mutex.
 */
class LRUCache
{
public:
    explicit LRUCache(std::size_t capacity);

    // ─── Core operations ──────────────────────────────────────────────────────

    /**
     * @brief Insert a brand-new key and promote it to MRU position.
     *
     * If the cache is already at capacity this does NOT automatically evict;
     * the caller is expected to call evict() first when needed.
     */
    void insert(const std::string& key);

    /**
     * @brief Move an existing key to the MRU (front) position — O(1).
     *
     * No-op if the key is not tracked.
     */
    void touch(const std::string& key);

    /**
     * @brief Remove the least-recently-used key and return it — O(1).
     *
     * @return The evicted key, or std::nullopt if cache is empty.
     */
    std::optional<std::string> evict();

    /**
     * @brief Remove a specific key from the tracker (e.g. on explicit DELETE) — O(1).
     */
    void remove(const std::string& key);

    // ─── Queries ──────────────────────────────────────────────────────────────

    [[nodiscard]] bool   full()     const noexcept { return order_.size() >= capacity_; }
    [[nodiscard]] bool   contains(const std::string& key) const noexcept;
    [[nodiscard]] std::size_t size()     const noexcept { return order_.size(); }
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

    /// Resize the capacity.  If new capacity < current size, no automatic eviction happens.
    void setCapacity(std::size_t cap) noexcept { capacity_ = cap; }

private:
    std::size_t capacity_;

    /// MRU at front, LRU at back.
    std::list<std::string> order_;

    /// key → iterator into order_ for O(1) splice.
    std::unordered_map<std::string, std::list<std::string>::iterator> map_;
};
