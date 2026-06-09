#pragma once

#include <string>
#include <unordered_map>
#include <chrono>
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>

/**
 * @brief Manages per-key expiry metadata and runs a background GC thread.
 *
 * The TTLManager is self-contained: it spawns a background thread that wakes
 * every `gcIntervalMs` milliseconds and fires an expiry callback for each
 * key whose deadline has passed.  The owner (KeyValueStore) supplies the
 * callback so it can erase entries under its own mutex.
 *
 * Thread safety: the internal expiry map is protected by its own mutex so it
 * can be accessed from both the background thread and the caller concurrently.
 */
class TTLManager
{
public:
    using Clock    = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;

    /**
     * @param gcIntervalMs  How often the background thread scans for expired keys
     *                      (default 500 ms).
     */
    explicit TTLManager(std::chrono::milliseconds gcIntervalMs =
                            std::chrono::milliseconds(500));

    ~TTLManager();

    // Non-copyable, non-movable (owns a thread).
    TTLManager(const TTLManager&)            = delete;
    TTLManager& operator=(const TTLManager&) = delete;

    // ─── Key management ───────────────────────────────────────────────────────

    /**
     * @brief Schedule expiry for `key` after `seconds` seconds from now.
     */
    void setExpiry(const std::string& key, long long seconds);

    /**
     * @brief Remove any registered expiry for `key`.
     */
    void remove(const std::string& key);

    /**
     * @brief Returns true if `key` has a registered expiry that has already passed.
     */
    [[nodiscard]] bool isExpired(const std::string& key) const;

    /**
     * @brief Returns true if `key` has any registered expiry (expired or not).
     */
    [[nodiscard]] bool hasExpiry(const std::string& key) const;

    /**
     * @brief Remaining TTL in seconds, or -1 if no expiry, or 0 if already expired.
     */
    [[nodiscard]] long long ttlSeconds(const std::string& key) const;

    // ─── GC callback ─────────────────────────────────────────────────────────

    /**
     * @brief Register a callback invoked by the GC thread for each expired key.
     *
     * The callback runs under the TTLManager's internal mutex but NOT under the
     * KeyValueStore mutex — the callback is responsible for acquiring whatever
     * locks it needs.
     */
    void setExpiredCallback(std::function<void(const std::string&)> cb);

    /// Stop the background GC thread (called automatically by destructor).
    void stop();

private:
    void gcLoop();

    mutable std::mutex                                      expMutex_;
    std::unordered_map<std::string, TimePoint>              expiryMap_;

    std::function<void(const std::string&)>                 expiredCb_;
    std::chrono::milliseconds                               gcInterval_;

    std::thread                                             gcThread_;
    std::atomic<bool>                                       running_{true};
};
