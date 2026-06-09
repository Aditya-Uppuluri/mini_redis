#include "KeyValueStore.h"

#include <stdexcept>
#include <algorithm>

// ─── Constructor ──────────────────────────────────────────────────────────────

KeyValueStore::KeyValueStore(std::size_t maxCapacity,
                             std::chrono::milliseconds gcInterval)
    : maxCapacity_(maxCapacity)
    , lru_(maxCapacity == 0 ? std::numeric_limits<std::size_t>::max() : maxCapacity)
    , ttlMgr_(gcInterval)
{
    // Register background GC callback: called by TTLManager thread when a
    // key's TTL elapses.  We acquire a unique_lock here so the erase is safe.
    ttlMgr_.setExpiredCallback([this](const std::string& key)
    {
        std::unique_lock<std::shared_mutex> wlk(rwMutex_);
        auto it = data_.find(key);
        if (it != data_.end() && it->second.isExpired())
        {
            data_.erase(it);
            lru_.remove(key);
        }
    });
}

// ─── set ──────────────────────────────────────────────────────────────────────

void KeyValueStore::set(const std::string& key,
                        const std::string& value,
                        long long          ttlSeconds)
{
    std::unique_lock<std::shared_mutex> wlk(rwMutex_);

    // Build ValueEntry
    ValueEntry entry;
    if (ttlSeconds > 0)
    {
        auto expiry = std::chrono::steady_clock::now() +
                      std::chrono::seconds(ttlSeconds);
        entry = ValueEntry(value, expiry);
    }
    else
    {
        entry = ValueEntry(value);
    }

    // If key is new and we're at capacity, evict first.
    bool isNew = (data_.find(key) == data_.end());
    if (isNew)
        evictIfNeeded();

    data_[key] = std::move(entry);

    // Update LRU tracker.
    if (isNew)
        lru_.insert(key);
    else
        lru_.touch(key);

    // Register / update TTL.
    if (ttlSeconds > 0)
        ttlMgr_.setExpiry(key, ttlSeconds);
    else
        ttlMgr_.remove(key); // clear any previous expiry
}

// ─── get ──────────────────────────────────────────────────────────────────────

std::optional<std::string> KeyValueStore::get(const std::string& key)
{
    // First try a shared read.
    {
        std::shared_lock<std::shared_mutex> rlk(rwMutex_);
        auto it = data_.find(key);
        if (it == data_.end())
            return std::nullopt;

        if (it->second.isExpired())
        {
            // Need exclusive access to remove — fall through.
        }
        else
        {
            // Promote in LRU under upgrade to unique_lock since touch() is not
            // thread-safe on the internal list. We hold shared, re-lock as unique.
            rlk.unlock();
            std::unique_lock<std::shared_mutex> wlk(rwMutex_);
            auto it2 = data_.find(key);
            if (it2 != data_.end() && !it2->second.isExpired())
            {
                lru_.touch(key);
                return it2->second.value;
            }
            // Fallen-through: expired between unlock and re-lock.
            if (it2 != data_.end())
            {
                data_.erase(it2);
                lru_.remove(key);
                ttlMgr_.remove(key);
            }
            return std::nullopt;
        }
    }

    // Expired key — acquire write lock and purge.
    std::unique_lock<std::shared_mutex> wlk(rwMutex_);
    auto it = data_.find(key);
    if (it != data_.end() && it->second.isExpired())
    {
        data_.erase(it);
        lru_.remove(key);
        ttlMgr_.remove(key);
    }
    return std::nullopt;
}

// ─── del ──────────────────────────────────────────────────────────────────────

bool KeyValueStore::del(const std::string& key)
{
    std::unique_lock<std::shared_mutex> wlk(rwMutex_);
    auto it = data_.find(key);
    if (it == data_.end())
        return false;

    data_.erase(it);
    lru_.remove(key);
    ttlMgr_.remove(key);
    return true;
}

// ─── exists ───────────────────────────────────────────────────────────────────

bool KeyValueStore::exists(const std::string& key)
{
    std::shared_lock<std::shared_mutex> rlk(rwMutex_);
    auto it = data_.find(key);
    if (it == data_.end())
        return false;
    if (it->second.isExpired())
        return false;
    return true;
}

// ─── ttl ──────────────────────────────────────────────────────────────────────

long long KeyValueStore::ttl(const std::string& key)
{
    std::shared_lock<std::shared_mutex> rlk(rwMutex_);
    auto it = data_.find(key);
    if (it == data_.end())
        return -2; // key does not exist
    if (it->second.isExpired())
        return -2; // treat expired as non-existent
    return it->second.ttlSeconds();
}

// ─── size ─────────────────────────────────────────────────────────────────────

std::size_t KeyValueStore::size()
{
    std::shared_lock<std::shared_mutex> rlk(rwMutex_);
    // Count only non-expired keys.
    std::size_t count = 0;
    for (const auto& [k, v] : data_)
        if (!v.isExpired())
            ++count;
    return count;
}

// ─── save ─────────────────────────────────────────────────────────────────────

void KeyValueStore::save(const std::string& filepath)
{
    std::shared_lock<std::shared_mutex> rlk(rwMutex_);
    snapMgr_.save(data_, filepath);
}

// ─── load ─────────────────────────────────────────────────────────────────────

void KeyValueStore::load(const std::string& filepath)
{
    auto loaded = snapMgr_.load(filepath); // may throw

    std::unique_lock<std::shared_mutex> wlk(rwMutex_);
    data_  = std::move(loaded);
    // Reset LRU tracker to match loaded data.
    lru_ = LRUCache(maxCapacity_ == 0
                    ? std::numeric_limits<std::size_t>::max()
                    : maxCapacity_);
    for (const auto& [k, _] : data_)
        lru_.insert(k);

    // Re-register TTL for all keys that have expiry.
    for (const auto& [k, v] : data_)
    {
        if (v.hasExpiry)
        {
            long long secs = v.ttlSeconds();
            if (secs > 0)
                ttlMgr_.setExpiry(k, secs);
        }
    }
}

// ─── setMaxCapacity ───────────────────────────────────────────────────────────

void KeyValueStore::setMaxCapacity(std::size_t cap)
{
    std::unique_lock<std::shared_mutex> wlk(rwMutex_);
    maxCapacity_ = cap;
    lru_.setCapacity(cap == 0 ? std::numeric_limits<std::size_t>::max() : cap);
}

// ─── Private helpers ──────────────────────────────────────────────────────────

void KeyValueStore::evictIfNeeded()
{
    if (maxCapacity_ == 0)
        return;

    while (data_.size() >= maxCapacity_)
    {
        auto evicted = lru_.evict();
        if (!evicted)
            break;
        data_.erase(*evicted);
        ttlMgr_.remove(*evicted);
    }
}
