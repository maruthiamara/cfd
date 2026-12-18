#include "CapabilityRegistry.h"

namespace nstl::cfd {

namespace {

EngineCapabilities buildOpenFoamCaps() {
    EngineCapabilities c;
    c.engine = SolverEngine::OpenFOAM;
    c.method = NumericalMethod::FVM;
    c.displayName = "OpenFOAM (FVM)";
    c.description = "Cell-centered Finite Volume Method for general-purpose incompressible, compressible, thermal, and multiphase CFD.";
    c.supportsUnstructuredMesh = true;
    c.supportsStructuredMesh = true;
    c.simulationTypes = {"steady", "transient"};
    c.flowTypes = {
        {"incompressible", {SupportLevel::Supported, ""}},
        {"compressible", {SupportLevel::Supported, ""}},
    };
    c.turbulenceFamilies = {
        {"RANS", {SupportLevel::Supported, ""}},
        {"LES", {SupportLevel::Supported, ""}},
    };
    c.supportedRansModels = {
        "Spalart-Allmaras",
        "Standard k-epsilon",
        "RNG k-epsilon",
        "Realizable k-epsilon",
        "Standard k-omega",
        "k-omega SST",
    };
    c.supportedLesModels = {"Smagorinsky", "WALE", "Dynamic k-equation"};
    c.heatTransferModes = {
        {"none", {SupportLevel::Supported, ""}},
        {"fluid", {SupportLevel::Supported, ""}},
        {"conjugate", {SupportLevel::Supported, ""}},
    };
    c.multiphaseModes = {
        {"single", {SupportLevel::Supported, ""}},
        {"vof", {SupportLevel::Supported, ""}},
        {"eulerian", {SupportLevel::Supported, ""}},
    };
    c.supportsParallel = true;
    c.supportsDecompositionMethods = true;
    c.supportsAdaptiveTimeStepping = true;
    return c;
}

EngineCapabilities buildElmerCaps() {
    EngineCapabilities c;
    c.engine = SolverEngine::ElmerFEM;
    c.method = NumericalMethod::FEM;
    c.displayName = "Elmer FEM (FEM)";
    c.description = "Finite Element Method solver suited for multiphysics, laminar/RANS fluid flow, and conjugate heat transfer.";
    c.supportsUnstructuredMesh = true;
    c.supportsStructuredMesh = true;
    c.simulationTypes = {"steady", "transient"};
    c.flowTypes = {
        {"incompressible", {SupportLevel::Supported, ""}},
        {"compressible", {SupportLevel::RequiresQualification, "Compressible Navier-Stokes in Elmer FEM requires backend qualification for high-Mach regimes."}},
    };
    c.turbulenceFamilies = {
        {"RANS", {SupportLevel::Supported, ""}},
        {"LES", {SupportLevel::Unsupported, "LES subgrid-scale models are not supported in the Elmer FEM adapter."}},
    };
    c.supportedRansModels = {"Spalart-Allmaras", "Standard k-epsilon", "k-omega SST"};
    c.supportedLesModels = {};
    c.heatTransferModes = {
        {"none", {SupportLevel::Supported, ""}},
        {"fluid", {SupportLevel::Supported, ""}},
        {"conjugate", {SupportLevel::Supported, ""}},
    };
    c.multiphaseModes = {
        {"single", {SupportLevel::Supported, ""}},
        {"vof", {SupportLevel::Unsupported, "Volume of Fluid (VOF) is not supported in the Elmer FEM adapter; use OpenFOAM (FVM)."}},
        {"eulerian", {SupportLevel::Unsupported, "Eulerian multiphase is not supported in the Elmer FEM adapter; use OpenFOAM (FVM)."}},
    };
    c.supportsParallel = true;
    c.supportsDecompositionMethods = false;
    c.supportsAdaptiveTimeStepping = true;
    return c;
}

EngineCapabilities buildOpenSbliCaps() {
    EngineCapabilities c;
    c.engine = SolverEngine::OpenSBLI;
    c.method = NumericalMethod::FDM;
    c.displayName = "OpenSBLI (FDM)";
    c.description = "High-order Finite Difference Method solver on structured curvilinear grids for compressible and shock-dominated flows.";
    c.supportsUnstructuredMesh = false;
    c.supportsStructuredMesh = true;
    c.simulationTypes = {"transient"};
    c.flowTypes = {
        {"incompressible", {SupportLevel::RequiresQualification, "OpenSBLI targets compressible Navier-Stokes; low-Mach incompressible flows require backend qualification."}},
        {"compressible", {SupportLevel::Supported, ""}},
    };
    c.turbulenceFamilies = {
        {"RANS", {SupportLevel::RequiresQualification, "RANS closures in OpenSBLI require backend qualification; DNS/LES is the primary capability."}},
        {"LES", {SupportLevel::Supported, ""}},
    };
    c.supportedRansModels = {"Spalart-Allmaras"};
    c.supportedLesModels = {"Smagorinsky", "WALE", "Dynamic k-equation"};
    c.heatTransferModes = {
        {"none", {SupportLevel::Supported, ""}},
        {"fluid", {SupportLevel::Supported, ""}},
        {"conjugate", {SupportLevel::Unsupported, "Multi-region conjugate heat transfer is not supported in OpenSBLI; use OpenFOAM or Elmer FEM."}},
    };
    c.multiphaseModes = {
        {"single", {SupportLevel::Supported, ""}},
        {"vof", {SupportLevel::Unsupported, "VOF multiphase is not supported on OpenSBLI structured FDM."}},
        {"eulerian", {SupportLevel::Unsupported, "Eulerian multiphase is not supported on OpenSBLI structured FDM."}},
    };
    c.supportsParallel = true;
    c.supportsDecompositionMethods = false;
    c.supportsAdaptiveTimeStepping = false;
    return c;
}

} // namespace

const EngineCapabilities& CapabilityRegistry::get(SolverEngine engine) {
    static const EngineCapabilities kOpenFoam = buildOpenFoamCaps();
    static const EngineCapabilities kElmer = buildElmerCaps();
    static const EngineCapabilities kOpenSbli = buildOpenSbliCaps();

    switch (engine) {
        case SolverEngine::OpenFOAM: return kOpenFoam;
        case SolverEngine::ElmerFEM: return kElmer;
        case SolverEngine::OpenSBLI: return kOpenSbli;
    }
    return kOpenFoam;
}

CapabilityCheck CapabilityRegistry::checkSimulationType(SolverEngine engine, const QString& simType) {
    const auto& caps = get(engine);
    if (!caps.simulationTypes.contains(simType)) {
        return {SupportLevel::Unsupported,
                QString("%1 only supports %2 time integration in this configuration.")
                    .arg(engineToString(engine), caps.simulationTypes.join(", "))};
    }
    return {SupportLevel::Supported, ""};
}

CapabilityCheck CapabilityRegistry::checkFlowType(SolverEngine engine, const QString& flowType) {
    const auto& caps = get(engine);
    return caps.flowTypes.value(flowType, {SupportLevel::Unsupported, "Unknown flow type."});
}

CapabilityCheck CapabilityRegistry::checkTurbulenceFamily(SolverEngine engine, const QString& family) {
    const auto& caps = get(engine);
    return caps.turbulenceFamilies.value(family, {SupportLevel::Unsupported, "Unknown turbulence family."});
}

CapabilityCheck CapabilityRegistry::checkHeatTransfer(SolverEngine engine, const QString& mode) {
    const auto& caps = get(engine);
    return caps.heatTransferModes.value(mode, {SupportLevel::Unsupported, "Unknown heat transfer mode."});
}

CapabilityCheck CapabilityRegistry::checkMultiphase(SolverEngine engine, const QString& mode) {
    const auto& caps = get(engine);
    return caps.multiphaseModes.value(mode, {SupportLevel::Unsupported, "Unknown multiphase mode."});
}

CapabilityCheck CapabilityRegistry::checkTurbulenceModel(SolverEngine engine, const QString& family, const QString& model) {
    const auto& caps = get(engine);
    const auto& models = family == "LES" ? caps.supportedLesModels : caps.supportedRansModels;
    if (models.contains(model)) return checkTurbulenceFamily(engine, family);
    return {SupportLevel::Unsupported, QString("%1 is not available in the %2 adapter.").arg(model, engineToString(engine))};
}

CapabilityCheck CapabilityRegistry::checkNumericalOption(const QString& category, const QString& option, const CfdProject& project) {
    const bool steady = project.physics.simulationType == "steady";
    auto no = [](const QString& why) { return CapabilityCheck{SupportLevel::Unsupported, why}; };
    auto maybe = [](const QString& why) { return CapabilityCheck{SupportLevel::RequiresQualification, why}; };

    if (category == "temporal") {
        if (steady && option != "Steady state") return no(option + " needs a transient simulation (Physics module).");
        if (!steady && option == "Steady state") return no("The physics model is transient; choose a time scheme.");
    } else if (category == "coupling") {
        if (steady && (option == "PISO" || option == "PIMPLE")) return no(option + " is a transient algorithm; use SIMPLE or SIMPLEC for steady state.");
        if (!steady && (option == "SIMPLE" || option == "SIMPLEC")) return no(option + " is a steady-state algorithm; use PISO or PIMPLE for transient runs.");
    } else if (category == "velocitySolver") {
        if (option == "PCG") return no("PCG needs a symmetric matrix; the momentum equation is asymmetric. Use PBiCGStab.");
    } else if (category == "preconditioner") {
        if (option == "DIC") return no("DIC needs a symmetric matrix; use DILU for the momentum equation.");
    } else if (category == "femSolver") {
        if (option == "CG") return no("CG needs a symmetric matrix; the flow equations are not symmetric. Use GMRES or BiCGStab.");
    } else if (category == "femStabilization") {
        if (option.startsWith("Galerkin")) return maybe("Unstabilized Galerkin may oscillate in convection-dominated flow; requires backend qualification.");
    } else if (category == "fdmScheme") {
        const bool centralScheme = option.startsWith("Central");
        if (centralScheme != (project.numericalSettings.fdm.schemeClass == "Central")) {
            return no(QString("%1 belongs to the %2 scheme class.").arg(option, centralScheme ? "Central" : "Upwind"));
        }
    } else if (category == "fdmTime") {
        if (option == "Implicit Dual-Time") return maybe("Implicit dual-time stepping in OpenSBLI requires backend qualification.");
    }
    return {SupportLevel::Supported, ""};
}

} // namespace nstl::cfd
