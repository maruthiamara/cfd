#pragma once

#include "CfdTypes.h"
#include <QMap>
#include <QString>
#include <QVector>

namespace nstl::cfd {

struct ValidationIssue {
    QString id;
    WorkflowModuleId module = WorkflowModuleId::Project;
    bool isError = true; // true = error, false = warning
    QString message;
};

struct ValidationSummary {
    QVector<ValidationIssue> issues;
    QMap<WorkflowModuleId, ModuleStatus> moduleStatuses;
    bool canRunSolver = false;
    int completedCount = 0;
    int totalRequiredCount = 8;
};

class ProjectValidator {
public:
    static ValidationSummary validate(const CfdProject& project,
                                      SolverRunStatus solverStatus = SolverRunStatus::Idle);
    static QString moduleTitle(WorkflowModuleId id);
};

} // namespace nstl::cfd
