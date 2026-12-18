#include "DemoData.h"
#include <QDateTime>
#include <algorithm>
#include <cmath>

namespace nstl::cfd {

QVector<MaterialProperties> DemoData::predefinedMaterials() {
    return {
        {"mat-air", "Air (Standard 293 K)", "fluid", true, 1.204, 1.825e-5, 1.516e-5, 1007.0, 0.02514, 28.97, 287.05, 1.4, false, 293.15},
        {"mat-water", "Water (Liquid 293 K)", "fluid", true, 998.2, 1.002e-3, 1.004e-6, 4182.0, 0.598, 18.015, 461.5, 1.0, false, 293.15},
        {"mat-nitrogen", "Nitrogen (N2 Gas)", "fluid", true, 1.165, 1.76e-5, 1.51e-5, 1040.0, 0.0258, 28.013, 296.8, 1.4, false, 293.15},
        {"mat-oil", "Engine Oil (SAE 30)", "fluid", true, 888.0, 0.29, 3.266e-4, 1880.0, 0.145, 280.0, 29.7, 1.0, true, 293.15},
        {"mat-aluminium", "Aluminium (6061-T6)", "solid", true, 2700.0, 1e12, 1e9, 896.0, 167.0, 26.98, 0.0, 1.0, false, 293.15},
        {"mat-steel", "Stainless Steel (304)", "solid", true, 7900.0, 1e12, 1e9, 500.0, 16.2, 55.85, 0.0, 1.0, false, 293.15},
    };
}

BoundaryConditionEntry DemoData::createDefaultBc(const QString& patchId) {
    BoundaryConditionEntry bc;
    bc.patchId = patchId;
    return bc;
}

MeshInfo DemoData::sampleMesh(SampleGeometryType type) {
    MeshInfo m;
    m.loaded = true;
    m.format = "CGNS";
    m.isDemoData = true;
    m.sampleGeometryType = type;

    if (type == SampleGeometryType::Pipe) {
        m.fileName = "demo_pipe_flow_fvm.cgns";
        m.fileSizeBytes = 4820992;
        m.nodeCount = 48250;
        m.cellCount = 44800;
        m.faceCount = 136420;
        m.regionCount = 1;
        m.patchCount = 4;
        m.dimension = "3D";
        m.cellTypes = {"Hexahedron (Hex8)", "Prism (Wedge6)"};
        m.gridStructure = "Structured";
        m.bboxMin = {-2.0, -0.25, -0.25};
        m.bboxMax = {2.0, 0.25, 0.25};
        m.regions = {{"reg-pipe-fluid", "pipe_fluid_domain", "fluid", 44800, 0.7854, true, "mat-water"}};
        m.patches = {
            {"patch-pipe-inlet", "inlet", "inlet", 640, 0.1963, "#2563eb", true},
            {"patch-pipe-outlet", "outlet", "outlet", 640, 0.1963, "#dc2626", true},
            {"patch-pipe-wall", "pipe_wall", "wall", 4480, 6.283, "#64748b", true},
            {"patch-pipe-sym", "symmetry_plane", "symmetry", 1120, 2.0, "#0d9488", true},
        };
        m.quality = {0.31, 0.08, 14.2, 3.1, 6.4, 8.2e-7, 3.4e-5,
                     "Valid (Single Connected Domain)", 0, "Demo Pre-checked", "passed",
                     {"[DEMO DATA] Mesh quality metrics are within recommended FVM/FEM limits."}};
    } else if (type == SampleGeometryType::HeatedBlock) {
        m.fileName = "demo_thermal_cht_fem.cgns";
        m.fileSizeBytes = 7140352;
        m.nodeCount = 62410;
        m.cellCount = 185320;
        m.faceCount = 382910;
        m.regionCount = 2;
        m.patchCount = 5;
        m.dimension = "3D";
        m.cellTypes = {"Tetrahedron (Tet4)", "Prism (Wedge6)"};
        m.gridStructure = "Unstructured";
        m.bboxMin = {-1.8, -0.5, -0.5};
        m.bboxMax = {1.8, 0.5, 0.5};
        m.regions = {
            {"reg-cht-fluid", "air_cooling_channel", "fluid", 148200, 3.35, true, "mat-air"},
            {"reg-cht-solid", "aluminium_heat_sink", "solid", 37120, 0.25, true, "mat-aluminium"},
        };
        m.patches = {
            {"patch-cht-inlet", "inlet", "inlet", 1420, 1.0, "#2563eb", true},
            {"patch-cht-outlet", "outlet", "outlet", 1420, 1.0, "#dc2626", true},
            {"patch-cht-outer", "channel_walls", "wall", 8920, 14.4, "#64748b", true},
            {"patch-cht-heater", "heater_base", "wall", 1850, 0.5, "#ea580c", true},
            {"patch-cht-sym", "symmetry", "symmetry", 2200, 3.6, "#0d9488", true},
        };
        m.quality = {0.54, 0.19, 38.6, 11.4, 11.8, 2.1e-8, 9.8e-5,
                     "Valid (Multi-Region Interface)", 0, "Demo Pre-checked", "passed",
                     {"[DEMO DATA] Conformal fluid-solid interface detected for Conjugate Heat Transfer."}};
    } else {
        m.fileName = "demo_structured_bump_fdm.cgns";
        m.fileSizeBytes = 6291456;
        m.nodeCount = 102400;
        m.cellCount = 98304;
        m.faceCount = 298752;
        m.regionCount = 1;
        m.patchCount = 4;
        m.dimension = "3D";
        m.cellTypes = {"Hexahedron (Hex8)"};
        m.gridStructure = "Structured";
        m.bboxMin = {-2.0, -0.45, -0.4};
        m.bboxMax = {2.0, 0.55, 0.4};
        m.regions = {{"reg-fdm-fluid", "structured_channel_block", "fluid", 98304, 3.12, true, "mat-air"}};
        m.patches = {
            {"patch-fdm-inlet", "supersonic_inlet", "inlet", 1024, 0.8, "#2563eb", true},
            {"patch-fdm-outlet", "supersonic_outlet", "outlet", 1024, 0.8, "#dc2626", true},
            {"patch-fdm-wall", "bump_bottom_wall", "wall", 3072, 3.25, "#64748b", true},
            {"patch-fdm-farfield", "far_field_top", "far_field", 3072, 3.2, "#7c3aed", true},
        };
        m.quality = {0.18, 0.04, 9.5, 1.8, 4.2, 1.5e-6, 4.1e-5,
                     "Valid (Single Connected Domain)", 0, "Demo Pre-checked", "passed",
                     {"[DEMO DATA] Single-block structured curvilinear grid compatible with OpenSBLI FDM."}};
    }
    return m;
}

QVector<BenchmarkCase> DemoData::demoBenchmarks() {
    return {
        {"bm-lid", "Lid-Driven Cavity (Re = 1000)", NumericalMethod::FVM,
         "2D steady cavity flow compared against Ghia et al. (1982).",
         "Centerline Peak u/U_lid", "-", 0.3829, 0.3794, 2.5,
         {{0.0, 0.0, 0.0}, {0.2, -0.202, -0.198}, {0.4, -0.371, -0.365}, {0.6, -0.118, -0.114}, {0.8, 0.215, 0.211}, {1.0, 1.0, 1.0}}, true},
        {"bm-pipe", "Laminar Pipe Flow (Hagen-Poiseuille)", NumericalMethod::FVM,
         "Fully developed laminar pipe flow at Re = 500 vs analytical friction factor.",
         "Friction Factor f = 64/Re", "-", 0.128, 0.1292, 2.0,
         {{-1.0, 0.0, 0.0}, {-0.6, 0.64, 0.635}, {-0.2, 0.96, 0.956}, {0.0, 1.0, 0.996}, {0.2, 0.96, 0.956}, {0.6, 0.64, 0.635}, {1.0, 0.0, 0.0}}, true},
        {"bm-bfs", "Flow Over a Backward-Facing Step", NumericalMethod::FVM,
         "Turbulent separation & reattachment (Re_h = 37,500) vs Driver & Seegmiller.",
         "Reattachment x_r/H", "-", 6.26, 6.08, 5.0,
         {{1.0, -0.12, -0.11}, {2.0, -0.18, -0.16}, {4.0, -0.09, -0.07}, {6.0, 0.01, 0.03}, {8.0, 0.24, 0.26}, {10.0, 0.41, 0.42}}, true},
        {"bm-cyl", "Flow Over a Circular Cylinder (Re = 100)", NumericalMethod::FDM,
         "Unsteady vortex shedding Strouhal number benchmark.",
         "Strouhal Number St", "-", 0.164, 0.166, 3.0,
         {{0, 1.33, 1.34}, {30, 1.28, 1.27}, {60, 1.15, 1.17}, {90, 1.05, 1.04}, {120, 1.12, 1.14}}, true},
        {"bm-plate", "Flat Plate Boundary Layer (Blasius)", NumericalMethod::FEM,
         "Zero-pressure-gradient laminar boundary layer vs Blasius solution.",
         "Skin Friction C_f", "-", 0.00297, 0.00303, 3.0,
         {{0.0, 0.0, 0.0}, {1.0, 0.3298, 0.327}, {2.0, 0.6298, 0.625}, {3.0, 0.8461, 0.841}, {4.0, 0.9555, 0.953}, {5.0, 0.9915, 0.990}}, true},
        {"bm-cond", "Steady Heat Conduction", NumericalMethod::FEM,
         "Fourier conduction across multi-material block with fixed temperatures.",
         "Heat Flux q\"", "W/m2", 4250.0, 4244.8, 1.0,
         {{0.0, 373.15, 373.15}, {0.2, 358.15, 358.1}, {0.4, 343.15, 343.0}, {0.6, 328.15, 328.2}, {0.8, 313.15, 313.1}, {1.0, 298.15, 298.15}}, true},
    };
}

namespace {
QVector<ResidualPoint> buildDemoResiduals(int count, bool thermal, bool turb) {
    QVector<ResidualPoint> pts;
    pts.reserve(count);
    for (int i = 1; i <= count; ++i) {
        const double f = std::exp(-i * 0.055);
        const double wave = 1.0 + 0.14 * std::sin(i * 0.45);
        ResidualPoint p;
        p.iteration = i;
        p.time = i * 0.01;
        p.continuity = std::max(1.2e-6, 0.45 * f * wave);
        p.velocityX = std::max(8.5e-7, 0.32 * f * (1.0 + 0.1 * std::cos(i * 0.3)));
        p.velocityY = std::max(6.2e-7, 0.24 * f * wave);
        p.velocityZ = std::max(4.1e-7, 0.19 * f);
        p.pressure = std::max(1.8e-6, 0.55 * std::exp(-i * 0.048) * wave);
        p.hasThermal = thermal;
        if (thermal) {
            p.temperature = std::max(5.5e-7, 0.31 * f);
            p.energy = std::max(4.9e-7, 0.28 * f);
        }
        p.hasTurbulence = turb;
        if (turb) {
            p.k = std::max(2.1e-6, 0.26 * std::exp(-i * 0.045));
            p.epsilon = std::max(2.4e-6, 0.27 * std::exp(-i * 0.044));
            p.omega = std::max(2.6e-6, 0.29 * std::exp(-i * 0.044));
        }
        pts.push_back(p);
    }
    return pts;
}
} // namespace

CfdProject DemoData::createBlankProject(const QString& name,
                                        const QString& description,
                                        NumericalMethod method,
                                        const QString& category,
                                        const QString& unitSystem) {
    const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    CfdProject p;
    p.projectInfo.id = QString("proj-%1").arg(QDateTime::currentMSecsSinceEpoch());
    p.projectInfo.name = name.trimmed().isEmpty() ? "Untitled CFD Project" : name.trimmed();
    p.projectInfo.description = description;
    p.projectInfo.numericalMethod = method;
    p.projectInfo.solverEngine = engineForMethod(method);
    p.projectInfo.simulationCategory = category;
    p.projectInfo.unitSystem = unitSystem;
    p.projectInfo.createdAt = now;
    p.projectInfo.updatedAt = now;
    p.projectInfo.isDemo = false;

    p.mesh.loaded = false;
    p.mesh.sampleGeometryType = (method == NumericalMethod::FDM)
                                    ? SampleGeometryType::ChannelBump
                                    : (method == NumericalMethod::FEM ? SampleGeometryType::HeatedBlock
                                                                      : SampleGeometryType::Pipe);
    p.physics.simulationType = (method == NumericalMethod::FDM) ? "transient" : "steady";
    p.physics.flowType = (method == NumericalMethod::FDM) ? "compressible" : "incompressible";
    p.physics.turbulenceFamily = (method == NumericalMethod::FDM) ? "LES" : "RANS";
    p.physics.phases = {{"phase-1", "Air", "mat-air", "primary", 0.072}};
    p.materials = predefinedMaterials();
    p.benchmarks = demoBenchmarks();
    return p;
}

QVector<CfdProject> DemoData::createDemoProjects() {
    const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    // 1. FVM Pipe Flow
    CfdProject fvm;
    fvm.projectInfo = {"demo-fvm-pipe", "Demo 1: Incompressible Pipe Flow (FVM)",
                       "Turbulent water flow through a circular pipe using OpenFOAM (FVM) with k-omega SST.",
                       NumericalMethod::FVM, SolverEngine::OpenFOAM, "Internal Flow", "SI (m, kg, s, K)", now, now, true};
    fvm.mesh = sampleMesh(SampleGeometryType::Pipe);
    fvm.physics.simulationType = "steady";
    fvm.physics.flowType = "incompressible";
    fvm.physics.flowRegime = "turbulent";
    fvm.physics.turbulenceFamily = "RANS";
    fvm.physics.ransModel = "k-omega SST";
    fvm.physics.phases = {{"phase-1", "Water", "mat-water", "primary", 0.072}};
    fvm.materials = predefinedMaterials();
    {
        auto inBc = createDefaultBc("patch-pipe-inlet");
        inBc.type = "velocity_inlet"; inBc.assigned = true; inBc.velocityMagnitude = 1.85; inBc.velocityX = 1.85;
        auto outBc = createDefaultBc("patch-pipe-outlet");
        outBc.type = "pressure_outlet"; outBc.assigned = true;
        auto wallBc = createDefaultBc("patch-pipe-wall");
        wallBc.type = "no_slip_wall"; wallBc.assigned = true;
        auto symBc = createDefaultBc("patch-pipe-sym");
        symBc.type = "symmetry"; symBc.assigned = true;
        fvm.boundaryConditions = {{"patch-pipe-inlet", inBc}, {"patch-pipe-outlet", outBc},
                                  {"patch-pipe-wall", wallBc}, {"patch-pipe-sym", symBc}};
    }
    fvm.initialConditions.uniform.velocityX = 1.5;
    fvm.initialConditions.uniform.density = 998.2;
    fvm.solverConfig = {150, 1e-5, 0.0, 1.0, 0.01, false, 1.0, 25, "parallel", 4, "scotch"};
    fvm.resultsConfig.selectedVariable = "velocityMagnitude";
    fvm.resultsConfig.showStreamlines = true;
    fvm.resultsConfig.colorMap = "Jet";
    fvm.engineeringOutputs = {0.0, 2.35, 1.85, 0.362, 412.6, 0.0, 0.024, 1.82, 0.0, 0.0, 0.0};
    fvm.benchmarks = demoBenchmarks();
    fvm.demoResidualHistory = buildDemoResiduals(120, false, true);

    // 2. FEM Conjugate Heat Transfer
    CfdProject fem;
    fem.projectInfo = {"demo-fem-cht", "Demo 2: Thermal-Fluid Conjugate Heat Transfer (FEM)",
                       "Steady conjugate heat transfer over an aluminium heat sink in air using Elmer FEM.",
                       NumericalMethod::FEM, SolverEngine::ElmerFEM, "Thermal & Conjugate Heat Transfer", "SI (m, kg, s, K)", now, now, true};
    fem.mesh = sampleMesh(SampleGeometryType::HeatedBlock);
    fem.physics.simulationType = "steady";
    fem.physics.flowType = "incompressible";
    fem.physics.flowRegime = "laminar";
    fem.physics.heatTransferEnabled = true;
    fem.physics.energyEquation = true;
    fem.physics.heatTransferMode = "conjugate";
    fem.physics.gravityEnabled = true;
    fem.physics.phases = {{"phase-1", "Air", "mat-air", "primary", 0.072}};
    fem.materials = predefinedMaterials();
    {
        auto inBc = createDefaultBc("patch-cht-inlet");
        inBc.type = "velocity_inlet"; inBc.assigned = true; inBc.velocityMagnitude = 2.4; inBc.temperature = 295.15;
        auto outBc = createDefaultBc("patch-cht-outlet");
        outBc.type = "pressure_outlet"; outBc.assigned = true;
        auto wallBc = createDefaultBc("patch-cht-outer");
        wallBc.type = "adiabatic_wall"; wallBc.assigned = true;
        auto heatBc = createDefaultBc("patch-cht-heater");
        heatBc.type = "fixed_temperature"; heatBc.assigned = true; heatBc.temperature = 363.15;
        auto symBc = createDefaultBc("patch-cht-sym");
        symBc.type = "symmetry"; symBc.assigned = true;
        fem.boundaryConditions = {{"patch-cht-inlet", inBc}, {"patch-cht-outlet", outBc},
                                  {"patch-cht-outer", wallBc}, {"patch-cht-heater", heatBc},
                                  {"patch-cht-sym", symBc}};
    }
    fem.initialConditions.uniform.velocityX = 2.0;
    fem.initialConditions.uniform.temperature = 295.15;
    fem.solverConfig = {100, 1e-6, 0.0, 1.0, 0.05, false, 1.0, 20, "serial", 1, "metis"};
    fem.resultsConfig.selectedVariable = "temperature";
    fem.resultsConfig.showVectorPlot = true;
    fem.resultsConfig.colorMap = "Turbo";
    fem.resultsConfig.minValue = 295.15;
    fem.resultsConfig.maxValue = 363.15;
    fem.engineeringOutputs = {295.15, 363.15, 318.4, 2.89, 48.2, 0.04, 0.68, 1.45, 0.08, 0.02, 1420.5};
    fem.benchmarks = demoBenchmarks();
    fem.demoResidualHistory = buildDemoResiduals(90, true, false);

    // 3. FDM Compressible Flow
    CfdProject fdm;
    fdm.projectInfo = {"demo-fdm-bump", "Demo 3: Structured-Grid Compressible Flow (FDM)",
                       "Transient compressible flow over a curvilinear channel bump using OpenSBLI (FDM).",
                       NumericalMethod::FDM, SolverEngine::OpenSBLI, "Compressible / High-Speed Flow", "SI (m, kg, s, K)", now, now, true};
    fdm.mesh = sampleMesh(SampleGeometryType::ChannelBump);
    fdm.physics.simulationType = "transient";
    fdm.physics.flowType = "compressible";
    fdm.physics.flowRegime = "turbulent";
    fdm.physics.turbulenceFamily = "LES";
    fdm.physics.lesModel = "WALE";
    fdm.physics.heatTransferEnabled = true;
    fdm.physics.energyEquation = true;
    fdm.physics.heatTransferMode = "fluid";
    fdm.physics.phases = {{"phase-1", "Air", "mat-air", "primary", 0.072}};
    fdm.materials = predefinedMaterials();
    {
        auto inBc = createDefaultBc("patch-fdm-inlet");
        inBc.type = "velocity_inlet"; inBc.assigned = true; inBc.velocityMagnitude = 420.0; inBc.temperature = 288.15;
        auto outBc = createDefaultBc("patch-fdm-outlet");
        outBc.type = "outflow"; outBc.assigned = true;
        auto wallBc = createDefaultBc("patch-fdm-wall");
        wallBc.type = "no_slip_wall"; wallBc.assigned = true;
        auto ffBc = createDefaultBc("patch-fdm-farfield");
        ffBc.type = "far_field"; ffBc.assigned = true; ffBc.velocityMagnitude = 420.0; ffBc.temperature = 288.15;
        fdm.boundaryConditions = {{"patch-fdm-inlet", inBc}, {"patch-fdm-outlet", outBc},
                                  {"patch-fdm-wall", wallBc}, {"patch-fdm-farfield", ffBc}};
    }
    fdm.initialConditions.uniform.velocityX = 420.0;
    fdm.initialConditions.uniform.temperature = 288.15;
    fdm.solverConfig = {200, 1e-5, 0.0, 0.02, 0.0001, false, 0.5, 20, "parallel", 8, "simple"};
    fdm.resultsConfig.selectedVariable = "machNumber";
    fdm.resultsConfig.showStreamlines = true;
    fdm.resultsConfig.showMeshOverlay = true;
    fdm.resultsConfig.colorMap = "Plasma";
    fdm.resultsConfig.maxValue = 1.48;
    fdm.engineeringOutputs = {0.0, 1.48, 1.18, 404.5, 12450.0, 0.19, 0.084, 192.4, 435.2, 12.8, 0.0};
    fdm.benchmarks = demoBenchmarks();
    fdm.demoResidualHistory = buildDemoResiduals(140, true, true);

    return {fvm, fem, fdm};
}

} // namespace nstl::cfd
