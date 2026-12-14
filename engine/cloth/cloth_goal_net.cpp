// cloth_goal_net.cpp
// Football goal net builder (ADR 0012). See cloth_goal_net.h for the layout.

#include "engine/cloth/cloth_goal_net.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>

namespace cloth {

namespace {

struct ProfilePoint {
    float y = 0.0f;
    float z = 0.0f;
};

float Clamp(float value, float fallback, float lo, float hi) {
    if (!std::isfinite(value)) return fallback;
    return std::min(std::max(value, lo), hi);
}

int Cells(float length, float cell) {
    return std::max(1, static_cast<int>(std::lround(length / cell)));
}

struct Layout {
    int columns = 1;   // sheet cells along X
    int roofRows = 0;  // sheet cells on the roof
    int backRows = 1;  // sheet cells on the back
    int sideCells = 1; // longest side panel row, in cells
};

float BackLength(const GoalNetDesc& d) {
    const float dz = d.depthBottom - d.depthTop;
    return std::sqrt(d.height * d.height + dz * dz);
}

ProfilePoint LerpPoint(ProfilePoint a, ProfilePoint b, float t) {
    return {a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

Layout ComputeLayout(const GoalNetDesc& d) {
    Layout l;
    l.columns = Cells(d.width, d.cellSize);
    l.roofRows = d.depthTop > 0.0f ? Cells(d.depthTop, d.cellSize) : 0;
    l.backRows = Cells(BackLength(d), d.cellSize);
    // Side rows run from the post to the profile: at most depthBottom long.
    l.sideCells = Cells(std::max(d.depthTop, d.depthBottom), d.cellSize);
    return l;
}

int EstimateParticles(const Layout& l) {
    const int rows = l.roofRows + l.backRows + 1;
    return (l.columns + 1) * rows + 2 * rows * (l.sideCells + 1);
}

struct Uv {
    float u = 0.0f;
    float v = 0.0f;
};

class Builder {
public:
    explicit Builder(Cloth& out) : m_out(out) {}

    uint32_t Add(Vec3 p, bool pinned) {
        m_out.rest.push_back(p);
        m_pinned.push_back(pinned);
        return static_cast<uint32_t>(m_out.rest.size() - 1);
    }

    // One panel: a grid of particle indices with a texture coordinate per grid node
    // (rows x cols, row-major). Adds springs, render vertices and triangles.
    void Connect(const std::vector<uint32_t>& grid, const std::vector<Uv>& uv, int rows, int cols) {
        auto at = [&](int r, int c) { return grid[static_cast<size_t>(r) * cols + c]; };

        // Render vertices: one per distinct particle of this panel (a collapsed side-panel
        // corner row repeats one particle; it keeps the first node's coordinate).
        std::vector<uint32_t> vertex(grid.size());
        std::unordered_map<uint32_t, uint32_t> panelVertex; // particle -> vertex
        for (size_t i = 0; i < grid.size(); ++i) {
            auto found = panelVertex.find(grid[i]);
            if (found == panelVertex.end()) {
                const uint32_t created = static_cast<uint32_t>(m_out.vertexParticle.size());
                m_out.vertexParticle.push_back(grid[i]);
                m_out.u.push_back(uv[i].u);
                m_out.v.push_back(uv[i].v);
                found = panelVertex.emplace(grid[i], created).first;
            }
            vertex[i] = found->second;
        }
        auto vtx = [&](int r, int c) { return vertex[static_cast<size_t>(r) * cols + c]; };

        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                if (c + 1 < cols) AddSpring(at(r, c), at(r, c + 1), SpringKind::Structural);
                if (r + 1 < rows) AddSpring(at(r, c), at(r + 1, c), SpringKind::Structural);
                if (r + 1 < rows && c + 1 < cols) {
                    AddSpring(at(r, c), at(r + 1, c + 1), SpringKind::Shear);
                    AddSpring(at(r, c + 1), at(r + 1, c), SpringKind::Shear);
                    AddTriangle(vtx(r, c), vtx(r + 1, c), vtx(r + 1, c + 1));
                    AddTriangle(vtx(r, c), vtx(r + 1, c + 1), vtx(r, c + 1));
                }
                if (c + 2 < cols) AddSpring(at(r, c), at(r, c + 2), SpringKind::Bend);
                if (r + 2 < rows) AddSpring(at(r, c), at(r + 2, c), SpringKind::Bend);
            }
        }
    }

    // A panel made of rows with different node counts (side panels). Each row is a list
    // of particles ordered by `along` (texture u); consecutive rows are joined by a
    // triangle strip that always advances the node with the smaller `along`. Springs:
    // every triangle edge (structural) and, across each edge shared by two triangles,
    // the two opposite corners (bend).
    void ConnectRows(const std::vector<std::vector<uint32_t>>& rows,
                     const std::vector<std::vector<Uv>>& uv) {
        std::vector<std::vector<uint32_t>> vertexRows(rows.size());
        std::unordered_map<uint32_t, uint32_t> panelVertex;
        for (size_t r = 0; r < rows.size(); ++r) {
            for (size_t i = 0; i < rows[r].size(); ++i) {
                auto found = panelVertex.find(rows[r][i]);
                if (found == panelVertex.end()) {
                    const uint32_t created = static_cast<uint32_t>(m_out.vertexParticle.size());
                    m_out.vertexParticle.push_back(rows[r][i]);
                    m_out.u.push_back(uv[r][i].u);
                    m_out.v.push_back(uv[r][i].v);
                    found = panelVertex.emplace(rows[r][i], created).first;
                }
                vertexRows[r].push_back(found->second);
            }
        }

        std::vector<std::array<uint32_t, 3>> tris; // particles
        for (size_t r = 0; r + 1 < rows.size(); ++r) {
            const auto& ra = rows[r];
            const auto& rb = rows[r + 1];
            size_t i = 0, j = 0;
            while (i + 1 < ra.size() || j + 1 < rb.size()) {
                bool advanceA;
                if (i + 1 >= ra.size()) advanceA = false;
                else if (j + 1 >= rb.size()) advanceA = true;
                else advanceA = uv[r][i + 1].u <= uv[r + 1][j + 1].u;
                uint32_t va, vb, vc;
                if (advanceA) {
                    va = vertexRows[r][i]; vb = vertexRows[r][i + 1]; vc = vertexRows[r + 1][j];
                    ++i;
                } else {
                    va = vertexRows[r][i]; vb = vertexRows[r + 1][j + 1]; vc = vertexRows[r + 1][j];
                    ++j;
                }
                if (AddTriangle(va, vb, vc)) {
                    tris.push_back({m_out.vertexParticle[va], m_out.vertexParticle[vb], m_out.vertexParticle[vc]});
                }
            }
        }

        // Edges -> structural springs; shared edges -> bend springs between opposite corners.
        std::unordered_map<uint64_t, uint32_t> edgeOpposite; // edge key -> first opposite corner
        auto key = [](uint32_t a, uint32_t b) {
            return (static_cast<uint64_t>(std::min(a, b)) << 32) | std::max(a, b);
        };
        for (const auto& t : tris) {
            for (int e = 0; e < 3; ++e) {
                const uint32_t a = t[e], b = t[(e + 1) % 3], opposite = t[(e + 2) % 3];
                AddSpring(a, b, SpringKind::Structural);
                auto found = edgeOpposite.find(key(a, b));
                if (found == edgeOpposite.end()) {
                    edgeOpposite.emplace(key(a, b), opposite);
                } else {
                    AddSpring(found->second, opposite, SpringKind::Bend);
                }
            }
        }
    }

    // Area-weighted masses, winding facing away from `inside`, pins; then Finalize.
    bool Finish(float totalMass, Vec3 inside) {
        const size_t n = m_out.rest.size();
        std::vector<float> area(n, 0.0f);
        float totalArea = 0.0f;
        for (size_t t = 0; t < m_out.indices.size(); t += 3) {
            const uint32_t pa = m_out.vertexParticle[m_out.indices[t]];
            const uint32_t pb = m_out.vertexParticle[m_out.indices[t + 1]];
            const uint32_t pc = m_out.vertexParticle[m_out.indices[t + 2]];
            const Vec3 nrm = Cross(m_out.rest[pb] - m_out.rest[pa], m_out.rest[pc] - m_out.rest[pa]);
            const Vec3 centre = (m_out.rest[pa] + m_out.rest[pb] + m_out.rest[pc]) * (1.0f / 3.0f);
            if (Dot(nrm, centre - inside) < 0.0f) std::swap(m_out.indices[t + 1], m_out.indices[t + 2]);
            const float triArea = 0.5f * Length(nrm);
            area[pa] += triArea / 3.0f;
            area[pb] += triArea / 3.0f;
            area[pc] += triArea / 3.0f;
            totalArea += triArea;
        }
        if (!(totalArea > 0.0f)) return false;
        const float density = totalMass / totalArea;
        const float floorMass = 0.1f * totalMass / static_cast<float>(n);
        m_out.mass.resize(n);
        m_out.invMass.resize(n);
        for (size_t i = 0; i < n; ++i) {
            m_out.mass[i] = std::max(area[i] * density, floorMass);
            m_out.invMass[i] = m_pinned[i] ? 0.0f : 1.0f / m_out.mass[i];
        }
        return Finalize(m_out);
    }

private:
    void AddSpring(uint32_t a, uint32_t b, SpringKind kind) {
        if (a == b) return;
        const uint64_t key = (static_cast<uint64_t>(std::min(a, b)) << 32) | std::max(a, b);
        if (!m_springKeys.insert(key).second) return;
        Spring s;
        s.a = a;
        s.b = b;
        s.kind = kind;
        m_out.springs.push_back(s);
    }

    bool AddTriangle(uint32_t va, uint32_t vb, uint32_t vc) {
        const uint32_t a = m_out.vertexParticle[va];
        const uint32_t b = m_out.vertexParticle[vb];
        const uint32_t c = m_out.vertexParticle[vc];
        if (a == b || b == c || a == c) return false;
        const Vec3 nrm = Cross(m_out.rest[b] - m_out.rest[a], m_out.rest[c] - m_out.rest[a]);
        if (!(Length(nrm) > 1.0e-8f)) return false;
        m_out.indices.push_back(va);
        m_out.indices.push_back(vb);
        m_out.indices.push_back(vc);
        return true;
    }

    Cloth& m_out;
    std::vector<bool> m_pinned;
    std::unordered_set<uint64_t> m_springKeys;
};

} // namespace

GoalNetDesc SanitizeGoalNetDesc(const GoalNetDesc& in) {
    const GoalNetDesc d;
    GoalNetDesc s;
    s.width = Clamp(in.width, d.width, 0.5f, 30.0f);
    s.height = Clamp(in.height, d.height, 0.3f, 10.0f);
    s.depthTop = Clamp(in.depthTop, d.depthTop, 0.0f, 10.0f);
    s.depthBottom = Clamp(in.depthBottom, d.depthBottom, 0.1f, 10.0f);
    s.cellSize = Clamp(in.cellSize, d.cellSize, 0.03f, 2.0f);
    s.mass = Clamp(in.mass, d.mass, 0.01f, 1000.0f);
    s.uvTileSize = Clamp(in.uvTileSize, d.uvTileSize, 0.01f, 100.0f);
    s.pinBackTop = in.pinBackTop;
    s.sheet = in.sheet;
    s.depth = Clamp(in.depth, d.depth, 0.3f, 30.0f);
    s.pinEdges = in.pinEdges;
    auto particles = [&s]() {
        return s.sheet ? (Cells(s.width, s.cellSize) + 1) * (Cells(s.depth, s.cellSize) + 1)
                       : EstimateParticles(ComputeLayout(s));
    };
    while (particles() > kMaxGoalNetParticles) s.cellSize *= 1.25f;
    return s;
}

namespace {

// One horizontal grid at y = height; normals face up.
bool BuildSheet(const GoalNetDesc& d, Cloth& out) {
    const int cols = Cells(d.width, d.cellSize) + 1;
    const int rows = Cells(d.depth, d.cellSize) + 1;
    const float invTile = 1.0f / d.uvTileSize;
    Builder b(out);
    std::vector<uint32_t> grid(static_cast<size_t>(rows) * cols);
    std::vector<Uv> uv(grid.size());
    for (int r = 0; r < rows; ++r) {
        const bool edgeRow = r == 0 || r == rows - 1;
        for (int c = 0; c < cols; ++c) {
            const bool edgeColumn = c == 0 || c == cols - 1;
            const float x = d.width * (static_cast<float>(c) / static_cast<float>(cols - 1) - 0.5f);
            const float z = d.depth * (static_cast<float>(r) / static_cast<float>(rows - 1) - 0.5f);
            const size_t node = static_cast<size_t>(r) * cols + c;
            grid[node] = b.Add({x, d.height, z},
                               d.pinEdges ? (edgeRow || edgeColumn) : (edgeRow && edgeColumn));
            uv[node] = {x * invTile, z * invTile};
        }
    }
    b.Connect(grid, uv, rows, cols);
    return b.Finish(d.mass, {0.0f, d.height - 1.0f, 0.0f});
}

} // namespace

bool BuildGoalNet(const GoalNetDesc& rawDesc, Cloth& out) {
    out = Cloth{};
    const GoalNetDesc d = SanitizeGoalNetDesc(rawDesc);
    if (d.sheet)
        return BuildSheet(d, out);
    const Layout l = ComputeLayout(d);
    const int rows = l.roofRows + l.backRows + 1; // sheet particle rows
    const int cols = l.columns + 1;
    const float halfW = 0.5f * d.width;
    const float invTile = 1.0f / d.uvTileSize;

    // Profile A (sheet): crossbar -> roof -> back -> ground. Row r is on the roof for
    // r <= roofRows, so the roof / back corner is exactly row roofRows.
    const ProfilePoint crossbar{d.height, 0.0f};
    const ProfilePoint backTop{d.height, d.depthTop};
    const ProfilePoint backBottom{0.0f, d.depthBottom};
    std::vector<ProfilePoint> profile(rows);
    std::vector<float> arc(rows);
    const float roofLen = d.depthTop;
    const float backLen = BackLength(d);
    for (int r = 0; r < rows; ++r) {
        if (r <= l.roofRows && l.roofRows > 0) {
            const float t = static_cast<float>(r) / static_cast<float>(l.roofRows);
            profile[r] = LerpPoint(crossbar, backTop, t);
            arc[r] = roofLen * t;
        } else {
            const float t = static_cast<float>(r - l.roofRows) / static_cast<float>(l.backRows);
            profile[r] = LerpPoint(backTop, backBottom, t);
            arc[r] = roofLen + backLen * t;
        }
    }

    Builder b(out);

    // Roof + back sheet.
    std::vector<uint32_t> sheet(static_cast<size_t>(rows) * cols);
    std::vector<Uv> sheetUv(sheet.size());
    for (int r = 0; r < rows; ++r) {
        const bool pinnedRow = r == 0 || r == rows - 1 || (d.pinBackTop && r == l.roofRows);
        for (int c = 0; c < cols; ++c) {
            const float x = -halfW + d.width * static_cast<float>(c) / static_cast<float>(l.columns);
            const size_t node = static_cast<size_t>(r) * cols + c;
            sheet[node] = b.Add({x, profile[r].y, profile[r].z}, pinnedRow);
            sheetUv[node] = {x * invTile, arc[r] * invTile};
        }
    }
    b.Connect(sheet, sheetUv, rows, cols);

    // Side panels: horizontal rows. The top row (y = height) runs from the post top along
    // the roof edge (the sheet's roof edge particles); each back row r runs at the
    // sheet row's height from the post (pinned) to the sheet's edge particle; the ground
    // row (y = 0) is pinned from the post foot to the back corner. Row node counts follow
    // the row length, so no spring is much shorter than a cell.
    for (int side = 0; side < 2; ++side) {
        const int edgeColumn = side == 0 ? 0 : l.columns;
        const float x = side == 0 ? -halfW : halfW;
        auto edge = [&](int r) { return sheet[static_cast<size_t>(r) * cols + edgeColumn]; };
        std::vector<std::vector<uint32_t>> sideRows;
        std::vector<std::vector<Uv>> sideUv;

        // Top row: roof edge particles (row 0 is the crossbar corner on the post).
        sideRows.emplace_back();
        sideUv.emplace_back();
        for (int r = 0; r <= l.roofRows; ++r) {
            sideRows.back().push_back(edge(r));
            sideUv.back().push_back({profile[r].z * invTile, profile[r].y * invTile});
        }
        // Back rows, ending at the ground row.
        for (int r = l.roofRows + 1; r < rows; ++r) {
            const float y = profile[r].y;
            const float zEnd = profile[r].z;
            const bool groundRow = r == rows - 1;
            const int segments = Cells(zEnd, d.cellSize);
            sideRows.emplace_back();
            sideUv.emplace_back();
            for (int i = 0; i <= segments; ++i) {
                const float z = zEnd * static_cast<float>(i) / static_cast<float>(segments);
                const uint32_t index = i == segments ? edge(r) : b.Add({x, y, z}, i == 0 || groundRow);
                sideRows.back().push_back(index);
                sideUv.back().push_back({z * invTile, y * invTile});
            }
        }
        b.ConnectRows(sideRows, sideUv);
    }

    // Inside the goal: centroid of the convex side profile (0,0) (h,0) (h,dT) (0,dB).
    const Vec3 inside{0.0f, 0.5f * d.height, 0.25f * (d.depthTop + d.depthBottom)};
    return b.Finish(d.mass, inside);
}

} // namespace cloth
