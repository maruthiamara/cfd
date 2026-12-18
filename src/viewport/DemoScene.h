#pragma once

#include "core/CfdTypes.h"
#include <QVector>
#include <array>

namespace nstl::cfd {

using Vec3 = std::array<float, 3>;

struct SceneVertex {
    Vec3 pos;
    Vec3 normal;
};

// One drawable boundary surface. Vertices are stored as consecutive quads.
struct SceneSurface {
    int patchIndex = -1;
    int regionIndex = 0;        // 0 = fluid, 1 = solid
    bool enclosure = false;     // drawn see-through so the interior stays readable
    bool onlyWhenSelected = false;
    QVector<SceneVertex> quads;
};

// Demonstration geometry and analytic demonstration fields (not solver output).
class DemoScene {
public:
    static QVector<SceneSurface> buildSurfaces(SampleGeometryType type);
    static QVector<SceneVertex> buildSlice(SampleGeometryType type, const QString& axis, double position);
    static QVector<QVector<Vec3>> streamlines(SampleGeometryType type);
    static double scalar(const Vec3& p, const QString& variable, SampleGeometryType type, int timeStepIndex);
    static Vec3 velocity(const Vec3& p, SampleGeometryType type, int timeStepIndex);
    static bool insideFluid(const Vec3& p, SampleGeometryType type);
    static Vec3 halfExtents(SampleGeometryType type);

    struct Stats { double min = 0.0, max = 0.0, avg = 0.0; };
    static Stats fieldStats(SampleGeometryType type, const QString& variable, int timeStepIndex);
    // Surface on which the variable equals value (marching tetrahedra), as degenerate quads.
    static QVector<SceneVertex> isoSurface(SampleGeometryType type, const QString& variable, double value, int timeStepIndex);
};

} // namespace nstl::cfd
