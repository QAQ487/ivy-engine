// patrol_route.h
// Patrol route following: which waypoint a mover heads for, when it has arrived, how long
// it waits there and which point comes next. The route itself is the PatrolRoute component
// (engine/ecs/patrol_component.h); every mover keeps its own Cursor, so several can share
// one route. The mover's script does the moving. Distances are horizontal (world X / Z).
// Pure and header-only (also compiled into GameScripts), Linux-tested:
// tests/patrol_route_test.cpp.
#pragma once

#include <cmath>
#include <string>

namespace patrol {

enum class Mode : int {
    Loop = 0,      // last point -> first point
    PingPong = 1,  // back and forth
    Once = 2,      // stop at the last point
};

inline const char* ModeId(Mode mode) {
    switch (mode) {
    case Mode::PingPong: return "pingPong";
    case Mode::Once: return "once";
    default: return "loop";
    }
}

// Unknown ids read as Loop.
inline Mode ModeFromId(const std::string& id) {
    if (id == "pingPong") return Mode::PingPong;
    if (id == "once") return Mode::Once;
    return Mode::Loop;
}

inline constexpr float kMinArriveRadius = 0.05f;
inline constexpr float kMaxArriveRadius = 50.0f;
inline constexpr float kMaxWaitSeconds = 3600.0f;

inline float ClampFinite(float value, float lo, float hi, float fallback) {
    if (!std::isfinite(value)) return fallback;
    return value < lo ? lo : (value > hi ? hi : value);
}

// Both structs cross the GameScripts boundary (ScriptApi_PatrolRouteGetPoints): keep them
// plain and do not change their layout.
struct Point {
    float x = 0.0f, y = 0.0f, z = 0.0f;  // world position
    float waitSeconds = 0.0f;            // pause after arriving
};

struct Settings {
    Mode mode = Mode::Loop;
    float arriveRadius = 0.3f;  // metres
};

// Where one mover is on a route. A new Cursor starts at the first point.
struct Cursor {
    int index = 0;      // point being walked to (or waited at)
    int direction = 1;  // -1 on the way back of a PingPong route
    float waitLeft = 0.0f;
    bool waiting = false;
    bool finished = false;  // Once route walked to its end, or a one-point route reached
};

struct Step {
    bool move = false;  // walk towards target this frame
    Point target;
    int arrivedAt = -1;  // index of the point reached this frame, else -1
};

// Index of the point nearest to (x, z), or -1 for an empty route. Start a Cursor there to
// join a route part-way.
inline int NearestPoint(const Point* points, int count, float x, float z) {
    int best = -1;
    float bestSq = 0.0f;
    for (int i = 0; points && i < count; ++i) {
        const float dx = points[i].x - x, dz = points[i].z - z;
        const float sq = dx * dx + dz * dz;
        if (best < 0 || sq < bestSq) {
            best = i;
            bestSq = sq;
        }
    }
    return best;
}

// Moves the cursor to the next point of a route.
inline void Advance(Cursor& cursor, int count, Mode mode) {
    if (count <= 1) {  // nowhere else to go
        cursor.finished = true;
        return;
    }
    if (mode == Mode::PingPong) {
        if (cursor.index >= count - 1) cursor.direction = -1;
        else if (cursor.index <= 0) cursor.direction = 1;
        cursor.index += cursor.direction;
    } else if (cursor.index < count - 1) {
        ++cursor.index;
    } else if (mode == Mode::Loop) {
        cursor.index = 0;
    } else {
        cursor.finished = true;
    }
}

// Call once per frame with the mover's world position. dt 0 (paused game) keeps waiting.
inline Step Update(Cursor& cursor, const Point* points, int count, const Settings& settings,
                   float x, float z, float dt) {
    Step step;
    if (!points || count <= 0 || cursor.finished)
        return step;
    if (cursor.index < 0) cursor.index = 0;
    if (cursor.index >= count) cursor.index = count - 1;  // the route lost points

    if (cursor.waiting) {
        cursor.waitLeft -= dt;
        if (cursor.waitLeft > 0.0f)
            return step;
        cursor.waiting = false;
        Advance(cursor, count, settings.mode);
    } else {
        const Point& p = points[cursor.index];
        const float dx = p.x - x, dz = p.z - z;
        const float radius =
            settings.arriveRadius > kMinArriveRadius ? settings.arriveRadius : kMinArriveRadius;
        if (dx * dx + dz * dz <= radius * radius) {
            step.arrivedAt = cursor.index;
            if (p.waitSeconds > 0.0f) {
                cursor.waiting = true;
                cursor.waitLeft = p.waitSeconds;
                return step;
            }
            Advance(cursor, count, settings.mode);
        }
    }
    if (cursor.finished)
        return step;
    step.move = true;
    step.target = points[cursor.index];
    return step;
}

}  // namespace patrol
