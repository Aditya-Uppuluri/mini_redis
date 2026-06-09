#pragma once

#include <string>
#include <chrono>

/**
 * @brief Represents a stored value with optional TTL metadata.
 *
 * Stored inside the main hash map of KeyValueStore.
 */
struct ValueEntry
{
    std::string value;

    /// Whether this entry has a finite expiry time.
    bool hasExpiry = false;

    /// Absolute point in time when this entry expires (only valid if hasExpiry == true).
    std::chrono::steady_clock::time_point expiry;

    // ─── Constructors ─────────────────────────────────────────────────────────

    explicit ValueEntry() = default;

    explicit ValueEntry(std::string val)
        : value(std::move(val)), hasExpiry(false)
    {}

    ValueEntry(std::string val, std::chrono::steady_clock::time_point exp)
        : value(std::move(val)), hasExpiry(true), expiry(exp)
    {}

    // ─── Helpers ──────────────────────────────────────────────────────────────

    [[nodiscard]] bool isExpired() const
    {
        if (!hasExpiry)
            return false;
        return std::chrono::steady_clock::now() >= expiry;
    }

    /// Returns seconds until expiry, or -1 if no expiry set, or 0 if already expired.
    [[nodiscard]] long long ttlSeconds() const
    {
        if (!hasExpiry)
            return -1;

        auto now = std::chrono::steady_clock::now();
        if (now >= expiry)
            return 0;

        return std::chrono::duration_cast<std::chrono::seconds>(expiry - now).count();
    }
};
