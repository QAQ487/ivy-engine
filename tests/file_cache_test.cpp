// file_cache_test.cpp
// Linux-runnable unit tests for engine/audio/file_cache.h (real files in a temp dir).
//
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/file_cache_test tests/file_cache_test.cpp
//   /tmp/file_cache_test

#include "engine/audio/file_cache.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

int main() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "ivy_file_cache_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path file = dir / "a.txt";
    const auto write = [&](const char* text) { std::ofstream(file, std::ios::binary) << text; };

    FileCache<std::string> cache;
    int loads = 0;
    const auto load = [&](const fs::path& p) -> std::shared_ptr<const std::string> {
        ++loads;
        std::ifstream in(p, std::ios::binary);
        std::string s((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (s == "bad") return nullptr;
        return std::make_shared<const std::string>(s);
    };

    Expect(!cache.Get(file, load) && loads == 0, "missing file is not loaded");
    write("one");
    auto first = cache.Get(file, load);
    Expect(first && *first == "one" && loads == 1, "first get loads");
    Expect(cache.Get(file, load) == first && loads == 1, "second get is shared, not reloaded");
    Expect(cache.Get(dir / "." / "a.txt", load) == first && loads == 1, "same file, other spelling");

    write("three");  // different size
    auto second = cache.Get(file, load);
    Expect(second && *second == "three" && loads == 2, "changed size reloads");
    Expect(*first == "one", "old holders keep the old data");

    write("seven");  // same size, newer time
    fs::last_write_time(file, fs::last_write_time(file) + std::chrono::seconds(5));
    second = cache.Get(file, load);
    Expect(second && *second == "seven" && loads == 3, "changed time reloads");

    write("bad");
    Expect(!cache.Get(file, load), "failed load returns null");
    Expect(!cache.Get(file, load) && loads == 5, "failures are not cached");

    write("kept");
    second = cache.Get(file, load);
    cache.DropUnused();
    Expect(cache.Size() == 1, "held value stays");
    second.reset();
    cache.DropUnused();
    Expect(cache.Size() == 0, "unheld value is dropped");

    fs::remove_all(dir);
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("file_cache_test: all checks passed\n");
    return 0;
}
