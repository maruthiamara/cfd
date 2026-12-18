#pragma once

#include "CfdTypes.h"

namespace nstl::cfd {

// Starting values that suit the selected numerical method, mesh and physics.
class RecommendedSettings {
public:
    static bool availableFor(WorkflowModuleId module);
    static void apply(CfdProject& project, WorkflowModuleId module);

    // Keeps dependent choices valid after a physics change. Returns what was changed.
    static QStringList syncToPhysics(CfdProject& project);
    static BoundaryConditionEntry boundaryFor(const BoundaryPatch& patch);
};

} // namespace nstl::cfd
