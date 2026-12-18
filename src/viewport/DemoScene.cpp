#include "DemoScene.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace nstl::cfd {

namespace {
constexpr float kPi = 3.14159265358979f;
constexpr float kPipeR = 0.28f;

float bumpY(float x) { return -0.45f + 0.22f * std::exp(-x * x * 3.5f); }

Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

Vec3 normalized(Vec3 v) {
    const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (l > 1e-9f) for (float& c : v) c /= l;
    return v;
}

using ParamSurface = std::function<Vec3(float, float)>; // (u, v) in [0,1]^2
using KeepCell = std::function<bool(const Vec3&)>;

// Samples a parametric surface into quads with finite-difference normals.
void addGrid(QVector<SceneVertex>& out, int nu, int nv, const ParamSurface& f, const KeepCell& keep = {}) {
    auto vertex = [&](float u, float v) {
        const float e = 1e-3f;
        const Vec3 p = f(u, v);
        const float u0 = std::max(0.0f, u - e), u1 = std::min(1.0f, u + e);
        const float v0 = std::max(0.0f, v - e), v1 = std::min(1.0f, v + e);
        const Vec3 a = f(u0, v), b = f(u1, v), c = f(u, v0), d = f(u, v1);
        return SceneVertex{p, normalized(cross({b[0] - a[0], b[1] - a[1], b[2] - a[2]},
                                               {d[0] - c[0], d[1] - c[1], d[2] - c[2]}))};
    };
    for (int i = 0; i < nu; ++i) {
        for (int j = 0; j < nv; ++j) {
            const float u0 = float(i) / nu, u1 = float(i + 1) / nu;
            const float v0 = float(j) / nv, v1 = float(j + 1) / nv;
            if (keep && !keep(f((u0 + u1) / 2, (v0 + v1) / 2))) continue;
            out << vertex(u0, v0) << vertex(u1, v0) << vertex(u1, v1) << vertex(u0, v1);
        }
    }
}

// Planar disc with an O-grid pattern (square core mapped to the circle).
void addDisc(QVector<SceneVertex>& out, float x, float nx) {
    const int first = out.size();
    addGrid(out, 14, 14, [x](float u, float v) -> Vec3 {
        const float a = 2 * u - 1, b = 2 * v - 1;
        return {x, kPipeR * a * std::sqrt(1 - b * b / 2), kPipeR * b * std::sqrt(1 - a * a / 2)};
    });
    for (int i = first; i < out.size(); ++i) out[i].normal = {nx, 0, 0};
}

bool inHeatSink(const Vec3& p) {
    return std::abs(p[0]) < 0.42f && p[1] < -0.08f && std::abs(p[2]) < 0.28f;
}

ParamSurface plane(Vec3 origin, Vec3 du, Vec3 dv) {
    return [=](float u, float v) -> Vec3 {
        return {origin[0] + du[0] * u + dv[0] * v, origin[1] + du[1] * u + dv[1] * v, origin[2] + du[2] * u + dv[2] * v};
    };
}
} // namespace

Vec3 DemoScene::halfExtents(SampleGeometryType type) {
    switch (type) {
        case SampleGeometryType::Pipe: return {2.0f, kPipeR, kPipeR};
        case SampleGeometryType::HeatedBlock: return {1.8f, 0.5f, 0.5f};
        case SampleGeometryType::ChannelBump: return {2.0f, 0.55f, 0.4f};
    }
    return {2.0f, 0.5f, 0.5f};
}

QVector<SceneSurface> DemoScene::buildSurfaces(SampleGeometryType type) {
    QVector<SceneSurface> out;
    auto add = [&](int patch, int region, bool enclosure, const std::function<void(QVector<SceneVertex>&)>& fill,
                   bool onlySelected = false) {
        SceneSurface s;
        s.patchIndex = patch;
        s.regionIndex = region;
        s.enclosure = enclosure;
        s.onlyWhenSelected = onlySelected;
        fill(s.quads);
        // Two-sided lighting picks the side from the winding, so it must agree with the normals.
        for (int i = 0; i + 3 < s.quads.size(); i += 4) {
            const Vec3 &a = s.quads[i].pos, &b = s.quads[i + 1].pos, &c = s.quads[i + 2].pos, &n = s.quads[i].normal;
            const Vec3 g = cross({b[0] - a[0], b[1] - a[1], b[2] - a[2]}, {c[0] - a[0], c[1] - a[1], c[2] - a[2]});
            if (g[0] * n[0] + g[1] * n[1] + g[2] * n[2] < 0) std::swap(s.quads[i + 1], s.quads[i + 3]);
        }
        out.push_back(s);
    };
    using Q = QVector<SceneVertex>;

    if (type == SampleGeometryType::Pipe) {
        add(0, 0, false, [](Q& q) { addDisc(q, -2.0f, -1.0f); });
        add(1, 0, false, [](Q& q) { addDisc(q, 2.0f, 1.0f); });
        add(2, 0, true, [](Q& q) {
            const int first = q.size();
            addGrid(q, 44, 40, [](float u, float v) -> Vec3 {
                const float a = 2 * kPi * v;
                return {-2.0f + 4.0f * u, kPipeR * std::cos(a), kPipeR * std::sin(a)};
            });
            for (int i = first; i < q.size(); ++i) q[i].normal = normalized({0, q[i].pos[1], q[i].pos[2]});
        });
        add(3, 0, true, [](Q& q) { addGrid(q, 44, 14, plane({-2, -kPipeR, 0}, {4, 0, 0}, {0, 2 * kPipeR, 0})); }, true);
    } else if (type == SampleGeometryType::HeatedBlock) {
        add(0, 0, true, [](Q& q) { addGrid(q, 14, 14, plane({-1.8f, -0.5f, -0.5f}, {0, 1, 0}, {0, 0, 1})); });
        add(1, 0, true, [](Q& q) { addGrid(q, 14, 14, plane({1.8f, -0.5f, -0.5f}, {0, 1, 0}, {0, 0, 1})); });
        add(2, 0, false, [](Q& q) {
            // floor around the heat sink footprint
            addGrid(q, 23, 18, plane({-1.8f, -0.5f, -0.5f}, {1.38f, 0, 0}, {0, 0, 1}));
            addGrid(q, 23, 18, plane({0.42f, -0.5f, -0.5f}, {1.38f, 0, 0}, {0, 0, 1}));
            addGrid(q, 14, 4, plane({-0.42f, -0.5f, -0.5f}, {0.84f, 0, 0}, {0, 0, 0.22f}));
            addGrid(q, 14, 4, plane({-0.42f, -0.5f, 0.28f}, {0.84f, 0, 0}, {0, 0, 0.22f}));
        });
        add(2, 0, true, [](Q& q) { addGrid(q, 40, 12, plane({-1.8f, 0.5f, -0.5f}, {3.6f, 0, 0}, {0, 0, 1})); });
        add(3, 1, false, [](Q& q) {
            addGrid(q, 14, 8, plane({-0.42f, -0.5f, -0.28f}, {0.84f, 0, 0}, {0, 0.42f, 0}));
            addGrid(q, 14, 8, plane({-0.42f, -0.5f, 0.28f}, {0.84f, 0, 0}, {0, 0.42f, 0}));
            addGrid(q, 14, 10, plane({-0.42f, -0.08f, -0.28f}, {0.84f, 0, 0}, {0, 0, 0.56f}));
            addGrid(q, 8, 10, plane({-0.42f, -0.5f, -0.28f}, {0, 0.42f, 0}, {0, 0, 0.56f}));
            addGrid(q, 8, 10, plane({0.42f, -0.5f, -0.28f}, {0, 0.42f, 0}, {0, 0, 0.56f}));
        });
        add(4, 0, true, [](Q& q) {
            addGrid(q, 40, 12, plane({-1.8f, -0.5f, -0.5f}, {3.6f, 0, 0}, {0, 1, 0}));
            addGrid(q, 40, 12, plane({-1.8f, -0.5f, 0.5f}, {3.6f, 0, 0}, {0, 1, 0}));
        });
    } else {
        auto face = [](float x) {
            return [x](Q& q) {
                addGrid(q, 14, 12, [x](float u, float v) -> Vec3 {
                    return {x, bumpY(x) + (0.55f - bumpY(x)) * u, -0.4f + 0.8f * v};
                });
            };
        };
        add(0, 0, true, face(-2.0f));
        add(1, 0, true, face(2.0f));
        add(2, 0, false, [](Q& q) {
            addGrid(q, 72, 18, [](float u, float v) -> Vec3 {
                const float x = -2.0f + 4.0f * u;
                return {x, bumpY(x), -0.4f + 0.8f * v};
            });
        });
        add(3, 0, true, [](Q& q) { addGrid(q, 44, 12, plane({-2, 0.55f, -0.4f}, {4, 0, 0}, {0, 0, 0.8f})); });
    }
    return out;
}

QVector<SceneVertex> DemoScene::buildSlice(SampleGeometryType type, const QString& axis, double position) {
    QVector<SceneVertex> q;
    const Vec3 h = halfExtents(type);
    const float s = std::clamp(static_cast<float>(position) * 2.0f - 1.0f, -0.98f, 0.98f);
    const bool pipe = type == SampleGeometryType::Pipe;
    const bool bump = type == SampleGeometryType::ChannelBump;

    if (axis == "X") {
        const float x = s * h[0];
        if (pipe) addDisc(q, x, 1.0f);
        else if (bump) addGrid(q, 40, 30, plane({x, bumpY(x), -h[2]}, {0, h[1] - bumpY(x), 0}, {0, 0, 2 * h[2]}));
        else addGrid(q, 50, 50, plane({x, -h[1], -h[2]}, {0, 2 * h[1], 0}, {0, 0, 2 * h[2]}),
                     [](const Vec3& p) { return !inHeatSink(p); });
    } else if (axis == "Y") {
        const float y = bump ? -0.45f + (s + 1.0f) * 0.5f : s * h[1];
        const float w = pipe ? std::sqrt(std::max(0.0f, kPipeR * kPipeR - y * y)) : h[2];
        addGrid(q, bump ? 160 : 60, 50, plane({-h[0], y, -w}, {2 * h[0], 0, 0}, {0, 0, 2 * w}),
                [&](const Vec3& p) { return insideFluid(p, type) || pipe; });
    } else {
        const float z = s * h[2];
        if (bump) {
            addGrid(q, 90, 34, [z](float u, float v) -> Vec3 {
                const float x = -2.0f + 4.0f * u;
                return {x, bumpY(x) + (0.55f - bumpY(x)) * v, z};
            });
        } else {
            const float w = pipe ? std::sqrt(std::max(0.0f, kPipeR * kPipeR - z * z)) : h[1];
            addGrid(q, 60, 50, plane({-h[0], -w, z}, {2 * h[0], 0, 0}, {0, 2 * w, 0}),
                    [&](const Vec3& p) { return insideFluid(p, type) || pipe; });
        }
    }
    return q;
}

bool DemoScene::insideFluid(const Vec3& p, SampleGeometryType type) {
    if (type == SampleGeometryType::Pipe) return p[1] * p[1] + p[2] * p[2] < kPipeR * kPipeR;
    if (type == SampleGeometryType::HeatedBlock) return !inHeatSink(p);
    return p[1] > bumpY(p[0]);
}

QVector<QVector<Vec3>> DemoScene::streamlines(SampleGeometryType type) {
    QVector<QVector<Vec3>> lines;
    auto trace = [&](const std::function<Vec3(float)>& f) {
        QVector<Vec3> l;
        for (int i = 0; i <= 80; ++i) l << f(-1.0f + 2.0f * i / 80.0f);
        lines << l;
    };
    if (type == SampleGeometryType::Pipe) {
        for (float r : {0.0f, 0.1f, 0.19f, 0.25f}) {
            const int n = r == 0.0f ? 1 : 8;
            for (int k = 0; k < n; ++k) {
                const float a = 2 * kPi * k / n + r * 3.0f;
                trace([=](float t) -> Vec3 { return {1.98f * t, r * std::cos(a + 0.5f * t), r * std::sin(a + 0.5f * t)}; });
            }
        }
    } else if (type == SampleGeometryType::HeatedBlock) {
        for (float z : {-0.36f, -0.18f, 0.0f, 0.18f, 0.36f}) {
            for (float y : {-0.40f, -0.22f, -0.04f, 0.14f, 0.32f}) {
                trace([=](float t) -> Vec3 {
                    const float x = 1.78f * t;
                    // lift over the heat sink, slow recovery in the wake
                    const float up = x < 0 ? std::exp(-std::pow(x + 0.1f, 4) * 4.0f) : std::exp(-std::pow(std::max(0.0f, x - 0.2f), 2) * 1.6f);
                    const float centre = std::exp(-std::pow(z / 0.42f, 6));
                    const float target = -0.02f + (y + 0.40f) * 0.55f;
                    return {x, y + (target - y) * std::max(0.0f, up) * centre * (y < target ? 1.0f : 0.0f), z};
                });
            }
        }
    } else {
        for (float z : {-0.27f, 0.0f, 0.27f}) {
            for (float f : {0.06f, 0.2f, 0.36f, 0.54f, 0.74f, 0.92f}) {
                trace([=](float t) -> Vec3 {
                    const float x = 1.98f * t;
                    return {x, bumpY(x) + (0.55f - bumpY(x)) * f, z};
                });
            }
        }
    }
    return lines;
}

Vec3 DemoScene::velocity(const Vec3& p, SampleGeometryType type, int step) {
    const float tf = static_cast<float>(1.0 + 0.06 * std::sin((step + 1) * 0.75));
    const float x = p[0], y = p[1], z = p[2];
    if (type == SampleGeometryType::Pipe) {
        const float r = std::sqrt(y * y + z * z) / kPipeR;
        const float prof = std::max(0.0f, 1.0f - r * r * 0.85f);
        const float swirl = 0.30f * r * (1.0f - r * r * 0.9f) / std::max(1e-4f, r * kPipeR);
        return {2.35f * prof * tf, -z * swirl, y * swirl};
    }
    if (type == SampleGeometryType::HeatedBlock) {
        const float behind = 1.0f / (1.0f + std::exp(-(x - 0.35f) * 9.0f));
        const float shadow = std::exp(-std::pow((y + 0.32f) / 0.26f, 4)) * std::exp(-std::pow(z / 0.34f, 6));
        const float wake = 1.0f - 0.78f * behind * shadow * std::exp(-std::max(0.0f, x - 0.42f) * 0.7f);
        const float over = 0.22f * std::exp(-x * x * 3.0f) * std::max(0.0f, y + 0.08f);
        const float u = 2.4f * wake * (1.0f - 0.3f * std::abs(y) / 0.5f + over) * tf;
        const float v = -0.9f * x * std::exp(-x * x * 4.5f) * std::exp(-std::abs(y + 0.08f) * 4.0f) * std::exp(-std::pow(z / 0.4f, 6));
        return {u, v, 0.18f * z * std::exp(-(x + 0.4f) * (x + 0.4f) * 6.0f)};
    }
    const float floorY = bumpY(x);
    const float h = std::clamp((y - floorY) / (0.55f - floorY), 0.0f, 1.0f);
    const float u = (1.05f + 0.25f * h) * std::min(1.0f, std::sqrt(h * 6.0f + 0.02f)) * tf;
    const float slope = -7.0f * x * 0.22f * std::exp(-x * x * 3.5f);
    return {u, u * slope * (1.0f - h), 0.04f * std::sin(6.0f * z) * (1.0f - h)};
}

double DemoScene::scalar(const Vec3& p, const QString& v, SampleGeometryType type, int step) {
    const double x = p[0], y = p[1], z = p[2];
    const double tf = 1.0 + 0.06 * std::sin((step + 1) * 0.75);
    const Vec3 vel = velocity(p, type, step);
    const double mag = std::sqrt(double(vel[0]) * vel[0] + double(vel[1]) * vel[1] + double(vel[2]) * vel[2]);
    if (v == "velocityMagnitude") return mag;
    if (v == "velocityX") return vel[0];
    if (v == "velocityY") return vel[1];
    if (v == "velocityZ") return vel[2];
    if (v == "phaseVolumeFraction") {
        return 0.5 * (1.0 - std::tanh((y + 0.05 + 0.04 * std::sin(3.0 * x + step)) * 22.0));
    }

    if (type == SampleGeometryType::Pipe) {
        const double r = std::sqrt(y * y + z * z) / kPipeR;
        const double T = 293.15 + 14.0 * (x + 2.0) * (0.25 + 0.75 * r * r);
        if (v == "pressure") return 101550.0 - ((x + 2.0) / 4.0) * 420.0 * tf;
        if (v == "temperature") return T;
        if (v == "density") return 1.204 * 293.15 / T;
        if (v == "machNumber") return mag / 343.0;
        if (v == "turbulentKineticEnergy") return (0.02 + 0.14 * r * r) * tf;
        if (v == "turbulentViscosity") return 0.0019 * r * (1.25 - r) * 2.4;
        if (v == "vorticity") return 14.3 * r;
        return mag;
    }
    if (type == SampleGeometryType::HeatedBlock) {
        const double dx = std::max(0.0, std::abs(x) - 0.42), dy = std::max(0.0, y + 0.08), dz = std::max(0.0, std::abs(z) - 0.28);
        const double d = std::sqrt(dx * dx + dy * dy + dz * dz);
        const double plume = x > 0.0 ? 0.9 : 3.2; // heat carried downstream
        const double T = 295.15 + 68.0 * std::exp(-(dx * plume + dy * 5.0 + dz * 6.0));
        const double wake = std::max(0.0, 2.4 - mag) / 2.4;
        if (v == "temperature") return T;
        if (v == "pressure") return 101360.0 - ((x + 1.8) / 3.6) * 55.0 + 220.0 * std::exp(-std::pow((x + 0.55) * 4.0, 2)) * (y < 0.1 ? 1.0 : 0.3);
        if (v == "density") return 1.204 * 293.15 / T;
        if (v == "machNumber") return mag / 343.0;
        if (v == "turbulentKineticEnergy") return 0.01 + 0.16 * wake;
        if (v == "turbulentViscosity") return 0.0018 * wake;
        if (v == "vorticity") return 44.0 * std::exp(-d * 7.0);
        return mag;
    }
    const double floorY = bumpY(static_cast<float>(x));
    const double h = std::clamp((y - floorY) / (0.55 - floorY), 0.0, 1.0);
    const double peak = std::exp(-(x - 0.12) * (x - 0.12) * 2.0);
    const double mach = (1.02 + 0.40 * peak * (1.0 - h * 0.65) - 0.14 * std::exp(-std::pow((x - 0.75) * 3.0 - h, 2))) * tf;
    if (v == "machNumber") return mach;
    if (v == "pressure") return 101325.0 + (x < 0.0 ? 380.0 : -400.0) * std::abs(std::tanh(x * 3.0)) * std::exp(-x * x * 1.2) * (1.0 - 0.5 * h);
    if (v == "temperature") return 293.15 + 58.0 * (1.0 - h) * (1.2 - 0.8 * peak);
    if (v == "density") return 1.22 - 0.15 * peak * (1.0 - h * 0.6);
    if (v == "turbulentKineticEnergy") return 0.01 + 0.16 * std::exp(-h * 5.0) * (0.5 + 0.5 / (1.0 + std::exp(-(x - 0.2) * 5.0)));
    if (v == "turbulentViscosity") return 0.0018 * h * std::exp(1.0 - h * 4.0) * 1.4;
    if (v == "vorticity") return 43.0 * std::exp(-h * 6.0);
    return mag;
}

namespace {
// Maps the unit cube onto the flow domain, so grids follow curved walls.
Vec3 mapToDomain(SampleGeometryType type, float u, float v, float w) {
    if (type == SampleGeometryType::Pipe) {
        const float r = kPipeR * v, a = 2 * kPi * w;
        return {-2.0f + 4.0f * u, r * std::cos(a), r * std::sin(a)};
    }
    if (type == SampleGeometryType::HeatedBlock) return {-1.8f + 3.6f * u, -0.5f + v, -0.5f + w};
    const float x = -2.0f + 4.0f * u;
    return {x, bumpY(x) + (0.55f - bumpY(x)) * v, -0.4f + 0.8f * w};
}
} // namespace

DemoScene::Stats DemoScene::fieldStats(SampleGeometryType type, const QString& variable, int step) {
    Stats s;
    double sum = 0.0, weight = 0.0;
    const int nu = 40, nv = 20, nw = 16;
    for (int i = 0; i < nu; ++i) for (int j = 0; j < nv; ++j) for (int k = 0; k < nw; ++k) {
        const float v = (j + 0.5f) / nv;
        const Vec3 p = mapToDomain(type, (i + 0.5f) / nu, v, (k + 0.5f) / nw);
        if (!insideFluid(p, type)) continue;
        const double val = scalar(p, variable, type, step);
        const double w = type == SampleGeometryType::Pipe ? v : 1.0; // volume of a ring grows with its radius
        s.min = weight == 0.0 ? val : std::min(s.min, val);
        s.max = weight == 0.0 ? val : std::max(s.max, val);
        sum += val * w;
        weight += w;
    }
    if (weight > 0.0) s.avg = sum / weight;
    return s;
}

QVector<SceneVertex> DemoScene::isoSurface(SampleGeometryType type, const QString& variable, double value, int step) {
    const int nu = 60, nv = 20, nw = 28;
    auto index = [&](int i, int j, int k) { return (i * (nv + 1) + j) * (nw + 1) + k; };
    std::vector<Vec3> pos((nu + 1) * (nv + 1) * (nw + 1));
    std::vector<double> val(pos.size());
    for (int i = 0; i <= nu; ++i) for (int j = 0; j <= nv; ++j) for (int k = 0; k <= nw; ++k) {
        const int n = index(i, j, k);
        pos[n] = mapToDomain(type, float(i) / nu, float(j) / nv, float(k) / nw);
        val[n] = scalar(pos[n], variable, type, step) - value;
    }
    QVector<SceneVertex> out;
    auto cut = [&](int a, int b) -> Vec3 {
        const float t = static_cast<float>(val[a] / (val[a] - val[b]));
        return {pos[a][0] + (pos[b][0] - pos[a][0]) * t, pos[a][1] + (pos[b][1] - pos[a][1]) * t, pos[a][2] + (pos[b][2] - pos[a][2]) * t};
    };
    auto emitTri = [&](const Vec3& a, const Vec3& b, const Vec3& c) {
        const Vec3 n = normalized(cross({b[0] - a[0], b[1] - a[1], b[2] - a[2]}, {c[0] - a[0], c[1] - a[1], c[2] - a[2]}));
        out << SceneVertex{a, n} << SceneVertex{b, n} << SceneVertex{c, n} << SceneVertex{c, n};
    };
    static const int tets[6][4] = {{0, 5, 1, 6}, {0, 1, 2, 6}, {0, 2, 3, 6}, {0, 3, 7, 6}, {0, 7, 4, 6}, {0, 4, 5, 6}};
    for (int i = 0; i < nu; ++i) for (int j = 0; j < nv; ++j) for (int k = 0; k < nw; ++k) {
        const int c[8] = {index(i, j, k), index(i + 1, j, k), index(i + 1, j + 1, k), index(i, j + 1, k),
                          index(i, j, k + 1), index(i + 1, j, k + 1), index(i + 1, j + 1, k + 1), index(i, j + 1, k + 1)};
        const Vec3 mid = mapToDomain(type, (i + 0.5f) / nu, (j + 0.5f) / nv, (k + 0.5f) / nw);
        if (!insideFluid(mid, type)) continue;
        for (const auto& t : tets) {
            int in[4], ex[4], ni = 0, ne = 0;
            for (int q : t) (val[c[q]] < 0.0 ? in[ni++] : ex[ne++]) = c[q];
            if (ni == 1) emitTri(cut(in[0], ex[0]), cut(in[0], ex[1]), cut(in[0], ex[2]));
            else if (ni == 3) emitTri(cut(ex[0], in[0]), cut(ex[0], in[1]), cut(ex[0], in[2]));
            else if (ni == 2) {
                const Vec3 a = cut(in[0], ex[0]), b = cut(in[0], ex[1]), d = cut(in[1], ex[0]), e = cut(in[1], ex[1]);
                emitTri(a, b, e);
                emitTri(a, e, d);
            }
        }
    }
    return out;
}

} // namespace nstl::cfd
