// file_cache.h
// Keeps one decoded copy of each file, re-decoding when its size or write time
// changes. Used by AudioManager for WAV data. No Windows dependency, so it is
// unit-testable on Linux. Not thread-safe.

#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <system_error>
#include <unordered_map>

template <class T>
class FileCache {
public:
    // The cached value for file, or load(file) (a shared_ptr<const T>, null on
    // failure) when it is new or changed. Null if the file cannot be read;
    // failures are not cached.
    template <class Load>
    std::shared_ptr<const T> Get(const std::filesystem::path& file, Load&& load) {
        std::error_code ec;
        const std::filesystem::path full = std::filesystem::absolute(file, ec).lexically_normal();
        if (ec) return nullptr;
        const auto time = std::filesystem::last_write_time(full, ec);
        if (ec) return nullptr;
        const std::uintmax_t size = std::filesystem::file_size(full, ec);
        if (ec) return nullptr;

        const auto found = m_entries.find(full.native());
        if (found != m_entries.end() && found->second.time == time && found->second.size == size)
            return found->second.value;

        std::shared_ptr<const T> value = load(full);
        if (value)
            m_entries[full.native()] = Entry{ value, time, size };
        return value;
    }

    // Forgets every value nothing else holds.
    void DropUnused() {
        for (auto it = m_entries.begin(); it != m_entries.end();) {
            if (it->second.value.use_count() == 1) it = m_entries.erase(it);
            else ++it;
        }
    }

    std::size_t Size() const { return m_entries.size(); }

private:
    struct Entry {
        std::shared_ptr<const T> value;
        std::filesystem::file_time_type time;
        std::uintmax_t size = 0;
    };
    std::unordered_map<std::filesystem::path::string_type, Entry> m_entries;
};
