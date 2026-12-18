#pragma once

#include "CfdTypes.h"
#include <QMap>
#include <QString>
#include <QStringList>

namespace nstl::cfd {

enum class SupportLevel { Supported, RequiresQualification, Unsupported };

struct CapabilityCheck {
    SupportLevel level = SupportLevel::Supported;
    QString reason;

    bool isSupported() const { return level != SupportLevel::Unsupported; }
    bool requiresQualification() const { return level == SupportLevel::RequiresQualification; }
};

struct EngineCapabilities {
    SolverEngine engine;
    NumericalMethod method;
    QString displayName;
    QString description;
    bool supportsUnstructuredMesh = true;
    bool supportsStructuredMesh = true;
    QStringList simulationTypes; // steady, transient
    QMap<QString, CapabilityCheck> flowTypes;
    QMap<QString, CapabilityCheck> turbulenceFamilies;
    QStringList supportedRansModels;
    QStringList supportedLesModels;
    QMap<QString, CapabilityCheck> heatTransferModes;
    QMap<QString, CapabilityCheck> multiphaseModes;
    bool supportsParallel = true;
    bool supportsDecompositionMethods = true;
    bool supportsAdaptiveTimeStepping = true;
};

class CapabilityRegistry {
public:
    static const EngineCapabilities& get(SolverEngine engine);
    static CapabilityCheck checkSimulationType(SolverEngine engine, const QString& simType);
    static CapabilityCheck checkFlowType(SolverEngine engine, const QString& flowType);
    static CapabilityCheck checkTurbulenceFamily(SolverEngine engine, const QString& family);
    static CapabilityCheck checkHeatTransfer(SolverEngine engine, const QString& mode);
    static CapabilityCheck checkMultiphase(SolverEngine engine, const QString& mode);
    static CapabilityCheck checkTurbulenceModel(SolverEngine engine, const QString& family, const QString& model);
    // category: temporal | coupling | pressureSolver | velocitySolver | preconditioner |
    //           femSolver | femStabilization | fdmScheme | fdmTime
    static CapabilityCheck checkNumericalOption(const QString& category, const QString& option, const CfdProject& project);
};

} // namespace nstl::cfd
