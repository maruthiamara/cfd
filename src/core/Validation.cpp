#include "Validation.h"
#include "CapabilityRegistry.h"

namespace nstl::cfd {

QString ProjectValidator::moduleTitle(WorkflowModuleId id) {
    switch (id) {
        case WorkflowModuleId::Project: return "Project";
        case WorkflowModuleId::Mesh: return "Mesh";
        case WorkflowModuleId::Physics: return "Physics";
        case WorkflowModuleId::Materials: return "Materials";
        case WorkflowModuleId::BoundaryConditions: return "Boundary Conditions";
        case WorkflowModuleId::InitialConditions: return "Initial Conditions";
        case WorkflowModuleId::NumericalSettings: return "Numerical Settings";
        case WorkflowModuleId::Solver: return "Solver";
        case WorkflowModuleId::Results: return "Results";
        case WorkflowModuleId::Verification: return "Verification & Validation";
    }
    return "Project";
}

ValidationSummary ProjectValidator::validate(const CfdProject& project, SolverRunStatus solverStatus) {
    ValidationSummary summary;
    const SolverEngine engine = project.projectInfo.solverEngine;
    const auto& caps = CapabilityRegistry::get(engine);

    auto addIssue = [&](const QString& id, WorkflowModuleId mod, bool isErr, const QString& msg) {
        summary.issues.push_back({id, mod, isErr, msg});
    };

    // 1. Project
    if (project.projectInfo.name.trimmed().isEmpty()) {
        addIssue("proj-name", WorkflowModuleId::Project, true, "Project name is required.");
    }

    // 2. Mesh
    if (!project.mesh.loaded) {
        addIssue("mesh-missing", WorkflowModuleId::Mesh, true,
                 "No CGNS mesh loaded. Load a CGNS file or select a demonstration mesh.");
    } else {
        if (!caps.supportsUnstructuredMesh && project.mesh.gridStructure != "Structured") {
            addIssue("mesh-unstructured-fdm", WorkflowModuleId::Mesh, true,
                     QString("%1 (FDM) requires a Structured grid. Current mesh is %2.")
                         .arg(engineToString(engine), project.mesh.gridStructure));
        }
        if (project.mesh.quality.invalidCells > 0) {
            addIssue("mesh-invalid", WorkflowModuleId::Mesh, true,
                     QString("Mesh contains %1 invalid cells.").arg(project.mesh.quality.invalidCells));
        }
        if (project.mesh.quality.maxSkewness > 0.85) {
            addIssue("mesh-skew", WorkflowModuleId::Mesh, false,
                     QString("High maximum skewness (%1 > 0.85) may affect convergence.")
                         .arg(project.mesh.quality.maxSkewness, 0, 'f', 2));
        }
    }

    // 3. Physics
    auto simCheck = CapabilityRegistry::checkSimulationType(engine, project.physics.simulationType);
    if (!simCheck.isSupported()) {
        addIssue("phys-sim", WorkflowModuleId::Physics, true, simCheck.reason);
    }

    auto flowCheck = CapabilityRegistry::checkFlowType(engine, project.physics.flowType);
    if (!flowCheck.isSupported()) {
        addIssue("phys-flow", WorkflowModuleId::Physics, true, flowCheck.reason);
    } else if (flowCheck.requiresQualification()) {
        addIssue("phys-flow-qual", WorkflowModuleId::Physics, false, flowCheck.reason);
    }

    if (project.physics.flowRegime == "turbulent") {
        auto turbCheck = CapabilityRegistry::checkTurbulenceFamily(engine, project.physics.turbulenceFamily);
        if (!turbCheck.isSupported()) {
            addIssue("phys-turb", WorkflowModuleId::Physics, true, turbCheck.reason);
        } else if (turbCheck.requiresQualification()) {
            addIssue("phys-turb-qual", WorkflowModuleId::Physics, false, turbCheck.reason);
        }
    }

    if (isTurbulent(project.physics)) {
        const bool les = project.physics.turbulenceFamily == "LES";
        const auto fam = CapabilityRegistry::checkTurbulenceFamily(engine, project.physics.turbulenceFamily);
        const auto model = CapabilityRegistry::checkTurbulenceModel(engine, project.physics.turbulenceFamily,
                                                                    les ? project.physics.lesModel : project.physics.ransModel);
        if (fam.isSupported() && !model.isSupported()) addIssue("phys-turb-model", WorkflowModuleId::Physics, true, model.reason);
        if (les && project.physics.simulationType == "steady") {
            addIssue("phys-les-steady", WorkflowModuleId::Physics, true, "LES resolves unsteady eddies and needs a transient simulation.");
        }
    }

    if (project.physics.heatTransferEnabled) {
        auto htCheck = CapabilityRegistry::checkHeatTransfer(engine, project.physics.heatTransferMode);
        if (!htCheck.isSupported()) {
            addIssue("phys-ht", WorkflowModuleId::Physics, true, htCheck.reason);
        }
        bool hasSolid = false;
        for (const auto& r : project.mesh.regions) {
            if (r.type == "solid") hasSolid = true;
        }
        if (project.physics.heatTransferMode == "conjugate" && !hasSolid) {
            addIssue("phys-cht-solid", WorkflowModuleId::Physics, false,
                     "Conjugate heat transfer enabled, but current mesh has no solid region.");
        }
    }

    auto mpCheck = CapabilityRegistry::checkMultiphase(engine, project.physics.multiphaseMode);
    if (!mpCheck.isSupported()) {
        addIssue("phys-mp", WorkflowModuleId::Physics, true, mpCheck.reason);
    }

    if (isMultiphase(project.physics)) {
        if (project.physics.phases.size() < 2) {
            addIssue("phys-phases", WorkflowModuleId::Physics, true, "Multiphase flow needs at least two phases.");
        }
        for (const auto& ph : project.physics.phases) {
            bool known = false;
            for (const auto& m : project.materials) known = known || m.id == ph.materialId;
            if (!known) addIssue("phys-phase-" + ph.id, WorkflowModuleId::Physics, true, QString("Phase \"%1\" has no material.").arg(ph.name));
        }
    }

    // 4. Materials
    for (const auto& region : project.mesh.regions) {
        const MaterialProperties* foundMat = nullptr;
        for (const auto& m : project.materials) {
            if (m.id == region.materialId) {
                foundMat = &m;
                break;
            }
        }
        if (!foundMat) {
            addIssue("mat-missing-" + region.id, WorkflowModuleId::Materials, true,
                     QString("Region \"%1\" has no assigned material.").arg(region.name));
        } else {
            if (foundMat->density <= 0.0 || foundMat->thermalConductivity <= 0.0 || foundMat->specificHeat <= 0.0) {
                addIssue("mat-prop-" + foundMat->id, WorkflowModuleId::Materials, true,
                         QString("Material \"%1\" has non-positive physical properties.").arg(foundMat->name));
            }
            if (region.type == "fluid" && foundMat->dynamicViscosity <= 0.0) {
                addIssue("mat-visc-" + foundMat->id, WorkflowModuleId::Materials, true,
                         QString("Fluid material \"%1\" must have positive dynamic viscosity.").arg(foundMat->name));
            }
        }
    }

    // 5. Boundary Conditions
    if (project.mesh.loaded) {
        for (const auto& patch : project.mesh.patches) {
            if (!project.boundaryConditions.contains(patch.id) ||
                !project.boundaryConditions.value(patch.id).assigned) {
                addIssue("bc-unassigned-" + patch.id, WorkflowModuleId::BoundaryConditions, true,
                         QString("Boundary patch \"%1\" has no assigned boundary condition.").arg(patch.name));
            } else {
                const auto& bc = project.boundaryConditions.value(patch.id);
                if (bc.type == "velocity_inlet" &&
                    bc.velocitySpecification == "magnitude" &&
                    bc.velocityMagnitude < 0.0) {
                    addIssue("bc-vel-" + patch.id, WorkflowModuleId::BoundaryConditions, true,
                             QString("Patch \"%1\" velocity magnitude cannot be negative.").arg(patch.name));
                }
                if (!project.physics.heatTransferEnabled &&
                    (bc.type == "fixed_temperature" || bc.type == "heat_flux" || bc.type == "adiabatic_wall")) {
                    addIssue("bc-thermal-" + patch.id, WorkflowModuleId::BoundaryConditions, false,
                             QString("Patch \"%1\" uses a thermal BC while Heat Transfer is disabled.").arg(patch.name));
                }
            }
        }
    }

    if (project.mesh.loaded) {
        bool inflow = false, outflow = false;
        int periodic = 0;
        for (const auto& bc : project.boundaryConditions) {
            if (!bc.assigned) continue;
            inflow = inflow || isInflowType(bc.type);
            outflow = outflow || bc.type == "pressure_outlet" || bc.type == "outflow" || bc.type == "far_field";
            periodic += bc.type == "periodic" ? 1 : 0;
        }
        if (inflow && !outflow) addIssue("bc-no-outlet", WorkflowModuleId::BoundaryConditions, false, "Flow enters the domain but no outlet or far field is defined.");
        if (periodic % 2) addIssue("bc-periodic", WorkflowModuleId::BoundaryConditions, true, "Periodic boundaries must be assigned in pairs.");
    }

    // 6. Initial Conditions
    if (project.initialConditions.uniform.pressure <= 0.0 && project.physics.flowType == "compressible") {
        addIssue("ic-p", WorkflowModuleId::InitialConditions, true,
                 "Initial static pressure must be > 0 Pa for compressible flow.");
    }
    if (project.initialConditions.uniform.temperature <= 0.0) {
        addIssue("ic-t", WorkflowModuleId::InitialConditions, true,
                 "Initial temperature must be > 0 K.");
    }

    // 7. Numerical Settings
    if (project.projectInfo.numericalMethod == NumericalMethod::FVM) {
        const auto& fvm = project.numericalSettings.fvm;
        if (fvm.solverTolerance <= 0.0 || fvm.solverTolerance > 0.1) {
            addIssue("num-fvm-tol", WorkflowModuleId::NumericalSettings, true,
                     "FVM linear solver tolerance must be between 0 and 0.1.");
        }
        const QVector<QPair<QString, QString>> picks = {
            {"temporal", fvm.temporalScheme}, {"coupling", fvm.pressureVelocityCoupling},
            {"velocitySolver", fvm.linearSolverVelocity}, {"preconditioner", fvm.preconditioner}};
        for (const auto& pk : picks) {
            const auto c = CapabilityRegistry::checkNumericalOption(pk.first, pk.second, project);
            if (!c.isSupported()) addIssue("num-fvm-" + pk.first, WorkflowModuleId::NumericalSettings, true, c.reason);
        }
    } else if (project.projectInfo.numericalMethod == NumericalMethod::FEM) {
        if (project.numericalSettings.fem.convergenceTolerance <= 0.0) {
            addIssue("num-fem-tol", WorkflowModuleId::NumericalSettings, true,
                     "FEM convergence tolerance must be positive.");
        }
        const auto& fem = project.numericalSettings.fem;
        const auto sol = CapabilityRegistry::checkNumericalOption("femSolver", fem.linearSolver, project);
        if (!sol.isSupported()) addIssue("num-fem-solver", WorkflowModuleId::NumericalSettings, true, sol.reason);
        const auto stab = CapabilityRegistry::checkNumericalOption("femStabilization", fem.stabilization, project);
        if (stab.requiresQualification()) addIssue("num-fem-stab", WorkflowModuleId::NumericalSettings, false, stab.reason);
    } else if (project.projectInfo.numericalMethod == NumericalMethod::FDM) {
        const auto& fdm = project.numericalSettings.fdm;
        const auto sch = CapabilityRegistry::checkNumericalOption("fdmScheme", fdm.finiteDifferenceScheme, project);
        if (!sch.isSupported()) addIssue("num-fdm-scheme", WorkflowModuleId::NumericalSettings, true, sch.reason);
        const int minStencil = fdm.schemeClass == "Central" ? fdm.spatialAccuracyOrder + 1 : fdm.spatialAccuracyOrder;
        if (fdm.stencilWidth < minStencil) {
            addIssue("num-fdm-stencil", WorkflowModuleId::NumericalSettings, true,
                     QString("Order %1 (%2) needs a stencil of at least %3 points.").arg(fdm.spatialAccuracyOrder).arg(fdm.schemeClass.toLower()).arg(minStencil));
        }
        const auto tim = CapabilityRegistry::checkNumericalOption("fdmTime", fdm.timeIntegrationScheme, project);
        if (tim.requiresQualification()) addIssue("num-fdm-time", WorkflowModuleId::NumericalSettings, false, tim.reason);
        if (project.physics.flowType == "compressible" &&
            fdm.schemeClass == "Central" &&
            !fdm.shockCapturingFilter) {
            addIssue("num-fdm-filter", WorkflowModuleId::NumericalSettings, false,
                     "Central FDM scheme for compressible flow without shock-capturing filter may oscillate.");
        }
    }

    // 8. Solver Config
    const auto& sc = project.solverConfig;
    if (sc.maxIterations <= 0) {
        addIssue("solver-iter", WorkflowModuleId::Solver, true,
                 "Maximum iterations must be a positive integer.");
    }
    if (sc.convergenceCriteria <= 0.0) {
        addIssue("solver-conv", WorkflowModuleId::Solver, true,
                 "Convergence criteria must be positive.");
    }
    if (project.physics.simulationType == "transient") {
        if (sc.endTime <= sc.startTime) {
            addIssue("solver-time", WorkflowModuleId::Solver, true,
                     "End time must be strictly greater than start time for transient simulations.");
        }
        if (sc.timeStepSize <= 0.0) {
            addIssue("solver-dt", WorkflowModuleId::Solver, true,
                     "Time-step size must be positive.");
        } else if (sc.timeStepSize > sc.endTime - sc.startTime) {
            addIssue("solver-dt-long", WorkflowModuleId::Solver, true, "Time step is longer than the simulated time span.");
        }
        if (sc.adaptiveTimeStepping && !caps.supportsAdaptiveTimeStepping) {
            addIssue("solver-adaptive", WorkflowModuleId::Solver, true,
                     engineToString(engine) + " does not support adaptive time-stepping.");
        }
    }
    if (sc.executionMode == "parallel" && sc.processorCount < 2) {
        addIssue("solver-cores", WorkflowModuleId::Solver, true,
                 "Parallel execution requires at least 2 processor cores.");
    }

    // Compute per-module statuses
    auto hasErr = [&](WorkflowModuleId m) {
        for (const auto& i : summary.issues) {
            if (i.module == m && i.isError) return true;
        }
        return false;
    };
    auto hasWarn = [&](WorkflowModuleId m) {
        for (const auto& i : summary.issues) {
            if (i.module == m && !i.isError) return true;
        }
        return false;
    };
    auto statusFor = [&](WorkflowModuleId m, bool configured) {
        if (hasErr(m)) return ModuleStatus::Error;
        if (!configured) return ModuleStatus::NotConfigured;
        if (hasWarn(m)) return ModuleStatus::Warning;
        return ModuleStatus::Completed;
    };

    summary.moduleStatuses[WorkflowModuleId::Project] =
        statusFor(WorkflowModuleId::Project, !project.projectInfo.name.trimmed().isEmpty());
    summary.moduleStatuses[WorkflowModuleId::Mesh] =
        statusFor(WorkflowModuleId::Mesh, project.mesh.loaded);
    summary.moduleStatuses[WorkflowModuleId::Physics] =
        statusFor(WorkflowModuleId::Physics, true);
    summary.moduleStatuses[WorkflowModuleId::Materials] =
        statusFor(WorkflowModuleId::Materials, !project.materials.isEmpty());

    bool allBcsAssigned = project.mesh.loaded;
    for (const auto& p : project.mesh.patches) {
        if (!project.boundaryConditions.value(p.id).assigned) {
            allBcsAssigned = false;
            break;
        }
    }
    summary.moduleStatuses[WorkflowModuleId::BoundaryConditions] =
        statusFor(WorkflowModuleId::BoundaryConditions, allBcsAssigned);
    summary.moduleStatuses[WorkflowModuleId::InitialConditions] =
        statusFor(WorkflowModuleId::InitialConditions, true);
    summary.moduleStatuses[WorkflowModuleId::NumericalSettings] =
        statusFor(WorkflowModuleId::NumericalSettings, true);

    if (hasErr(WorkflowModuleId::Solver)) {
        summary.moduleStatuses[WorkflowModuleId::Solver] = ModuleStatus::Error;
    } else if (solverStatus == SolverRunStatus::Running ||
               solverStatus == SolverRunStatus::Paused ||
               solverStatus == SolverRunStatus::Initializing) {
        summary.moduleStatuses[WorkflowModuleId::Solver] = ModuleStatus::InProgress;
    } else if (hasWarn(WorkflowModuleId::Solver)) {
        summary.moduleStatuses[WorkflowModuleId::Solver] = ModuleStatus::Warning;
    } else {
        summary.moduleStatuses[WorkflowModuleId::Solver] = ModuleStatus::Completed;
    }

    summary.moduleStatuses[WorkflowModuleId::Results] =
        (solverStatus == SolverRunStatus::Completed || !project.demoResidualHistory.isEmpty())
            ? ModuleStatus::Completed
            : ModuleStatus::NotConfigured;
    summary.moduleStatuses[WorkflowModuleId::Verification] =
        !project.benchmarks.isEmpty() ? ModuleStatus::Completed : ModuleStatus::NotConfigured;

    const QVector<WorkflowModuleId> required = {
        WorkflowModuleId::Project,
        WorkflowModuleId::Mesh,
        WorkflowModuleId::Physics,
        WorkflowModuleId::Materials,
        WorkflowModuleId::BoundaryConditions,
        WorkflowModuleId::InitialConditions,
        WorkflowModuleId::NumericalSettings,
        WorkflowModuleId::Solver,
    };
    int ready = 0;
    for (auto m : required) {
        const auto st = summary.moduleStatuses[m];
        if (st == ModuleStatus::Completed || st == ModuleStatus::Warning || st == ModuleStatus::InProgress) {
            ready++;
        }
    }
    summary.completedCount = ready;
    summary.totalRequiredCount = required.size();

    bool anyErr = false;
    for (const auto& i : summary.issues) {
        if (i.isError) {
            anyErr = true;
            break;
        }
    }
    summary.canRunSolver = !anyErr;
    return summary;
}

} // namespace nstl::cfd
