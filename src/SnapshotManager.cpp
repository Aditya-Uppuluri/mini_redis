#include "SnapshotManager.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <stdexcept>
#include <chrono>
#include <filesystem>

using json = nlohmann::json;
using Clock = std::chrono::system_clock;

// ─── save ─────────────────────────────────────────────────────────────────────

void SnapshotManager::save(const std::unordered_map<std::string, ValueEntry>& data,
                           const std::string& filepath)
{
    // Ensure parent directory exists.
    std::filesystem::path p(filepath);
    if (p.has_parent_path())
        std::filesystem::create_directories(p.parent_path());

    json j = json::object();

    for (const auto& [key, entry] : data)
    {
        // Skip already-expired keys — no point persisting them.
        if (entry.isExpired())
            continue;

        json obj;
        obj["value"]      = entry.value;
        obj["has_expiry"] = entry.hasExpiry;

        if (entry.hasExpiry)
        {
            // Convert steady_clock time_point to a wall-clock epoch offset.
            // We store: (wall_now_ms) + (steady_remaining_ms)
            auto steadyNow   = std::chrono::steady_clock::now();
            auto wallNow     = Clock::now();
            auto remaining   = entry.expiry - steadyNow;
            auto wallExpiry  = wallNow + remaining;

            obj["expiry_epoch_ms"] =
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    wallExpiry.time_since_epoch()).count();
        }
        else
        {
            obj["expiry_epoch_ms"] = -1;
        }

        j[key] = obj;
    }

    std::ofstream ofs(filepath);
    if (!ofs)
        throw std::runtime_error("SnapshotManager: cannot open file for writing: " + filepath);

    ofs << j.dump(2) << "\n";
}

// ─── load ─────────────────────────────────────────────────────────────────────

std::unordered_map<std::string, ValueEntry>
SnapshotManager::load(const std::string& filepath)
{
    std::ifstream ifs(filepath);
    if (!ifs)
        throw std::runtime_error("SnapshotManager: cannot open file for reading: " + filepath);

    json j;
    try
    {
        ifs >> j;
    }
    catch (const json::parse_error& e)
    {
        throw std::runtime_error(
            std::string("SnapshotManager: JSON parse error: ") + e.what());
    }

    std::unordered_map<std::string, ValueEntry> result;
    auto wallNow    = Clock::now();
    auto steadyNow  = std::chrono::steady_clock::now();

    for (auto& [key, obj] : j.items())
    {
        bool hasExpiry    = obj.value("has_expiry", false);
        long long epochMs = obj.value("expiry_epoch_ms", static_cast<long long>(-1));

        if (hasExpiry && epochMs >= 0)
        {
            // Reconstruct steady_clock expiry from stored wall-clock epoch.
            auto wallExpiry = Clock::time_point(std::chrono::milliseconds(epochMs));
            auto remaining  = wallExpiry - wallNow; // may be negative

            // Drop already-expired keys.
            if (remaining <= std::chrono::milliseconds(0))
                continue;

            auto steadyExpiry = steadyNow + remaining;
            result.emplace(key,
                           ValueEntry(obj.value("value", std::string{}), steadyExpiry));
        }
        else
        {
            result.emplace(key, ValueEntry(obj.value("value", std::string{})));
        }
    }

    return result;
}
