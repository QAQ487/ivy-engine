// GPU skin palette slots (engine/rendering/model/skin_palette.h).
//   g++ -std=c++20 -I. tests/skin_palette_test.cpp -o /tmp/skin_palette_test && /tmp/skin_palette_test
#include "engine/rendering/model/skin_palette.h"

#include <cstdio>
#include <set>

static int g_failed = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failed; } } while (0)

int main() {
    using namespace skin_palette;
    {
        const Map empty = Build({});
        CHECK(empty.count == 0 && empty.Slot(0) == -1);
    }
    {
        // Two meshes x three bones: mesh 0 uses bone 1, mesh 1 uses bones 0 and 2.
        const Map map = Build({0, 1, 0, 1, 0, 1});
        CHECK(map.count == 3);
        CHECK(map.Slot(0) == -1 && map.Slot(2) == -1 && map.Slot(4) == -1);
        CHECK(map.Slot(1) == 0 && map.Slot(3) == 1 && map.Slot(5) == 2);
        CHECK(map.Slot(6) == -1);  // out of range
    }
    {
        // Every pair used: same order as mesh * boneCount + bone.
        const Map map = Build(std::vector<char>(104, 1));
        CHECK(map.count == 104);
        for (std::size_t i = 0; i < 104; ++i)
            CHECK(map.Slot(i) == static_cast<int>(i));
    }
    {
        // 12 parts x 22 bones is 264 pairs, over the 128 limit; few are used.
        std::vector<char> used(264, 0);
        std::size_t expected = 0;
        for (std::size_t i = 0; i < used.size(); i += 6) { used[i] = 1; ++expected; }
        const Map map = Build(used);
        std::set<int> slots;
        for (std::size_t i = 0; i < used.size(); ++i)
            if (used[i]) slots.insert(map.Slot(i));
        CHECK(map.count == expected && map.count <= 128);
        CHECK(slots.size() == expected);  // no two pairs share a slot
        CHECK(*slots.begin() == 0 && *slots.rbegin() == static_cast<int>(expected) - 1);
    }
    if (g_failed == 0) std::printf("skin_palette_test: all passed\n");
    return g_failed ? 1 : 0;
}
