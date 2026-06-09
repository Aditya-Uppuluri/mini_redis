# mini-redis 🔑

> A production-style in-memory key-value store built in C++17 — inspired by Redis.

[![Build](https://img.shields.io/badge/build-CMake-blue)](CMakeLists.txt)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-orange)](https://en.cppreference.com/w/cpp/17)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)

---

## Features

| Feature | Details |
|---|---|
| **O(1) GET / SET / DEL** | `std::unordered_map` hash-based indexing |
| **LRU eviction** | `std::list` + `std::unordered_map<key, iterator>` — O(1) promote & evict |
| **TTL expiration** | `SET key val EX 60` — lazy eviction on access + background GC |
| **Snapshot persistence** | `SAVE` / `LOAD` to `snapshot.json` via nlohmann/json |
| **Thread safety** | `std::shared_mutex` — multiple concurrent readers, single writer |
| **Interactive REPL** | Colored prompt, ASCII banner, full command set |
| **Unit tests** | GoogleTest — basic ops, LRU, TTL, concurrency |

---

## Architecture

```
┌────────────────────────────────────────────────────────────┐
│                      CommandProcessor                      │
│         (REPL — parses commands, formats output)           │
└────────────────────┬───────────────────────────────────────┘
                     │
┌────────────────────▼───────────────────────────────────────┐
│                      KeyValueStore                         │
│  ┌──────────────────────────────────────────────────────┐  │
│  │   std::unordered_map<string, ValueEntry>             │  │
│  │   + std::shared_mutex  (readers/writer lock)         │  │
│  └──────────────────────────────────────────────────────┘  │
│              │                    │               │         │
│   ┌──────────▼──────┐  ┌──────────▼─────┐  ┌─────▼──────┐ │
│   │   LRUCache      │  │   TTLManager   │  │ Snapshot   │ │
│   │  O(1) eviction  │  │  Background GC │  │ Manager    │ │
│   └─────────────────┘  └────────────────┘  └────────────┘ │
└────────────────────────────────────────────────────────────┘
```

### Data Structures

| Component | Structure | Operation |
|---|---|---|
| Main store | `unordered_map<string, ValueEntry>` | O(1) get/set/del |
| LRU order | `std::list<string>` | O(1) splice (promote/evict) |
| LRU lookup | `unordered_map<string, list::iterator>` | O(1) iterator access |
| TTL tracking | `unordered_map<string, time_point>` | O(1) per key |

---

## Build

### Prerequisites

- CMake ≥ 3.16
- C++17 compiler (GCC 9+, Clang 10+, MSVC 2019+)
- Internet connection (CMake will fetch GoogleTest and nlohmann/json)

### Steps

```bash
git clone https://github.com/Aditya-Uppuluri/mini_redis.git
cd mini_redis

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

### Run

```bash
./build/mini_redis
# or with a capacity limit:
./build/mini_redis --capacity 1000
```

### Tests

```bash
cd build
ctest --output-on-failure
```

---

## Command Reference

```
SET   <key> <value> [EX <seconds>]   Store value with optional TTL
GET   <key>                          Retrieve value  (nil if missing/expired)
DEL   <key>                          Delete key
EXISTS <key>                         1 if present, 0 if not
TTL   <key>                          Seconds remaining (-1=no ttl, -2=missing)
SIZE                                 Number of live keys
SAVE  [filepath]                     Snapshot to JSON (default: snapshots/snapshot.json)
LOAD  [filepath]                     Restore from JSON
HELP                                 Show help
EXIT | QUIT                          Exit REPL
```

### Example Session

```
mini-redis> SET user:1 Aditya
OK
mini-redis> GET user:1
Aditya
mini-redis> SET session:abc tok123 EX 60
OK
mini-redis> TTL session:abc
(integer) 59
mini-redis> EXISTS session:abc
(integer) 1
mini-redis> SIZE
(integer) 2
mini-redis> SAVE
OK  (saved to snapshots/snapshot.json)
mini-redis> DEL user:1
(integer) 1
mini-redis> EXIT
Bye!
```

---

## Project Structure

```
mini_redis/
├── CMakeLists.txt
├── README.md
├── include/
│   ├── ValueEntry.h        # ValueEntry struct (value + TTL metadata)
│   ├── LRUCache.h          # O(1) LRU eviction tracker
│   ├── TTLManager.h        # Per-key expiry + background GC thread
│   ├── SnapshotManager.h   # JSON persistence
│   ├── KeyValueStore.h     # Main store (integrates all components)
│   └── CommandProcessor.h  # Interactive REPL
├── src/
│   ├── LRUCache.cpp
│   ├── TTLManager.cpp
│   ├── SnapshotManager.cpp
│   ├── KeyValueStore.cpp
│   ├── CommandProcessor.cpp
│   └── main.cpp
├── tests/
│   ├── kvstore_tests.cpp   # Basic, TTL, concurrency tests
│   └── lru_tests.cpp       # LRU eviction + promotion tests
└── snapshots/              # Snapshot JSON files
```

---

## Concurrency Model

```
Multiple Readers  ────┐
                      │  std::shared_mutex
Single Writer ────────┤
                      │  shared_lock  → GET, EXISTS, TTL, SIZE
                      │  unique_lock  → SET, DEL, LOAD
```

---

## Resume Description

> Built a thread-safe in-memory key-value store in C++17 using hash-based indexing, LRU eviction, TTL expiration, and snapshot persistence. Designed O(1) retrieval and eviction operations using STL containers (`std::unordered_map`, `std::list`) and implemented concurrent read/write access using `std::shared_mutex`.

---

## License

MIT
