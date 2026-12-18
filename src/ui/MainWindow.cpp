#include "MainWindow.h"
#include "ui_MainWindow.h"
#include "HelpTexts.h"
#include "IconFactory.h"
#include "Theme.h"
#include "UiKit.h"
#include "core/DemoData.h"
#include "core/RecommendedSettings.h"
#include "core/ProjectSerializer.h"
#include "core/SolverAdapter.h"
#include "NewProjectDialog.h"
#include "SettingsDialog.h"
#include "viewport/ColorMaps.h"
#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include <QLabel>
#include <QPainter>
#include <QProgressBar>
#include <QScrollBar>
#include <QSettings>
#include <QTextStream>
#include <QToolBar>
#include <QToolButton>
#include <algorithm>

namespace nstl::cfd {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), m_solverTimer(new QTimer(this)) {
    const QSettings settings;
    m_darkMode = settings.value("ui/darkMode", false).toBool();
    m_showAxes = settings.value("ui/showAxes", true).toBool();
    m_propertiesOnRight = settings.value("ui/propertiesOnRight", true).toBool();
    Theme::apply(m_darkMode); // before any widget exists, so all size hints use the final style
    ui->setupUi(this);

    for (auto* panel : {ui->simulationPanel, ui->propertiesPanel, ui->outputPanel, ui->centerViewportHost}) {
        panel->setAttribute(Qt::WA_StyledBackground, true);
    }
    ui->centerLayout->setContentsMargins(1, 1, 1, 1);
    ui->propertiesScrollArea->viewport()->setAutoFillBackground(false);
    ui->workflowTree->viewport()->setAutoFillBackground(false);
    ui->messagesList->viewport()->setAutoFillBackground(false);
    ui->errorsList->viewport()->setAutoFillBackground(false);

    if (!ProjectSerializer::loadWorkspace(m_projects, m_activeProjectId) || m_projects.isEmpty()) {
        m_projects = DemoData::createDemoProjects();
        m_activeProjectId = m_projects.first().projectInfo.id;
    }

    m_viewport = new CfdViewportContainer(this);
    ui->centerLayout->addWidget(m_viewport);

    m_residualPlot = new ResidualPlotWidget(this);
    m_residualPlot->setMinimumWidth(460); // let the output dock shrink on small screens
    ui->residualsLayout->addWidget(m_residualPlot);

    setupMenusAndToolbar();
    setupWorkflowModules();
    setupStatusBar();
    arrangeDocks(m_propertiesOnRight);
    ui->btnModuleHelp->setIcon(IconFactory::icon("help"));
    connect(ui->btnModuleHelp, &QToolButton::toggled, ui->lblModuleHelp, &QWidget::setVisible);
    ui->btnRecommended->setIcon(IconFactory::icon("star"));
    connect(ui->btnRecommended, &QPushButton::clicked, this, &MainWindow::onUseRecommended);
    ui->messagesList->setIconSize(QSize(16, 16));
    ui->errorsList->setIconSize(QSize(16, 16));
    ui->bottomTabs->setTabIcon(0, IconFactory::icon("console"));
    ui->bottomTabs->setTabIcon(1, IconFactory::icon("plot"));
    ui->bottomTabs->setTabIcon(2, IconFactory::icon("progress"));
    ui->bottomTabs->setTabIcon(3, IconFactory::icon("message"));
    ui->bottomTabs->setTabIcon(4, IconFactory::icon("ok"));
    ui->editTreeFilter->addAction(IconFactory::icon("search"), QLineEdit::LeadingPosition);
    UiKit::hardenInputs(ui->simulationPanel);
    m_viewport->setShowAxes(m_showAxes);

    m_solverTimer->setInterval(120);
    connect(m_solverTimer, &QTimer::timeout, this, &MainWindow::onSolverTick);

    connect(ui->workflowTree, &SimulationTree::nodeSelected, this,
            [this](WorkflowModuleId module, const QString& kind, const QString& id) {
        if (kind == "patch") m_selectedPatchId = id;
        openModule(module);
        if (kind == "patch") m_bcPage->selectPatch(id);
        else if (kind == "material") m_matPage->selectMaterial(id.section('|', 0, 0));
        else if (kind == "benchmark") m_verPage->selectBenchmark(id);
    });
    auto toggleRegion = [this](const QString& rid) {
        mutateProject([&](CfdProject& p) {
            for (auto& r : p.mesh.regions) {
                if (r.id == rid) r.visible = !r.visible;
            }
        }, false);
    };
    connect(ui->workflowTree, &SimulationTree::regionVisibilityToggled, this, toggleRegion);
    connect(m_meshPage, &MeshModulePage::regionVisibilityToggled, this, toggleRegion);
    connect(ui->workflowTree, &SimulationTree::displayerToggled, this, [this](const QString& id, bool on) {
        mutateProject([&](CfdProject& p) {
            auto& r = p.resultsConfig;
            if (id == "contours") r.showScalarContours = on;
            else if (id == "vectors") r.showVectorPlot = on;
            else if (id == "streamlines") r.showStreamlines = on;
            else if (id == "edges") r.showMeshOverlay = on;
            else if (id == "slice") r.showSlicePlane = on;
            else if (id == "surface") r.showSurface = on;
            else if (id == "iso") r.showIsoSurface = on;
            else if (id == "probe") r.probeEnabled = on;
        }, false);
        m_viewport->setResultsScene(true);
    });
    connect(ui->editTreeFilter, &QLineEdit::textChanged, ui->workflowTree, &SimulationTree::setFilter);

    connect(ui->comboActiveProject, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx < 0 || idx >= m_projects.size()) return;
        activateProject(ui->comboActiveProject->itemData(idx).toString());
    });

    connect(ui->btnPropApply, &QPushButton::clicked, this, [this]() {
        m_projPage->flushPendingEdits();
        ProjectSerializer::saveWorkspace(m_projects, m_activeProjectId);
        appendLog("success", "Properties", "Saved project configuration.");
    });
    connect(ui->btnPropReset, &QPushButton::clicked, this, &MainWindow::onUndo);

    connect(m_viewport, &CfdViewportContainer::patchSelected, this, [this](const QString& pid) {
        m_selectedPatchId = pid;
        m_bcPage->selectPatch(pid);
        ui->workflowTree->selectPatch(pid);
        refreshAllUi();
    });

    connect(ui->errorsList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) {
        const auto module = static_cast<WorkflowModuleId>(it->data(Qt::UserRole).toInt());
        QTimer::singleShot(0, this, [this, module]() { openModule(module); });
    });

    m_liveResiduals = activeProject().demoResidualHistory;
    if (!activeProject().mesh.patches.isEmpty()) {
        m_selectedPatchId = activeProject().mesh.patches.first().id;
    }

    appendLog("info", "NSTL CFD", "Frontend prototype initialized (C++20 / Qt 6). All meshes, solver runs, and results use simulated demonstration data.");
    applyTheme(m_darkMode);
    openModule(WorkflowModuleId::Project);
    ui->workflowTree->topLevelItem(static_cast<int>(WorkflowModuleId::Mesh))->setExpanded(true);
}

MainWindow::~MainWindow() {
    delete ui;
}

void MainWindow::paintEvent(QPaintEvent*) {
    QPainter p(this);
    Theme::paintAmbientBackdrop(p, rect());
}

void MainWindow::setupMenusAndToolbar() {
    using IF = IconFactory;
    auto add = [this](QMenu* menu, const QString& icon, const QString& text, const QKeySequence& key, auto slot) {
        auto* a = menu->addAction(IF::icon(icon), text);
        a->setShortcut(key);
        connect(a, &QAction::triggered, this, slot);
        return a;
    };

    // --- File
    auto* actNew = add(ui->menuFile, "new", "New Project...", QKeySequence::New, &MainWindow::onNewProject);
    auto* actImp = add(ui->menuFile, "import", "Open / Import Project JSON...", QKeySequence::Open, &MainWindow::onImportJson);
    ui->menuFile->addSeparator();
    auto* actSave = add(ui->menuFile, "save", "Save Project", QKeySequence::Save, [this]() {
        m_projPage->flushPendingEdits();
        ProjectSerializer::saveWorkspace(m_projects, m_activeProjectId);
        appendLog("success", "Storage", "Saved workspace to " + ProjectSerializer::storageFilePath());
    });
    auto* actExp = add(ui->menuFile, "export", "Save As (Export JSON)...", QKeySequence::SaveAs, &MainWindow::onExportJson);

    // --- Edit
    m_actUndo = add(ui->menuEdit, "undo", "Undo", QKeySequence::Undo, &MainWindow::onUndo);
    m_actRedo = add(ui->menuEdit, "redo", "Redo", QKeySequence::Redo, &MainWindow::onRedo);
    ui->menuEdit->addSeparator();
    auto* actSet = add(ui->menuEdit, "settings", "Application Settings...", {}, [this]() {
        SettingsDialog dlg(m_darkMode, m_showAxes, this);
        connect(&dlg, &SettingsDialog::darkModeToggled, this, &MainWindow::applyTheme);
        connect(&dlg, &SettingsDialog::showAxesToggled, this, [this](bool on) {
            m_showAxes = on;
            QSettings().setValue("ui/showAxes", on);
            m_viewport->setShowAxes(on);
        });
        connect(&dlg, &SettingsDialog::restoreDemosRequested, this, [this]() {
            onStopSolver();
            m_projects = DemoData::createDemoProjects();
            m_activeProjectId.clear();
            activateProject(m_projects.first().projectInfo.id);
            appendLog("info", "Workspace", "Restored factory demonstration projects.");
        });
        dlg.exec();
    });

    // --- View
    QVector<QAction*> panelActions;
    auto addPanel = [&](QDockWidget* dock, const QString& text, const QString& icon) {
        auto* a = dock->toggleViewAction();
        a->setIcon(IF::icon(icon));
        panelActions << a;
        a->setText(text);
        ui->menuView->addAction(a);
    };
    addPanel(ui->dockSimulation, "Simulation Workflow Panel", "panel-left");
    addPanel(ui->dockProperties, "Properties Inspector", "panel-right");
    addPanel(ui->dockOutput, "Bottom Console && Plots", "panel-bottom");
    ui->menuView->addSeparator();
    auto* actRight = ui->menuView->addAction("Properties on Right Side");
    actRight->setCheckable(true);
    actRight->setChecked(m_propertiesOnRight);
    connect(actRight, &QAction::toggled, this, [this](bool on) {
        QSettings().setValue("ui/propertiesOnRight", on);
        arrangeDocks(on);
    });
    add(ui->menuView, "layout", "Reset Panel Layout", {}, [this]() { arrangeDocks(m_propertiesOnRight); });
    ui->menuView->addSeparator();
    m_actDark = ui->menuView->addAction(IF::icon("theme"), "Dark Mode");
    m_actDark->setCheckable(true);
    connect(m_actDark, &QAction::toggled, this, &MainWindow::applyTheme);

    // --- Simulation
    auto* actVal = add(ui->menuSimulation, "validate", "Validate Configuration", QKeySequence(Qt::Key_F7), &MainWindow::onValidate);
    m_actInit = add(ui->menuSimulation, "init", "Initialize Solution", QKeySequence(Qt::Key_F8), &MainWindow::onInitializeSolver);
    ui->menuSimulation->addSeparator();
    m_actRun = add(ui->menuSimulation, "run", "Run Simulated Solver", QKeySequence(Qt::Key_F5), &MainWindow::onRunSolver);
    m_actPause = add(ui->menuSimulation, "pause", "Pause", QKeySequence(Qt::Key_F6), &MainWindow::onPauseSolver);
    m_actResume = add(ui->menuSimulation, "resume", "Resume", QKeySequence(Qt::SHIFT | Qt::Key_F6), &MainWindow::onResumeSolver);
    m_actStop = add(ui->menuSimulation, "stop", "Stop Simulated Solver", QKeySequence(Qt::SHIFT | Qt::Key_F5), &MainWindow::onStopSolver);
    m_actRestart = add(ui->menuSimulation, "restart", "Restart (Sim)", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F5), &MainWindow::onRestartSolver);

    // --- Tools / Help
    add(ui->menuTools, "mesh", "Check Mesh Quality (Simulated)", {}, &MainWindow::onCheckMesh);
    connect(ui->menuTools->addAction(IF::icon("settings"), "Preferences..."), &QAction::triggered, actSet, &QAction::trigger);
    add(ui->menuHelp, "info", "About NSTL CFD", {}, [this]() {
        QMessageBox::information(this, "About NSTL CFD",
                                 "NSTL CFD Prototype (C++20 / Qt 6 / Qt Widgets)\n\n"
                                 "Unified interface for OpenFOAM (FVM), Elmer FEM (FEM), and OpenSBLI (FDM).\n"
                                 "Frontend prototype only: no backend solver or CGNS parser is executed.");
    });

    m_actFail = ui->menuTools->addAction(IF::icon("warning"), "Simulate Divergence on Next Run");
    m_actFail->setCheckable(true);
    m_actFail->setToolTip("Demonstrates how a failed run is reported");
    connect(m_actFail, &QAction::toggled, this, [this](bool on) { m_failNextRun = on; });

    // --- Main toolbar
    auto* tb = addToolBar("Main Toolbar");
    tb->setObjectName("mainToolbar");
    tb->setMovable(false);
    tb->setIconSize(QSize(20, 20));
    tb->setToolButtonStyle(Qt::ToolButtonIconOnly);
    auto tool = [tb](QAction* a, const QString& label = {}) {
        a->setToolTip(a->text().remove("...").replace("&&", "&") + (a->shortcut().isEmpty() ? QString() : "  (" + a->shortcut().toString(QKeySequence::NativeText) + ")"));
        if (!label.isEmpty()) a->setIconText(label);
        tb->addAction(a);
        auto* b = qobject_cast<QToolButton*>(tb->widgetForAction(a));
        if (!label.isEmpty()) b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        return b;
    };
    for (auto* a : {actNew, actImp, actSave, actExp}) tool(a);
    tb->addSeparator();
    tool(m_actUndo);
    tool(m_actRedo);
    tb->addSeparator();
    tool(actVal, "Validate");
    tool(m_actInit, "Initialize");

    auto* run = new QToolButton(tb);
    run->setObjectName("runButton");
    run->setIcon(IF::onAccent("run"));
    run->setText("Run (Sim)");
    run->setToolTip("Run Simulated Solver  (F5)");
    run->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    run->setFocusPolicy(Qt::NoFocus);
    connect(run, &QToolButton::clicked, m_actRun, &QAction::trigger);
    connect(m_actRun, &QAction::changed, run, [this, run]() { run->setEnabled(m_actRun->isEnabled()); });
    tb->addWidget(run);
    for (auto* a : {m_actPause, m_actResume, m_actStop, m_actRestart}) tool(a);

    auto* spacer = new QWidget(tb);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacer);
    m_engineLabel = new QLabel(tb);
    m_engineLabel->setProperty("role", "muted");
    tb->addWidget(m_engineLabel);
    tb->addSeparator();
    for (auto* a : panelActions) tool(a);
    tb->addSeparator();
    tool(m_actDark);
    tool(actSet);
}

void MainWindow::setupStatusBar() {
    m_statusProgress = new QProgressBar(this);
    m_statusProgress->setFixedSize(150, 14);
    m_statusProgress->setTextVisible(false);
    m_statusProgress->hide();
    m_solverChip = new QLabel(this);
    statusBar()->addPermanentWidget(m_statusProgress);
    statusBar()->addPermanentWidget(m_solverChip);
}

void MainWindow::arrangeDocks(bool propertiesOnRight) {
    m_propertiesOnRight = propertiesOnRight;
    const QSize windowSize = size(); // re-docking must not grow the window
    setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
    for (auto* d : {ui->dockSimulation, ui->dockProperties, ui->dockOutput}) {
        d->setFloating(false);
        d->show();
    }
    addDockWidget(Qt::LeftDockWidgetArea, ui->dockSimulation);
    addDockWidget(Qt::BottomDockWidgetArea, ui->dockOutput);
    if (propertiesOnRight) {
        addDockWidget(Qt::RightDockWidgetArea, ui->dockProperties);
    } else {
        splitDockWidget(ui->dockSimulation, ui->dockProperties, Qt::Vertical);
    }
    // Sizes can only be applied once the window has been laid out.
    QTimer::singleShot(0, this, [this, propertiesOnRight, windowSize]() {
        if (!isMaximized() && !isFullScreen()) resize(windowSize);
        if (propertiesOnRight) {
            resizeDocks({ui->dockSimulation, ui->dockProperties}, {285, 375}, Qt::Horizontal);
        } else {
            resizeDocks({ui->dockSimulation}, {370}, Qt::Horizontal);
            resizeDocks({ui->dockSimulation, ui->dockProperties}, {height() * 42 / 100, height() * 48 / 100}, Qt::Vertical);
        }
        resizeDocks({ui->dockOutput}, {235}, Qt::Vertical);
    });
}

void MainWindow::showStackPage(int index) {
    // Only the visible page may define the scroll height; a stacked widget would
    // otherwise always be as tall as its tallest page.
    for (int i = 0; i < m_pages.size(); ++i) {
        m_pages[i]->setSizePolicy(QSizePolicy::Preferred, i == index ? QSizePolicy::Preferred : QSizePolicy::Ignored);
    }
    ui->moduleStack->setCurrentIndex(index);
}

void MainWindow::openModule(WorkflowModuleId module) {
    const bool changed = module != m_activeModule;
    m_activeModule = module;
    ui->lblModuleHelp->setText(HelpTexts::module(module));
    ui->btnRecommended->setVisible(RecommendedSettings::availableFor(module));
    showStackPage(static_cast<int>(module));
    ui->workflowTree->selectModule(module);
    if (changed) {
        ui->propertiesScrollArea->verticalScrollBar()->setValue(0);
        m_viewport->setResultsScene(module == WorkflowModuleId::Results);
    }
    refreshAllUi();
}

void MainWindow::activateProject(const QString& id) {
    if (id == m_activeProjectId) return;
    if (!m_activeProjectId.isEmpty()) m_projPage->flushPendingEdits();
    onStopSolver();
    m_activeProjectId = id;
    // Undo snapshots belong to one project and must not leak into another.
    m_undoStack.clear();
    m_redoStack.clear();
    m_solverStatus = SolverRunStatus::Idle;
    m_currentIter = 0;
    m_elapsedSec = 0.0;
    m_liveResiduals = activeProject().demoResidualHistory;
    m_selectedPatchId = activeProject().mesh.patches.isEmpty() ? QString() : activeProject().mesh.patches.first().id;
    ProjectSerializer::saveWorkspace(m_projects, m_activeProjectId);
    refreshAllUi();
}

void MainWindow::setupWorkflowModules() {
    m_projPage = new ProjectModulePage(this);
    m_meshPage = new MeshModulePage(this);
    m_physPage = new PhysicsModulePage(this);
    m_matPage = new MaterialsModulePage(this);
    m_bcPage = new BoundaryConditionsModulePage(this);
    m_icPage = new InitialConditionsModulePage(this);
    m_numPage = new NumericalSettingsModulePage(this);
    m_solverPage = new SolverModulePage(this);
    m_resPage = new ResultsModulePage(this);
    m_verPage = new VerificationModulePage(this);

    m_pages = {m_projPage, m_meshPage, m_physPage, m_matPage, m_bcPage,
               m_icPage, m_numPage, m_solverPage, m_resPage, m_verPage};
    for (auto* p : m_pages) {
        HelpTexts::attachTooltips(p);
        ui->moduleStack->addWidget(p);
        connect(p, &ModulePageBase::logMessage, this, &MainWindow::appendLog);
    }

    connect(m_projPage, &ProjectModulePage::newProjectRequested, this, &MainWindow::onNewProject);
    connect(m_projPage, &ProjectModulePage::exportJsonRequested, this, &MainWindow::onExportJson);
    connect(m_projPage, &ProjectModulePage::importJsonRequested, this, &MainWindow::onImportJson);
    connect(m_projPage, &ProjectModulePage::openProjectRequested, this, [this](const QString& id) {
        activateProject(id);
    });
    connect(m_projPage, &ProjectModulePage::duplicateProjectRequested, this, [this](const QString& id) {
        for (const auto& p : m_projects) {
            if (p.projectInfo.id == id) {
                CfdProject copy = p;
                copy.projectInfo.id = QString("proj-%1").arg(QDateTime::currentMSecsSinceEpoch());
                copy.projectInfo.name += " (Copy)";
                copy.projectInfo.isDemo = false;
                m_projPage->flushPendingEdits();
                m_projects.push_back(copy);
                activateProject(copy.projectInfo.id);
                break;
            }
        }
    });
    connect(m_projPage, &ProjectModulePage::renameProjectRequested, this, [this](const QString& id, const QString& name) {
        for (auto& p : m_projects) {
            if (p.projectInfo.id == id) p.projectInfo.name = name;
        }
        ProjectSerializer::saveWorkspace(m_projects, m_activeProjectId);
        refreshAllUi();
    });
    connect(m_projPage, &ProjectModulePage::deleteProjectRequested, this, [this](const QString& id) {
        if (m_projects.size() <= 1) return;
        if (m_activeProjectId == id) {
            onStopSolver();
            for (const auto& p : m_projects) {
                if (p.projectInfo.id != id) { activateProject(p.projectInfo.id); break; }
            }
        }
        m_projects.erase(std::remove_if(m_projects.begin(), m_projects.end(),
                                        [&](const CfdProject& p) { return p.projectInfo.id == id; }),
                         m_projects.end());
        ProjectSerializer::saveWorkspace(m_projects, m_activeProjectId);
        refreshAllUi();
    });
    connect(m_projPage, &ProjectModulePage::projectInfoEdited, this, [this](const ProjectInfo& info) {
        mutateProject([&](CfdProject& p) {
            p.projectInfo.name = info.name;
            p.projectInfo.description = info.description;
            p.projectInfo.numericalMethod = info.numericalMethod;
            p.projectInfo.solverEngine = info.solverEngine;
            p.projectInfo.simulationCategory = info.simulationCategory;
            p.projectInfo.unitSystem = info.unitSystem;
        });
    });

    connect(m_meshPage, &MeshModulePage::meshReplaced, this, [this](const MeshInfo& m) {
        mutateProject([&](CfdProject& p) {
            p.mesh = m;
            p.boundaryConditions.clear();
            for (const auto& pt : m.patches) p.boundaryConditions[pt.id] = RecommendedSettings::boundaryFor(pt);
            p.initialConditions.regions.clear();
        });
        if (!m.patches.isEmpty()) m_selectedPatchId = m.patches.first().id;
        m_viewport->setResultsScene(false);
        refreshAllUi();
        appendLog("success", "Mesh", QString("Loaded %1 with default boundary conditions on %2 patches.").arg(m.fileName).arg(m.patches.size()));
    });
    connect(m_meshPage, &MeshModulePage::patchSelected, this, [this](const QString& pid) {
        m_selectedPatchId = pid;
        m_bcPage->selectPatch(pid);
        ui->workflowTree->selectPatch(pid);
        refreshAllUi();
    });
    connect(m_meshPage, &MeshModulePage::checkMeshRequested, this, &MainWindow::onCheckMesh);

    connect(m_physPage, &PhysicsModulePage::physicsEdited, this, [this](const PhysicsConfig& ph) {
        QStringList notes;
        mutateProject([&](CfdProject& p) {
            p.physics = ph;
            notes = RecommendedSettings::syncToPhysics(p);
        });
        if (!notes.isEmpty()) appendLog("info", "Physics", "Adjusted to match the physics: " + notes.join(", ") + ".");
    });
    connect(m_matPage, &MaterialsModulePage::materialUpserted, this, [this](const MaterialProperties& m) {
        mutateProject([&](CfdProject& p) {
            bool found = false;
            for (auto& ex : p.materials) {
                if (ex.id == m.id) { ex = m; found = true; break; }
            }
            if (!found) p.materials.push_back(m);
        });
    });
    connect(m_matPage, &MaterialsModulePage::regionMaterialAssigned, this, [this](const QString& rid, const QString& mid) {
        mutateProject([&](CfdProject& p) {
            for (auto& r : p.mesh.regions) {
                if (r.id == rid) r.materialId = mid;
            }
        });
    });
    connect(m_bcPage, &BoundaryConditionsModulePage::patchSelected, this, [this](const QString& pid) {
        m_selectedPatchId = pid;
        ui->workflowTree->selectPatch(pid);
        refreshAllUi();
    });
    connect(m_bcPage, &BoundaryConditionsModulePage::bcUpdated, this, [this](const QString& pid, const BoundaryConditionEntry& bc) {
        mutateProject([&](CfdProject& p) { p.boundaryConditions[pid] = bc; });
    });
    connect(m_icPage, &InitialConditionsModulePage::icUpdated, this, [this](const InitialConditionsConfig& ic) {
        mutateProject([&](CfdProject& p) { p.initialConditions = ic; });
    });
    connect(m_icPage, &InitialConditionsModulePage::icResetRequested, this, [this]() {
        mutateProject([](CfdProject& p) { p.initialConditions = InitialConditionsConfig{}; });
    });
    connect(m_numPage, &NumericalSettingsModulePage::numericalUpdated, this, [this](const NumericalSettingsConfig& n) {
        mutateProject([&](CfdProject& p) { p.numericalSettings = n; });
    });
    connect(m_solverPage, &SolverModulePage::solverConfigUpdated, this, [this](const SolverConfig& sc) {
        mutateProject([&](CfdProject& p) { p.solverConfig = sc; });
    });
    connect(m_solverPage, &SolverModulePage::validateRequested, this, &MainWindow::onValidate);
    connect(m_solverPage, &SolverModulePage::initializeRequested, this, &MainWindow::onInitializeSolver);
    connect(m_solverPage, &SolverModulePage::runRequested, this, &MainWindow::onRunSolver);
    connect(m_solverPage, &SolverModulePage::pauseRequested, this, &MainWindow::onPauseSolver);
    connect(m_solverPage, &SolverModulePage::resumeRequested, this, &MainWindow::onResumeSolver);
    connect(m_solverPage, &SolverModulePage::stopRequested, this, &MainWindow::onStopSolver);
    connect(m_solverPage, &SolverModulePage::restartRequested, this, &MainWindow::onRestartSolver);

    connect(m_resPage, &ResultsModulePage::resultsUpdated, this, [this](const ResultsConfig& rc) {
        mutateProject([&](CfdProject& p) { p.resultsConfig = rc; }, false);
    });
    connect(m_resPage, &ResultsModulePage::exportPlotRequested, this, [this]() {
        const QString f = m_residualPlot->exportPlotImage();
        if (!f.isEmpty()) appendLog("success", "Export", "Exported residual plot to " + f);
    });
    connect(m_resPage, &ResultsModulePage::screenshotRequested, this, [this]() {
        const QString f = m_viewport->saveScreenshot();
        if (!f.isEmpty()) appendLog("success", "Export", "Saved viewport screenshot to " + f);
    });
    connect(m_resPage, &ResultsModulePage::exportJsonRequested, this, &MainWindow::onExportJson);
    connect(m_verPage, &VerificationModulePage::toleranceEdited, this, [this](const QString& id, double tol) {
        mutateProject([&](CfdProject& p) {
            for (auto& b : p.benchmarks) if (b.id == id) b.acceptanceTolerancePercent = tol;
        });
    });
    connect(m_resPage, &ResultsModulePage::exportCsvRequested, this, [this]() {
        const QString file = QFileDialog::getSaveFileName(this, "Export Demo Results CSV", "demo_results.csv", "CSV (*.csv)");
        if (file.isEmpty()) return;
        QFile f(file);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QTextStream out(&f);
            const auto& o = activeProject().engineeringOutputs;
            out << "# NSTL CFD DEMONSTRATION OUTPUTS\nQuantity,Value\n";
            const auto& rc = activeProject().resultsConfig;
            const auto meta = metaForVariable(rc.selectedVariable);
            const auto st = DemoScene::fieldStats(activeProject().mesh.sampleGeometryType, rc.selectedVariable, rc.timeStepIndex);
            out << meta.label << " minimum [" << meta.unit << "]," << st.min << "\n";
            out << meta.label << " maximum [" << meta.unit << "]," << st.max << "\n";
            out << meta.label << " average [" << meta.unit << "]," << st.avg << "\n";
            out << "Force X [N]," << o.forceX << "\nForce Y [N]," << o.forceY << "\nMoment Z [N.m]," << o.momentZ << "\n";
            out << "Mass Flow Rate [kg/s]," << o.massFlowRate << "\n";
            out << "Pressure Drop [Pa]," << o.pressureDrop << "\n";
            out << "Lift Coefficient," << o.liftCoefficient << "\n";
            out << "Drag Coefficient," << o.dragCoefficient << "\n";
            out << "Heat Transfer Rate [W]," << o.heatTransferRate << "\n";
            appendLog("success", "Export", "Exported demo results CSV to " + file);
        } else {
            appendLog("error", "Export", "Could not write " + file);
        }
    });
}

void MainWindow::applyTheme(bool dark) {
    m_darkMode = dark;
    QSettings().setValue("ui/darkMode", dark);
    m_actDark->setChecked(dark); // keeps menu, toolbar and settings dialog in step
    Theme::apply(dark);
    update();
    refreshAllUi();
}

CfdProject& MainWindow::activeProject() {
    for (auto& p : m_projects) {
        if (p.projectInfo.id == m_activeProjectId) return p;
    }
    return m_projects.first();
}

const CfdProject& MainWindow::activeProject() const {
    for (const auto& p : m_projects) {
        if (p.projectInfo.id == m_activeProjectId) return p;
    }
    return m_projects.first();
}

void MainWindow::mutateProject(const std::function<void(CfdProject&)>& mutator, bool recordUndo) {
    if (recordUndo) {
        if (m_undoStack.size() >= 25) m_undoStack.removeFirst();
        m_undoStack.push_back(activeProject());
        m_redoStack.clear();
    }
    mutator(activeProject());
    activeProject().projectInfo.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    ProjectSerializer::saveWorkspace(m_projects, m_activeProjectId);
    refreshAllUi();
}

void MainWindow::refreshAllUi() {
    const auto& proj = activeProject();
    const auto val = ProjectValidator::validate(proj, m_solverStatus);

    // Simulation tree & readiness
    ui->workflowTree->refresh(proj, val);
    ui->readinessBar->setMaximum(val.totalRequiredCount);
    ui->readinessBar->setValue(val.completedCount);
    UiKit::setStyleProperty(ui->readinessBar, "state", val.completedCount == val.totalRequiredCount ? "ready" : "blocked");
    ui->lblReadiness->setText(QString("%1/%2 ready").arg(val.completedCount).arg(val.totalRequiredCount) +
                              (val.issues.isEmpty() ? QString() : QString(", %1 issue%2").arg(val.issues.size()).arg(val.issues.size() == 1 ? "" : "s")));

    // Properties header
    ui->lblModuleIcon->setPixmap(IconFactory::icon(SimulationTree::moduleIcon(m_activeModule)).pixmap(QSize(20, 20), devicePixelRatioF()));
    ui->lblModuleTitle->setText(ProjectValidator::moduleTitle(m_activeModule));
    const auto st = val.moduleStatuses.value(m_activeModule);
    const QMap<ModuleStatus, QPair<QString, QString>> chips = {
        {ModuleStatus::Completed, {"Ready", "ok"}},   {ModuleStatus::InProgress, {"Running", "busy"}},
        {ModuleStatus::Warning, {"Warning", "warn"}}, {ModuleStatus::Error, {"Error", "error"}},
        {ModuleStatus::NotConfigured, {"Not set", "idle"}}};
    UiKit::setStyleProperty(ui->lblModuleStatus, "chip", chips[st].second); // style first: a label caches its size with the text
    ui->lblModuleStatus->setText(chips[st].first);

    // Active project combo
    ui->comboActiveProject->blockSignals(true);
    ui->comboActiveProject->clear();
    for (const auto& p : m_projects) {
        ui->comboActiveProject->addItem(p.projectInfo.name, p.projectInfo.id);
    }
    ui->comboActiveProject->setCurrentIndex(ui->comboActiveProject->findData(m_activeProjectId));
    ui->comboActiveProject->blockSignals(false);

    // Module pages
    for (auto* page : m_pages) page->loadFromProject(proj);
    m_projPage->setSavedProjects(m_projects, m_activeProjectId);

    // Viewport & Residuals
    m_viewport->updateState(proj, m_selectedPatchId);
    m_residualPlot->setResiduals(m_liveResiduals, proj.solverConfig.convergenceCriteria);

    // Errors & Warnings list
    ui->errorsList->clear();
    int errors = 0;
    for (const auto& issue : val.issues) {
        auto* it = new QListWidgetItem(
            IconFactory::icon(issue.isError ? "error" : "warning"),
            QString("%1: %2").arg(ProjectValidator::moduleTitle(issue.module), issue.message),
            ui->errorsList);
        it->setData(Qt::UserRole, static_cast<int>(issue.module));
        it->setToolTip(issue.isError ? "Error: blocks the solver run" : "Warning");
        errors += issue.isError ? 1 : 0;
    }
    ui->bottomTabs->setTabText(4, val.issues.isEmpty() ? QString("Errors && Warnings")
                                                       : QString("Errors && Warnings (%1)").arg(val.issues.size()));
    ui->bottomTabs->setTabIcon(4, IconFactory::icon(errors ? "error" : (val.issues.isEmpty() ? "ok" : "warning")));

    m_actUndo->setEnabled(!m_undoStack.isEmpty());
    m_actRedo->setEnabled(!m_redoStack.isEmpty());
    ui->btnPropReset->setEnabled(!m_undoStack.isEmpty());
    m_engineLabel->setText(QString("%1 · %2  ").arg(engineToString(proj.projectInfo.solverEngine), methodToString(proj.projectInfo.numericalMethod)));
    updateSolverUi(val.canRunSolver);

    statusBar()->showMessage(
        QString("%1  |  %2 (%3)  |  Readiness: %4/%5")
            .arg(proj.projectInfo.name,
                 methodToString(proj.projectInfo.numericalMethod),
                 engineToString(proj.projectInfo.solverEngine))
            .arg(val.completedCount).arg(val.totalRequiredCount));
}

void MainWindow::updateSolverUi(bool canRun) {
    const bool running = m_solverStatus == SolverRunStatus::Running;
    const bool paused = m_solverStatus == SolverRunStatus::Paused;
    m_solverPage->setRuntimeState(m_solverStatus, canRun);
    m_actInit->setEnabled(!running && !paused);
    m_actRun->setEnabled(canRun && !running);
    m_actRestart->setEnabled(canRun);
    const QString why = canRun ? "Run Simulated Solver  (F5)" : "Run is blocked: fix the errors listed under Errors & Warnings";
    if (auto* run = findChild<QToolButton*>("runButton")) run->setToolTip(why);
    m_actPause->setEnabled(running);
    m_actResume->setEnabled(paused);
    m_actStop->setEnabled(running || paused);

    QString name = "IDLE", chip = "idle";
    switch (m_solverStatus) {
        case SolverRunStatus::Running: name = "RUNNING"; chip = "busy"; break;
        case SolverRunStatus::Paused: name = "PAUSED"; chip = "warn"; break;
        case SolverRunStatus::Completed: name = "COMPLETED"; chip = "ok"; break;
        case SolverRunStatus::Stopped: name = "STOPPED"; chip = "warn"; break;
        case SolverRunStatus::Failed: name = "FAILED"; chip = "error"; break;
        default: break;
    }
    const bool failed = m_solverStatus == SolverRunStatus::Failed;
    UiKit::setStyleProperty(ui->solverProgressBar, "state", failed ? "failed" : "");
    ui->lblSolverStatus->setText(QString("Status: %1 (Simulated — No backend solver executed)").arg(name));

    const int maxIter = activeProject().solverConfig.maxIterations;
    const bool done = m_solverStatus == SolverRunStatus::Completed;
    const int pct = done ? 100 : std::min(100, (m_currentIter * 100) / std::max(1, maxIter));
    ui->solverProgressBar->setValue(pct);
    ui->lblSolverMetrics->setText(QString("Iteration: %1 / %2   |   Elapsed (Sim): %3 s")
                                      .arg(m_currentIter).arg(maxIter).arg(m_elapsedSec, 0, 'f', 2));
    m_statusProgress->setVisible(running || paused);
    m_statusProgress->setValue(pct);
    UiKit::setStyleProperty(m_solverChip, "chip", chip);
    m_solverChip->setText(running || paused ? QString("Simulated solver: iteration %1 / %2").arg(m_currentIter).arg(maxIter)
                                            : "Simulated solver: " + name.toLower());
}

void MainWindow::appendLog(const QString& level, const QString& source, const QString& message) {
    const QString time = QDateTime::currentDateTime().toString("hh:mm:ss");
    const QMap<QString, QPair<QString, QString>> look = { // mid-tones readable on both console backgrounds
        {"info", {"#3b8ea5", "info"}}, {"success", {"#2f9a62", "ok"}},
        {"warning", {"#c07a10", "warning"}}, {"error", {"#d9534b", "error"}}};
    const auto l = look.value(level, look["info"]);
    ui->consoleOutput->appendHtml(
        QString("<span style='color:#7d8f99'>%1</span> <span style='color:%2;font-weight:600'>%3</span> <b>%4</b>&nbsp; %5")
            .arg(time, l.first, level.toUpper().leftJustified(7, ' ').replace(' ', "&nbsp;"), source.toHtmlEscaped(), message.toHtmlEscaped()));
    ui->messagesList->addItem(new QListWidgetItem(IconFactory::icon(l.second), QString("%1   %2: %3").arg(time, source, message)));
    ui->messagesList->scrollToBottom();
}

void MainWindow::onUseRecommended() {
    const auto module = m_activeModule;
    mutateProject([&](CfdProject& p) { RecommendedSettings::apply(p, module); }, true);
    appendLog("success", ProjectValidator::moduleTitle(module), "Applied recommended starting values. Use Undo to go back.");
}

void MainWindow::onCheckMesh() {
    if (!activeProject().mesh.loaded) {
        appendLog("warning", "Check Mesh", "No mesh loaded.");
        return;
    }
    mutateProject([](CfdProject& p) {
        p.mesh.quality.checkedAt = QDateTime::currentDateTime().toString("hh:mm:ss");
        p.mesh.quality.status = (p.projectInfo.numericalMethod == NumericalMethod::FDM && p.mesh.gridStructure != "Structured")
                                    ? "warning"
                                    : "passed";
    }, false);
    const bool ok = activeProject().mesh.quality.status == "passed";
    appendLog(ok ? "success" : "warning", "Check Mesh",
              ok ? "[SIMULATED] Mesh quality check passed (demonstration metrics)."
                 : "[SIMULATED] Mesh quality check completed: FDM needs a structured grid.");
}

void MainWindow::onNewProject() {
    NewProjectDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        onStopSolver();
        CfdProject np = DemoData::createBlankProject(
            dlg.projectName(), dlg.description(), dlg.numericalMethod(),
            dlg.simulationCategory(), dlg.unitSystem());
        m_projPage->flushPendingEdits();
        m_projects.push_back(np);
        activateProject(np.projectInfo.id);
        appendLog("success", "Project", QString("Created project \"%1\" (%2).")
                                             .arg(np.projectInfo.name, engineToString(np.projectInfo.solverEngine)));
        openModule(WorkflowModuleId::Mesh);
    }
}

void MainWindow::onExportJson() {
    m_projPage->flushPendingEdits();
    const QString file = QFileDialog::getSaveFileName(this, "Export Project JSON",
                                                      activeProject().projectInfo.name + ".nstl-cfd.json",
                                                      "NSTL CFD JSON (*.json)");
    if (file.isEmpty()) return;
    QFile f(file);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(ProjectSerializer::toJson(activeProject()));
        appendLog("success", "Export", "Exported project JSON to " + file);
    }
}

void MainWindow::onImportJson() {
    const QString file = QFileDialog::getOpenFileName(this, "Import Project JSON", "", "JSON Files (*.json)");
    if (file.isEmpty()) return;
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return;
    CfdProject imp;
    QString err;
    if (!ProjectSerializer::fromJson(f.readAll(), imp, &err)) {
        QMessageBox::warning(this, "Import Failed", err);
        return;
    }
    imp.projectInfo.id = QString("proj-imp-%1").arg(QDateTime::currentMSecsSinceEpoch());
    imp.projectInfo.name += " (Imported)";
    m_projPage->flushPendingEdits();
    m_projects.push_back(imp);
    activateProject(imp.projectInfo.id);
    appendLog("success", "Import", "Imported project from " + file);
}

void MainWindow::onUndo() {
    m_projPage->flushPendingEdits();
    if (m_undoStack.isEmpty()) return;
    m_redoStack.push_back(activeProject());
    activeProject() = m_undoStack.takeLast();
    ProjectSerializer::saveWorkspace(m_projects, m_activeProjectId);
    refreshAllUi();
}

void MainWindow::onRedo() {
    if (m_redoStack.isEmpty()) return;
    m_undoStack.push_back(activeProject());
    activeProject() = m_redoStack.takeLast();
    ProjectSerializer::saveWorkspace(m_projects, m_activeProjectId);
    refreshAllUi();
}

void MainWindow::onValidate() {
    const auto val = ProjectValidator::validate(activeProject(), m_solverStatus);
    if (val.issues.isEmpty()) {
        appendLog("success", "Validator", "Configuration valid and ready for simulated execution.");
    } else {
        appendLog("warning", "Validator", QString("Found %1 issue(s). See Errors & Warnings tab.").arg(val.issues.size()));
        ui->bottomTabs->setCurrentWidget(ui->tabErrors);
    }
}

void MainWindow::onInitializeSolver() {
    auto adapter = createSolverAdapter(activeProject().projectInfo.solverEngine);
    const auto prep = adapter->prepareInputConfiguration(activeProject());
    m_solverStatus = SolverRunStatus::Idle;
    m_liveResiduals.clear();
    m_currentIter = 0;
    m_elapsedSec = 0.0;
    appendLog("info", engineToString(activeProject().projectInfo.solverEngine), "[SIMULATED] " + prep.summary +
              " (" + QStringList(prep.generatedFiles.keys()).join(", ") + ")");
    refreshAllUi();
}

void MainWindow::onRunSolver() {
    const auto val = ProjectValidator::validate(activeProject(), m_solverStatus);
    if (!val.canRunSolver) {
        onValidate();
        return;
    }
    auto adapter = createSolverAdapter(activeProject().projectInfo.solverEngine);
    appendLog("info", engineToString(activeProject().projectInfo.solverEngine), adapter->startSimulation(activeProject()));
    m_liveResiduals.clear();
    m_currentIter = 0;
    m_elapsedSec = 0.0;
    m_solverStatus = SolverRunStatus::Running;
    ui->bottomTabs->setCurrentWidget(ui->tabResiduals);
    m_solverTimer->start();
    refreshAllUi();
}

void MainWindow::onPauseSolver() {
    if (m_solverStatus != SolverRunStatus::Running) return;
    m_solverTimer->stop();
    m_solverStatus = SolverRunStatus::Paused;
    appendLog("warning", "Solver", createSolverAdapter(activeProject().projectInfo.solverEngine)->pauseSimulation());
    refreshAllUi();
}

void MainWindow::onResumeSolver() {
    if (m_solverStatus != SolverRunStatus::Paused) return;
    m_solverStatus = SolverRunStatus::Running;
    m_solverTimer->start();
    appendLog("info", "Solver", createSolverAdapter(activeProject().projectInfo.solverEngine)->resumeSimulation());
    refreshAllUi();
}

void MainWindow::onStopSolver() {
    if (m_solverTimer->isActive()) m_solverTimer->stop();
    if (m_solverStatus == SolverRunStatus::Running || m_solverStatus == SolverRunStatus::Paused) {
        m_solverStatus = SolverRunStatus::Stopped;
        appendLog("warning", "Solver", createSolverAdapter(activeProject().projectInfo.solverEngine)->stopSimulation());
        refreshAllUi();
    }
}

void MainWindow::onRestartSolver() {
    onStopSolver();
    onRunSolver();
}

void MainWindow::onSolverTick() {
    if (m_solverStatus != SolverRunStatus::Running) return;
    const auto& proj = activeProject();
    auto adapter = createSolverAdapter(proj.projectInfo.solverEngine);
    m_currentIter++;
    m_elapsedSec += 0.12;
    const ResidualPoint* prev = m_liveResiduals.isEmpty() ? nullptr : &m_liveResiduals.last();
    ResidualPoint pt = adapter->retrieveResiduals(proj, m_currentIter, prev);
    if (m_failNextRun && prev && m_currentIter > 12) {
        // Demonstration of a diverging run: residuals grow until the limit is hit
        for (auto [now, before] : {std::pair{&pt.continuity, prev->continuity}, std::pair{&pt.velocityX, prev->velocityX},
                                   std::pair{&pt.velocityY, prev->velocityY}, std::pair{&pt.velocityZ, prev->velocityZ},
                                   std::pair{&pt.pressure, prev->pressure}}) {
            *now = before * 1.35;
        }
    }
    m_liveResiduals.push_back(pt);
    if (m_failNextRun && pt.continuity > 1.0) {
        m_solverTimer->stop();
        m_solverStatus = SolverRunStatus::Failed;
        m_actFail->setChecked(false);
        appendLog("error", engineToString(proj.projectInfo.solverEngine),
                  QString("[SIMULATED] Run failed at iteration %1: residuals diverged (demonstration). "
                          "Typical remedies: lower under-relaxation, smaller time step, better mesh.").arg(m_currentIter));
        refreshAllUi();
        return;
    }
    if (m_currentIter % std::max(1, proj.solverConfig.outputWriteInterval) == 0) {
        appendLog("info", engineToString(proj.projectInfo.solverEngine),
                  QString("[SIMULATED] Iteration %1: continuity %2, Ux %3, p %4. Output written (mock).")
                      .arg(m_currentIter).arg(pt.continuity, 0, 'e', 2).arg(pt.velocityX, 0, 'e', 2).arg(pt.pressure, 0, 'e', 2));
    }

    const int maxIter = proj.solverConfig.maxIterations;

    const bool converged = (m_currentIter >= 15 &&
                            pt.continuity <= proj.solverConfig.convergenceCriteria &&
                            pt.velocityX <= proj.solverConfig.convergenceCriteria);
    if (m_currentIter >= maxIter || converged) {
        m_solverTimer->stop();
        m_solverStatus = SolverRunStatus::Completed;
        activeProject().demoResidualHistory = m_liveResiduals;
        activeProject().engineeringOutputs = adapter->retrieveResults(activeProject());
        ProjectSerializer::saveWorkspace(m_projects, m_activeProjectId);
        appendLog("success", engineToString(proj.projectInfo.solverEngine),
                  QString("[SIMULATED] Completed at iteration %1 (Continuity=%2).")
                      .arg(m_currentIter).arg(pt.continuity, 0, 'e', 2));
        refreshAllUi();
    } else {
        m_residualPlot->setResiduals(m_liveResiduals, proj.solverConfig.convergenceCriteria);
        updateSolverUi(true);
    }
}

} // namespace nstl::cfd
