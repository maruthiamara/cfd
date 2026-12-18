#pragma once

#include "core/CfdTypes.h"
#include "core/Validation.h"
#include "viewport/CfdViewport3D.h"
#include "ResidualPlotWidget.h"
#include "WorkflowModules.h"
#include <QAction>
#include <QMainWindow>
#include <QTimer>
#include <functional>
#include <QVector>

class QLabel;
class QProgressBar;
class QToolButton;

namespace Ui {
class MainWindow;
}

namespace nstl::cfd {

class MainWindow final : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void setupMenusAndToolbar();
    void setupWorkflowModules();
    void setupStatusBar();
    void arrangeDocks(bool propertiesOnRight);
    void openModule(WorkflowModuleId module);
    void showStackPage(int index);
    void activateProject(const QString& id);
    void updateSolverUi(bool canRun);
    void applyTheme(bool dark);
    CfdProject& activeProject();
    const CfdProject& activeProject() const;
    void mutateProject(const std::function<void(CfdProject&)>& mutator, bool recordUndo = true);
    void refreshAllUi();
    void appendLog(const QString& level, const QString& source, const QString& message);

    void onNewProject();
    void onExportJson();
    void onImportJson();
    void onUndo();
    void onRedo();
    void onValidate();
    void onInitializeSolver();
    void onRunSolver();
    void onPauseSolver();
    void onResumeSolver();
    void onStopSolver();
    void onRestartSolver();
    void onSolverTick();
    void onCheckMesh();
    void onUseRecommended();

    Ui::MainWindow* ui = nullptr;
    CfdViewportContainer* m_viewport = nullptr;
    ResidualPlotWidget* m_residualPlot = nullptr;
    QVector<ModulePageBase*> m_pages;

    ProjectModulePage* m_projPage = nullptr;
    MeshModulePage* m_meshPage = nullptr;
    PhysicsModulePage* m_physPage = nullptr;
    MaterialsModulePage* m_matPage = nullptr;
    BoundaryConditionsModulePage* m_bcPage = nullptr;
    InitialConditionsModulePage* m_icPage = nullptr;
    NumericalSettingsModulePage* m_numPage = nullptr;
    SolverModulePage* m_solverPage = nullptr;
    ResultsModulePage* m_resPage = nullptr;
    VerificationModulePage* m_verPage = nullptr;

    QVector<CfdProject> m_projects;
    QString m_activeProjectId;
    QVector<CfdProject> m_undoStack;
    QVector<CfdProject> m_redoStack;

    WorkflowModuleId m_activeModule = WorkflowModuleId::Project;
    QString m_selectedPatchId;
    bool m_darkMode = false;
    bool m_showAxes = true;
    bool m_propertiesOnRight = true;
    bool m_failNextRun = false;

    QAction* m_actFail = nullptr;
    QAction* m_actUndo = nullptr;
    QAction* m_actRedo = nullptr;
    QAction* m_actDark = nullptr;
    QAction* m_actInit = nullptr;
    QAction* m_actRun = nullptr;
    QAction* m_actPause = nullptr;
    QAction* m_actResume = nullptr;
    QAction* m_actStop = nullptr;
    QAction* m_actRestart = nullptr;
    QLabel* m_engineLabel = nullptr;
    QLabel* m_solverChip = nullptr;
    QProgressBar* m_statusProgress = nullptr;

    SolverRunStatus m_solverStatus = SolverRunStatus::Idle;
    int m_currentIter = 0;
    double m_elapsedSec = 0.0;
    QVector<ResidualPoint> m_liveResiduals;
    QTimer* m_solverTimer = nullptr;
};

} // namespace nstl::cfd
