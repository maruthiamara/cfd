#pragma once

#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>
#include <array>

namespace nstl::cfd {

enum class NumericalMethod { FVM, FEM, FDM };
enum class SolverEngine { OpenFOAM, ElmerFEM, OpenSBLI };

enum class WorkflowModuleId {
    Project = 0,
    Mesh,
    Physics,
    Materials,
    BoundaryConditions,
    InitialConditions,
    NumericalSettings,
    Solver,
    Results,
    Verification
};

enum class ModuleStatus {
    NotConfigured,
    InProgress,
    Completed,
    Warning,
    Error
};

enum class SampleGeometryType { Pipe, HeatedBlock, ChannelBump };
enum class ViewportRenderMode { Surface, Wireframe, SurfaceWithEdges };
enum class CameraPreset { Isometric, Front, Rear, Top, Bottom };
enum class SolverRunStatus { Idle, Initializing, Running, Paused, Completed, Stopped, Failed };

struct ProjectInfo {
    QString id;
    QString name;
    QString description;
    NumericalMethod numericalMethod = NumericalMethod::FVM;
    SolverEngine solverEngine = SolverEngine::OpenFOAM;
    QString simulationCategory = "Internal Flow";
    QString unitSystem = "SI (m, kg, s, K)";
    QString createdAt;
    QString updatedAt;
    bool isDemo = false;
};

struct BoundaryPatch {
    QString id;
    QString name;
    QString category; // inlet, outlet, wall, symmetry, far_field, periodic
    int faceCount = 0;
    double area = 0.0;
    QString color = "#64748b";
    bool visible = true;
};

struct MeshRegion {
    QString id;
    QString name;
    QString type = "fluid"; // fluid | solid
    int cellCount = 0;
    double volume = 0.0;
    bool visible = true;
    QString materialId;
};

struct MeshQualityMetrics {
    double maxSkewness = 0.0;
    double avgSkewness = 0.0;
    double maxNonOrthogonality = 0.0;
    double avgNonOrthogonality = 0.0;
    double maxAspectRatio = 0.0;
    double minCellVolume = 0.0;
    double maxCellVolume = 0.0;
    QString connectivity = "Valid (Single Connected Domain)";
    int invalidCells = 0;
    QString checkedAt;
    QString status = "unchecked"; // unchecked | passed | warning | failed
    QStringList notes;
};

struct MeshInfo {
    bool loaded = false;
    QString fileName;
    qint64 fileSizeBytes = 0;
    QString format = "CGNS";
    bool isDemoData = true;
    SampleGeometryType sampleGeometryType = SampleGeometryType::Pipe;
    int nodeCount = 0;
    int cellCount = 0;
    int faceCount = 0;
    int regionCount = 0;
    int patchCount = 0;
    QString dimension = "3D";
    QStringList cellTypes;
    QString gridStructure = "Structured"; // Structured | Unstructured | Hybrid
    std::array<double, 3> bboxMin{0.0, 0.0, 0.0};
    std::array<double, 3> bboxMax{0.0, 0.0, 0.0};
    QVector<MeshRegion> regions;
    QVector<BoundaryPatch> patches;
    MeshQualityMetrics quality;
};

struct PhaseDefinition {
    QString id;
    QString name;
    QString materialId;
    QString role = "primary"; // primary | secondary
    double surfaceTension = 0.072;
};

struct PhysicsConfig {
    QString simulationType = "steady"; // steady | transient
    QString flowType = "incompressible"; // incompressible | compressible
    QString flowRegime = "laminar"; // laminar | turbulent
    QString turbulenceFamily = "RANS"; // RANS | LES
    QString ransModel = "k-omega SST";
    QString lesModel = "WALE";
    double cmu = 0.09;
    double c1Eps = 1.44;
    double c2Eps = 1.92;
    double sigmaK = 0.85;
    double sigmaEps = 1.3;
    double betaStar = 0.09;
    double csSmagorinsky = 0.1;
    double cwWale = 0.325;
    double ckDynamic = 0.094;
    double cb1 = 0.1355; // Spalart-Allmaras
    double cb2 = 0.622;
    bool heatTransferEnabled = false;
    bool energyEquation = false;
    QString heatTransferMode = "none"; // none | fluid | conjugate
    QString multiphaseMode = "single"; // single | vof | eulerian
    QVector<PhaseDefinition> phases;
    bool gravityEnabled = false;
    double gravityX = 0.0;
    double gravityY = -9.81;
    double gravityZ = 0.0;
};

struct MaterialProperties {
    QString id;
    QString name;
    QString category = "fluid"; // fluid | solid
    bool isPredefined = true;
    double density = 1.204;
    double dynamicViscosity = 1.825e-5;
    double kinematicViscosity = 1.516e-5;
    double specificHeat = 1007.0;
    double thermalConductivity = 0.02514;
    double molecularWeight = 28.97;
    double gasConstant = 287.05;
    double gamma = 1.4;
    bool temperatureDependent = false;
    double referenceTemp = 293.15;
    // Used only when temperatureDependent is set
    QString viscosityLaw = "sutherland"; // sutherland | power_law
    double sutherlandConstant = 110.4;
    double powerLawExponent = 0.7;
    double conductivitySlope = 0.0;      // dk/dT
    double specificHeatSlope = 0.0;      // dCp/dT
};

struct BoundaryConditionEntry {
    QString patchId;
    QString type = "no_slip_wall";
    bool assigned = false;
    QString velocitySpecification = "magnitude"; // magnitude | components
    double velocityMagnitude = 1.0;
    double velocityX = 1.0;
    double velocityY = 0.0;
    double velocityZ = 0.0;
    double staticPressure = 101325.0;
    double temperature = 293.15;
    double massFlowRate = 0.1;
    QString turbulenceSpecMethod = "intensity_length"; // intensity_length | k_eps_omega
    double turbulenceIntensity = 5.0;
    double turbulenceLengthScale = 0.01;
    double turbulentKineticEnergy = 0.015;
    double turbulentDissipationRate = 0.12;
    double specificDissipationRate = 1.5;
    double heatFlux = 0.0;
    double phaseVolumeFraction = 1.0;
};

struct FieldValues {
    double velocityX = 0.0;
    double velocityY = 0.0;
    double velocityZ = 0.0;
    double pressure = 101325.0;
    double temperature = 293.15;
    double density = 1.204;
    double turbulentKineticEnergy = 0.01;
    double turbulentDissipationRate = 0.1;
    double specificDissipationRate = 1.0;
    double phaseVolumeFraction = 1.0;
};

struct InitialConditionsConfig {
    QString mode = "uniform"; // uniform | region
    FieldValues uniform;
    QMap<QString, FieldValues> regions;
};

struct FvmNumericalSettings {
    QString spatialScheme = "Second-order upwind";
    QString gradientScheme = "Gauss linear";
    QString divergenceScheme = "Gauss linearUpwind";
    QString laplacianScheme = "Gauss linear corrected";
    QString interpolationScheme = "Linear";
    QString temporalScheme = "Steady state";
    QString pressureVelocityCoupling = "SIMPLE";
    QString linearSolverPressure = "GAMG";
    QString linearSolverVelocity = "PBiCGStab";
    QString preconditioner = "DILU";
    double solverTolerance = 1e-6;
    double relativeTolerance = 0.01;
    int maxLinearIterations = 1000;
    double underRelaxationPressure = 0.3;
    double underRelaxationVelocity = 0.7;
    double underRelaxationTurbulence = 0.7;
    int pressureCorrectionIterations = 2;
};

struct FemNumericalSettings {
    QString elementOrder = "Linear (P1)";
    QString stabilization = "SUPG/PSPG";
    QString linearSolver = "GMRES";
    QString nonlinearSolver = "Newton-Raphson";
    QString preconditioner = "ILU";
    double convergenceTolerance = 1e-6;
    int maxNonlinearIterations = 25;
    double relaxationFactor = 0.85;
};

struct FdmNumericalSettings {
    QString structuredGridConfig = "Stretched Curvilinear";
    QString finiteDifferenceScheme = "WENO-5";
    int spatialAccuracyOrder = 5;
    QString schemeClass = "Upwind";
    QString timeIntegrationScheme = "RK3-TVD";
    int stencilWidth = 5;
    bool shockCapturingFilter = true;
};

struct NumericalSettingsConfig {
    FvmNumericalSettings fvm;
    FemNumericalSettings fem;
    FdmNumericalSettings fdm;
};

struct SolverConfig {
    int maxIterations = 150;
    double convergenceCriteria = 1e-5;
    double startTime = 0.0;
    double endTime = 1.0;
    double timeStepSize = 0.01;
    bool adaptiveTimeStepping = false;
    double maxCourantNumber = 1.0;
    int outputWriteInterval = 25;
    QString executionMode = "serial"; // serial | parallel
    int processorCount = 1;
    QString decompositionMethod = "scotch";
};

struct ResidualPoint {
    int iteration = 0;
    double time = 0.0;
    double continuity = 1.0;
    double velocityX = 1.0;
    double velocityY = 1.0;
    double velocityZ = 1.0;
    double pressure = 1.0;
    bool hasThermal = false;
    double temperature = 1.0;
    double energy = 1.0;
    bool hasTurbulence = false;
    double k = 1.0;
    double epsilon = 1.0;
    double omega = 1.0;
};

struct ResultsConfig {
    QString selectedVariable = "velocityMagnitude";
    bool showScalarContours = true;
    bool showVectorPlot = false;
    bool showStreamlines = false;
    bool showMeshOverlay = false;
    bool showSurface = true;
    bool showSlicePlane = false;
    QString slicePlaneAxis = "Z";
    double slicePlanePosition = 0.5;
    bool showIsoSurface = false;
    double isoValueNormalized = 0.6;
    bool probeEnabled = false;
    std::array<double, 3> probePoint{0.0, 0.0, 0.0};
    QString colorMap = "Jet"; // Jet | Viridis | Plasma | Coolwarm | Turbo
    bool autoScale = true;
    double minValue = 0.0;
    double maxValue = 2.4;
    int contourLevels = 12;
    bool showLegend = true;
    double opacity = 0.92;
    int timeStepIndex = 0;
    QVector<double> availableTimeSteps{0.0, 0.25, 0.5, 0.75, 1.0};
};

struct EngineeringOutputs {
    double minFieldValue = 0.0;
    double maxFieldValue = 0.0;
    double avgFieldValue = 0.0;
    double massFlowRate = 0.0;
    double pressureDrop = 0.0;
    double liftCoefficient = 0.0;
    double dragCoefficient = 0.0;
    double forceX = 0.0;
    double forceY = 0.0;
    double momentZ = 0.0;
    double heatTransferRate = 0.0;
};

struct BenchmarkProfilePoint {
    double coordinate = 0.0;
    double reference = 0.0;
    double simulated = 0.0;
};

struct BenchmarkCase {
    QString id;
    QString name;
    NumericalMethod numericalMethod = NumericalMethod::FVM;
    QString description;
    QString referenceQuantity;
    QString unit;
    double referenceValue = 0.0;
    double simulationValue = 0.0;
    double acceptanceTolerancePercent = 5.0;
    QVector<BenchmarkProfilePoint> profilePoints;
    bool isDemoData = true;
};

struct CfdProject {
    QString schemaVersion = "1.0.0";
    ProjectInfo projectInfo;
    MeshInfo mesh;
    PhysicsConfig physics;
    QVector<MaterialProperties> materials;
    QMap<QString, BoundaryConditionEntry> boundaryConditions;
    InitialConditionsConfig initialConditions;
    NumericalSettingsConfig numericalSettings;
    SolverConfig solverConfig;
    ResultsConfig resultsConfig;
    EngineeringOutputs engineeringOutputs;
    QVector<BenchmarkCase> benchmarks;
    QVector<ResidualPoint> demoResidualHistory;
};

// Which variables matter for a given physics selection. Forms, validation and
// the object tree all use these, so they always agree.
inline bool usesThermal(const PhysicsConfig& p) {
    return p.heatTransferEnabled || p.energyEquation || p.flowType == "compressible";
}
inline bool isTurbulent(const PhysicsConfig& p) { return p.flowRegime == "turbulent"; }
inline bool usesTurbulentK(const PhysicsConfig& p) {
    return isTurbulent(p) && (p.turbulenceFamily == "LES" ? p.lesModel == "Dynamic k-equation" : p.ransModel != "Spalart-Allmaras");
}
inline bool usesEpsilon(const PhysicsConfig& p) {
    return isTurbulent(p) && p.turbulenceFamily == "RANS" && p.ransModel.contains("epsilon");
}
inline bool usesOmega(const PhysicsConfig& p) {
    return isTurbulent(p) && p.turbulenceFamily == "RANS" && p.ransModel.contains("omega");
}
inline bool isMultiphase(const PhysicsConfig& p) { return p.multiphaseMode != "single"; }
inline bool isInflowType(const QString& bcType) {
    return bcType == "velocity_inlet" || bcType == "pressure_inlet" || bcType == "mass_flow_inlet" || bcType == "far_field";
}

inline QString methodToString(NumericalMethod m) {
    switch (m) {
        case NumericalMethod::FVM: return "FVM";
        case NumericalMethod::FEM: return "FEM";
        case NumericalMethod::FDM: return "FDM";
    }
    return "FVM";
}

inline NumericalMethod methodFromString(const QString& s) {
    if (s == "FEM") return NumericalMethod::FEM;
    if (s == "FDM") return NumericalMethod::FDM;
    return NumericalMethod::FVM;
}

inline SolverEngine engineForMethod(NumericalMethod m) {
    switch (m) {
        case NumericalMethod::FVM: return SolverEngine::OpenFOAM;
        case NumericalMethod::FEM: return SolverEngine::ElmerFEM;
        case NumericalMethod::FDM: return SolverEngine::OpenSBLI;
    }
    return SolverEngine::OpenFOAM;
}

inline QString engineToString(SolverEngine e) {
    switch (e) {
        case SolverEngine::OpenFOAM: return "OpenFOAM";
        case SolverEngine::ElmerFEM: return "Elmer FEM";
        case SolverEngine::OpenSBLI: return "OpenSBLI";
    }
    return "OpenFOAM";
}

inline SolverEngine engineFromString(const QString& s) {
    if (s == "Elmer FEM") return SolverEngine::ElmerFEM;
    if (s == "OpenSBLI") return SolverEngine::OpenSBLI;
    return SolverEngine::OpenFOAM;
}

} // namespace nstl::cfd
