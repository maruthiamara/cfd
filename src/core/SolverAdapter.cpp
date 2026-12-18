#include "SolverAdapter.h"
#include <QRandomGenerator>
#include <algorithm>

namespace nstl::cfd {

namespace {

// Behaviour shared by all mock engines. Replace an engine class below with a real
// adapter to connect a backend; the user interface only uses ISolverAdapter.
class MockSolverAdapterBase : public ISolverAdapter {
public:
    explicit MockSolverAdapterBase(SolverEngine eng) : m_engine(eng) {}

    SolverEngine engine() const override { return m_engine; }

    const EngineCapabilities& getCapabilities() const override {
        return CapabilityRegistry::get(m_engine);
    }

    QVector<ValidationIssue> validateConfiguration(const CfdProject& project) const override {
        return ProjectValidator::validate(project).issues;
    }

    QString startSimulation(const CfdProject& project) const override {
        return QString("[SIMULATED] %1 mock adapter initialized for \"%2\" (%3, %4 core(s)). No backend solver is running.")
            .arg(engineToString(m_engine),
                 project.projectInfo.name,
                 project.solverConfig.executionMode)
            .arg(project.solverConfig.processorCount);
    }

    QString pauseSimulation() const override {
        return QString("[SIMULATED] %1 execution paused.").arg(engineToString(m_engine));
    }

    QString resumeSimulation() const override {
        return QString("[SIMULATED] %1 execution resumed.").arg(engineToString(m_engine));
    }

    QString stopSimulation() const override {
        return QString("[SIMULATED] %1 execution stopped by user.").arg(engineToString(m_engine));
    }

    ResidualPoint retrieveResiduals(const CfdProject& project, int iteration,
                                    const ResidualPoint* prev) const override {
        const double decay = (m_engine == SolverEngine::OpenFOAM)
                                 ? 0.945
                                 : (m_engine == SolverEngine::ElmerFEM ? 0.92 : 0.955);
        const double floorVal = std::max(project.solverConfig.convergenceCriteria * 0.2, 1e-8);
        auto nextVal = [&](double prevVal, double initVal, double rate) {
            const double noise = 0.85 + QRandomGenerator::global()->generateDouble() * 0.32;
            const double base = (prev != nullptr) ? (prevVal * rate) : initVal;
            return std::max(floorVal, base * noise);
        };

        const double dt = (project.physics.simulationType == "transient") ? project.solverConfig.timeStepSize : 1.0;
        ResidualPoint pt;
        pt.iteration = iteration;
        pt.time = project.solverConfig.startTime + iteration * dt;
        pt.continuity = nextVal(prev ? prev->continuity : 0.0, 0.42, decay);
        pt.velocityX = nextVal(prev ? prev->velocityX : 0.0, 0.31, decay * 0.99);
        pt.velocityY = nextVal(prev ? prev->velocityY : 0.0, 0.25, decay * 0.99);
        pt.velocityZ = nextVal(prev ? prev->velocityZ : 0.0, 0.18, decay * 0.99);
        pt.pressure = nextVal(prev ? prev->pressure : 0.0, 0.52, decay * 1.005);

        if (project.physics.heatTransferEnabled || project.physics.flowType == "compressible") {
            pt.hasThermal = true;
            pt.temperature = nextVal(prev ? prev->temperature : 0.0, 0.35, decay * 0.995);
            pt.energy = nextVal(prev ? prev->energy : 0.0, 0.29, decay * 0.992);
        }
        if (project.physics.flowRegime == "turbulent") {
            pt.hasTurbulence = true;
            pt.k = nextVal(prev ? prev->k : 0.0, 0.22, decay * 1.008);
            pt.epsilon = nextVal(prev ? prev->epsilon : 0.0, 0.24, decay * 1.006);
            pt.omega = nextVal(prev ? prev->omega : 0.0, 0.26, decay * 1.006);
        }
        return pt;
    }

    EngineeringOutputs retrieveResults(const CfdProject& project) const override {
        EngineeringOutputs o = project.engineeringOutputs;
        if (o.massFlowRate != 0.0) return o;
        // New projects have no predefined outputs: use the demonstration set of their geometry.
        switch (project.mesh.sampleGeometryType) {
            case SampleGeometryType::Pipe: return {0.0, 2.35, 1.85, 0.362, 412.6, 0.0, 0.024, 1.82, 0.0, 0.0, 0.0};
            case SampleGeometryType::HeatedBlock: return {295.15, 363.15, 318.4, 2.89, 48.2, 0.04, 0.68, 1.45, 0.08, 0.02, 1420.5};
            case SampleGeometryType::ChannelBump: return {0.0, 1.48, 1.18, 404.5, 12450.0, 0.19, 0.084, 192.4, 435.2, 12.8, 0.0};
        }
        return o;
    }

protected:
    static PreparedSolverInput prepared(SolverEngine engine, const QString& summary) {
        PreparedSolverInput out;
        out.engine = engine;
        out.isMockPayload = true;
        out.summary = summary;
        return out;
    }

private:
    SolverEngine m_engine;
};

class OpenFoamAdapter final : public MockSolverAdapterBase {
public:
    OpenFoamAdapter() : MockSolverAdapterBase(SolverEngine::OpenFOAM) {}
    PreparedSolverInput prepareInputConfiguration(const CfdProject& p) const override {
        auto out = prepared(SolverEngine::OpenFOAM, QString("Prepared mock OpenFOAM dictionary set for \"%1\"").arg(p.projectInfo.name));
        const auto& n = p.numericalSettings.fvm;
        out.generatedFiles["system/controlDict"] =
            QString("application %1;\nstartTime %2;\nendTime %3;\ndeltaT %4;\nadjustTimeStep %5;\nmaxCo %6;")
                .arg(p.physics.simulationType == "steady" ? "simpleFoam" : "pimpleFoam")
                .arg(p.solverConfig.startTime)
                .arg(p.physics.simulationType == "steady" ? double(p.solverConfig.maxIterations) : p.solverConfig.endTime)
                .arg(p.solverConfig.timeStepSize)
                .arg(p.solverConfig.adaptiveTimeStepping ? "yes" : "no")
                .arg(p.solverConfig.maxCourantNumber);
        out.generatedFiles["system/fvSchemes"] =
            QString("gradSchemes { default %1; }\ndivSchemes { default %2; }\nlaplacianSchemes { default %3; }\ninterpolationSchemes { default %4; }")
                .arg(n.gradientScheme, n.divergenceScheme, n.laplacianScheme, n.interpolationScheme);
        out.generatedFiles["system/fvSolution"] =
            QString("p { solver %1; tolerance %2; relTol %3; }\nU { solver %4; preconditioner %5; }")
                .arg(n.linearSolverPressure).arg(n.solverTolerance).arg(n.relativeTolerance)
                .arg(n.linearSolverVelocity, n.preconditioner);
        return out;
    }
};

class ElmerAdapter final : public MockSolverAdapterBase {
public:
    ElmerAdapter() : MockSolverAdapterBase(SolverEngine::ElmerFEM) {}
    PreparedSolverInput prepareInputConfiguration(const CfdProject& p) const override {
        auto out = prepared(SolverEngine::ElmerFEM, QString("Prepared mock Elmer FEM case.sif deck for \"%1\"").arg(p.projectInfo.name));
        out.generatedFiles["case.sif"] =
            QString("Header\n  Mesh DB \".\" \"%1\"\nSimulation\n  Simulation Type = %2\n  Element Order = %3\n  Linear System Preconditioning = %4\nEnd")
                .arg(p.mesh.fileName, p.physics.simulationType == "steady" ? "Steady state" : "Transient",
                     p.numericalSettings.fem.elementOrder, p.numericalSettings.fem.preconditioner);
        return out;
    }
};

class OpenSbliAdapter final : public MockSolverAdapterBase {
public:
    OpenSbliAdapter() : MockSolverAdapterBase(SolverEngine::OpenSBLI) {}
    PreparedSolverInput prepareInputConfiguration(const CfdProject& p) const override {
        auto out = prepared(SolverEngine::OpenSBLI, QString("Prepared mock OpenSBLI Python/OPS script for \"%1\"").arg(p.projectInfo.name));
        const auto& n = p.numericalSettings.fdm;
        out.generatedFiles["opensbli_case.py"] =
            QString("# Mock OpenSBLI Configuration\nscheme = \"%1\"\norder = %2\ntime_integration = \"%3\"\nstencil = %4\nniter = %5")
                .arg(n.finiteDifferenceScheme).arg(n.spatialAccuracyOrder).arg(n.timeIntegrationScheme)
                .arg(n.stencilWidth).arg(p.solverConfig.maxIterations);
        return out;
    }
};

} // namespace

std::unique_ptr<ISolverAdapter> createSolverAdapter(SolverEngine engine) {
    switch (engine) {
        case SolverEngine::OpenFOAM: return std::make_unique<OpenFoamAdapter>();
        case SolverEngine::ElmerFEM: return std::make_unique<ElmerAdapter>();
        case SolverEngine::OpenSBLI: return std::make_unique<OpenSbliAdapter>();
    }
    return std::make_unique<OpenFoamAdapter>();
}

} // namespace nstl::cfd
