#include "TTLManager.h"

#include <vector>
#include <chrono>

// ─── Constructor ──────────────────────────────────────────────────────────────

TTLManager::TTLManager(std::chrono::milliseconds gcIntervalMs)
    : gcInterval_(gcIntervalMs)
{
    gcThread_ = std::thread(&TTLManager::gcLoop, this);
}

// ─── Destructor ───────────────────────────────────────────────────────────────

TTLManager::~TTLManager()
{
    stop();
}

// ─── setExpiry ────────────────────────────────────────────────────────────────

void TTLManager::setExpiry(const std::string& key, long long seconds)
{
    std::lock_guard<std::mutex> lk(expMutex_);
    expiryMap_[key] = Clock::now() + std::chrono::seconds(seconds);
}

// ─── remove ───────────────────────────────────────────────────────────────────

void TTLManager::remove(const std::string& key)
{
    std::lock_guard<std::mutex> lk(expMutex_);
    expiryMap_.erase(key);
}

// ─── isExpired ────────────────────────────────────────────────────────────────

bool TTLManager::isExpired(const std::string& key) const
{
    std::lock_guard<std::mutex> lk(expMutex_);
    auto it = expiryMap_.find(key);
    if (it == expiryMap_.end())
        return false;
    return Clock::now() >= it->second;
}

// ─── hasExpiry ────────────────────────────────────────────────────────────────

bool TTLManager::hasExpiry(const std::string& key) const
{
    std::lock_guard<std::mutex> lk(expMutex_);
    return expiryMap_.count(key) > 0;
}

// ─── ttlSeconds ───────────────────────────────────────────────────────────────

long long TTLManager::ttlSeconds(const std::string& key) const
{
    std::lock_guard<std::mutex> lk(expMutex_);
    auto it = expiryMap_.find(key);
    if (it == expiryMap_.end())
        return -1;

    auto now = Clock::now();
    if (now >= it->second)
        return 0;

    return std::chrono::duration_cast<std::chrono::seconds>(it->second - now).count();
}

// ─── setExpiredCallback ───────────────────────────────────────────────────────

void TTLManager::setExpiredCallback(std::function<void(const std::string&)> cb)
{
    std::lock_guard<std::mutex> lk(expMutex_);
    expiredCb_ = std::move(cb);
}

// ─── stop ─────────────────────────────────────────────────────────────────────

void TTLManager::stop()
{
    running_ = false;
    if (gcThread_.joinable())
        gcThread_.join();
}

// ─── GC loop (background thread) ─────────────────────────────────────────────

void TTLManager::gcLoop()
{
    while (running_)
    {
        std::this_thread::sleep_for(gcInterval_);

        if (!running_)
            break;

        // Collect expired keys under lock, then fire callbacks outside lock
        // to avoid deadlock if callback tries to re-enter TTLManager.
        std::vector<std::string> expired;
        {
            std::lock_guard<std::mutex> lk(expMutex_);
            auto now = Clock::now();
            for (auto it = expiryMap_.begin(); it != expiryMap_.end(); )
            {
                if (now >= it->second)
                {
                    expired.push_back(it->first);
                    it = expiryMap_.erase(it);
                }
                else
                {
                    ++it;
                }
            }
        }

        // Invoke callbacks outside the TTL mutex.
        if (expiredCb_)
        {
            for (const auto& k : expired)
                expiredCb_(k);
        }
    }
}
