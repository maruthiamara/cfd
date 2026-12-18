#pragma once

#include "CapabilityRegistry.h"
#include "CfdTypes.h"
#include "Validation.h"
#include <QMap>
#include <QString>
#include <memory>

namespace nstl::cfd {

struct PreparedSolverInput {
    SolverEngine engine = SolverEngine::OpenFOAM;
    bool isMockPayload = true;
    QMap<QString, QString> generatedFiles;
    QString summary;
};

class ISolverAdapter {
public:
    virtual ~ISolverAdapter() = default;
    virtual SolverEngine engine() const = 0;
    virtual const EngineCapabilities& getCapabilities() const = 0;
    virtual QVector<ValidationIssue> validateConfiguration(const CfdProject& project) const = 0;
    virtual PreparedSolverInput prepareInputConfiguration(const CfdProject& project) const = 0;
    virtual QString startSimulation(const CfdProject& project) const = 0;
    virtual QString pauseSimulation() const = 0;
    virtual QString resumeSimulation() const = 0;
    virtual QString stopSimulation() const = 0;
    virtual ResidualPoint retrieveResiduals(const CfdProject& project, int iteration,
                                            const ResidualPoint* prev) const = 0;
    virtual EngineeringOutputs retrieveResults(const CfdProject& project) const = 0;
};

std::unique_ptr<ISolverAdapter> createSolverAdapter(SolverEngine engine);

} // namespace nstl::cfd
