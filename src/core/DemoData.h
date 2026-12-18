#pragma once

#include "CfdTypes.h"
#include <QVector>

namespace nstl::cfd {

class DemoData {
public:
    static QVector<MaterialProperties> predefinedMaterials();
    static MeshInfo sampleMesh(SampleGeometryType type);
    static QVector<BenchmarkCase> demoBenchmarks();
    static QVector<CfdProject> createDemoProjects();
    static BoundaryConditionEntry createDefaultBc(const QString& patchId);
    static CfdProject createBlankProject(const QString& name,
                                         const QString& description,
                                         NumericalMethod method,
                                         const QString& category,
                                         const QString& unitSystem);
};

} // namespace nstl::cfd
