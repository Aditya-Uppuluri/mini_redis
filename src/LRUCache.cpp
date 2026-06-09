#include "LRUCache.h"

#include <stdexcept>

// ─── Constructor ──────────────────────────────────────────────────────────────

LRUCache::LRUCache(std::size_t capacity)
    : capacity_(capacity)
{}

// ─── Insert ───────────────────────────────────────────────────────────────────

void LRUCache::insert(const std::string& key)
{
    // If the key is already tracked, just promote it.
    if (map_.count(key))
    {
        touch(key);
        return;
    }

    order_.push_front(key);
    map_[key] = order_.begin();
}

// ─── Touch (promote to MRU) ───────────────────────────────────────────────────

void LRUCache::touch(const std::string& key)
{
    auto it = map_.find(key);
    if (it == map_.end())
        return; // key not tracked — nothing to do

    // Splice the node to the front without any allocation.
    order_.splice(order_.begin(), order_, it->second);
    // it->second still points to the same node, now at front.
}

// ─── Evict (remove LRU) ───────────────────────────────────────────────────────

std::optional<std::string> LRUCache::evict()
{
    if (order_.empty())
        return std::nullopt;

    const std::string lruKey = order_.back();
    map_.erase(lruKey);
    order_.pop_back();
    return lruKey;
}

// ─── Remove specific key ──────────────────────────────────────────────────────

void LRUCache::remove(const std::string& key)
{
    auto it = map_.find(key);
    if (it == map_.end())
        return;

    order_.erase(it->second);
    map_.erase(it);
}

// ─── Contains ─────────────────────────────────────────────────────────────────

bool LRUCache::contains(const std::string& key) const noexcept
{
    return map_.count(key) > 0;
}
