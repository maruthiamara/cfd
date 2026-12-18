#include "WorkflowModules.h"
#include "IconFactory.h"
#include "Theme.h"
#include "core/CapabilityRegistry.h"
#include "core/Validation.h"
#include "core/DemoData.h"
#include "viewport/DemoScene.h"
#include "viewport/ColorMaps.h"
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QDateTime>
#include <QLocale>
#include <QMessageBox>
#include <QMimeData>
#include <QVBoxLayout>
#include <cmath>

namespace nstl::cfd {

namespace {
QVBoxLayout* pageLayout(QWidget* page) {
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->setSpacing(10);
    return lay;
}

// Builds "section + body layout" and adds it to the page.
CollapsibleSection* addSection(QVBoxLayout* lay, const QString& title, QWidget* parent) {
    auto* s = new CollapsibleSection(title, parent);
    lay->addWidget(s);
    return s;
}

// Optional settings: present but folded away until needed.
CollapsibleSection* addAdvanced(QVBoxLayout* lay, QWidget* parent, const QString& title = "Advanced Settings") {
    auto* s = addSection(lay, title, parent);
    s->setExpanded(false);
    return s;
}

QComboBox* combo(const QStringList& items, QWidget* parent) {
    auto* c = new QComboBox(parent);
    c->addItems(items);
    return c;
}

QComboBox* keyedCombo(const QVector<QPair<QString, QString>>& items, QWidget* parent) {
    auto* c = new QComboBox(parent);
    for (const auto& i : items) c->addItem(i.second, i.first);
    return c;
}

QSpinBox* intSpin(int lo, int hi, QWidget* parent) {
    auto* s = new QSpinBox(parent);
    s->setRange(lo, hi);
    return s;
}

QPushButton* iconButton(const QString& icon, const QString& text, QWidget* parent) {
    auto* b = new QPushButton(IconFactory::icon(icon), text, parent);
    b->setIconSize(QSize(16, 16));
    return b;
}

// Emitting from inside an item view's own click handler would rebuild the view
// while it is still processing the event; run the slot right after instead.
template <typename F>
void defer(QObject* ctx, F fn) { QTimer::singleShot(0, ctx, fn); }
} // namespace

// ============================================================================
// 1. Project Module
// ============================================================================
ProjectModulePage::ProjectModulePage(QWidget* parent) : ModulePageBase(parent) {
    auto* lay = pageLayout(this);

    auto* info = addSection(lay, "Simulation Setup", this);
    auto* form = UiKit::form(info->body());
    m_name = new QLineEdit(this);
    m_desc = new QPlainTextEdit(this);
    m_desc->setFixedHeight(64);
    m_desc->setTabChangesFocus(true);
    m_method = new QComboBox(this);
    m_method->addItem("FVM — Finite Volume Method", static_cast<int>(NumericalMethod::FVM));
    m_method->addItem("FEM — Finite Element Method", static_cast<int>(NumericalMethod::FEM));
    m_method->addItem("FDM — Finite Difference Method", static_cast<int>(NumericalMethod::FDM));
    m_engine = new QLineEdit(this);
    m_engine->setReadOnly(true);
    m_engine->setToolTip("Selected automatically from the numerical method");
    m_category = new QComboBox(this);
    m_category->addItems({"Internal Flow", "External Aerodynamics",
                          "Thermal & Conjugate Heat Transfer", "Multiphase Flow",
                          "Compressible / High-Speed Flow"});
    m_units = new QComboBox(this);
    m_units->addItems({"SI (m, kg, s, K)", "SI-mm (mm, kg, s, K)"});

    form->addRow("Project Name", m_name);
    form->addRow("Description", m_desc);
    form->addRow("Numerical Method", m_method);
    form->addRow("Solver Engine", m_engine);
    form->addRow("Simulation Type", m_category);
    form->addRow("Unit System", m_units);
    m_dates = new KeyValueGrid(this);
    m_dates->layout()->setContentsMargins(0, 0, 0, 0);
    form->addRow(m_dates);

    auto* saved = addSection(lay, "Saved Projects (Local Storage)", this);
    auto* sLay = new QVBoxLayout(saved->body());
    sLay->setContentsMargins(6, 0, 6, 0);
    m_savedList = new QListWidget(this);
    m_savedList->setFixedHeight(120);
    m_savedList->setIconSize(QSize(16, 16));
    m_savedList->setTextElideMode(Qt::ElideRight);
    m_savedList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_savedList->setToolTip("Double-click a project to open it");
    sLay->addWidget(m_savedList);

    auto* grid = new QGridLayout();
    grid->setSpacing(6);
    auto* btnNew = iconButton("new", "New", this);
    auto* btnDup = iconButton("copy", "Duplicate", this);
    auto* btnRen = iconButton("rename", "Rename", this);
    m_btnDelete = iconButton("delete", "Delete", this);
    grid->addWidget(btnNew, 0, 0);
    grid->addWidget(btnDup, 0, 1);
    grid->addWidget(btnRen, 1, 0);
    grid->addWidget(m_btnDelete, 1, 1);
    sLay->addLayout(grid);

    auto* share = addSection(lay, "Exchange", this);
    auto* jsonRow = new QHBoxLayout(share->body());
    jsonRow->setContentsMargins(6, 0, 6, 0);
    auto* btnExp = iconButton("export", "Export JSON", this);
    auto* btnImp = iconButton("import", "Import JSON", this);
    jsonRow->addWidget(btnExp);
    jsonRow->addWidget(btnImp);
    lay->addStretch();

    m_textCommit = new QTimer(this);
    m_textCommit->setSingleShot(true);
    m_textCommit->setInterval(600);
    connect(m_textCommit, &QTimer::timeout, this, &ProjectModulePage::emitInfo);
    auto typed = [this]() { if (!m_loading) m_textCommit->start(); };
    auto changed = [this]() { emitInfo(); };

    connect(m_name, &QLineEdit::textEdited, this, typed);
    connect(m_name, &QLineEdit::editingFinished, this, &ProjectModulePage::flushPendingEdits);
    connect(m_desc, &QPlainTextEdit::textChanged, this, typed);
    connect(m_method, &QComboBox::currentIndexChanged, this, changed);
    connect(m_category, &QComboBox::currentIndexChanged, this, changed);
    connect(m_units, &QComboBox::currentIndexChanged, this, changed);
    connect(btnExp, &QPushButton::clicked, this, &ProjectModulePage::exportJsonRequested);
    connect(btnImp, &QPushButton::clicked, this, &ProjectModulePage::importJsonRequested);
    connect(btnNew, &QPushButton::clicked, this, &ProjectModulePage::newProjectRequested);
    connect(m_savedList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* it) {
        defer(this, [this, id = it->data(Qt::UserRole).toString()]() { emit openProjectRequested(id); });
    });
    connect(btnDup, &QPushButton::clicked, this, [this]() {
        if (auto* it = m_savedList->currentItem()) emit duplicateProjectRequested(it->data(Qt::UserRole).toString());
    });
    connect(btnRen, &QPushButton::clicked, this, [this]() {
        if (auto* it = m_savedList->currentItem()) {
            const QString id = it->data(Qt::UserRole).toString();
            bool ok = false;
            const QString n = QInputDialog::getText(this, "Rename Project", "New name:", QLineEdit::Normal,
                                                    it->data(Qt::UserRole + 1).toString(), &ok);
            if (ok && !n.trimmed().isEmpty()) emit renameProjectRequested(id, n.trimmed());
        }
    });
    connect(m_btnDelete, &QPushButton::clicked, this, [this]() {
        if (auto* it = m_savedList->currentItem()) {
            const QString id = it->data(Qt::UserRole).toString();
            const QString name = it->data(Qt::UserRole + 1).toString();
            if (QMessageBox::question(this, "Delete Project", QString("Delete \"%1\"? This cannot be undone.").arg(name)) ==
                QMessageBox::Yes) {
                emit deleteProjectRequested(id);
            }
        }
    });
    UiKit::hardenInputs(this);
}

void ProjectModulePage::emitInfo() {
    if (m_loading) return;
    m_textCommit->stop();
    ProjectInfo info;
    info.name = m_name->text();
    info.description = m_desc->toPlainText();
    info.numericalMethod = static_cast<NumericalMethod>(m_method->currentData().toInt());
    info.solverEngine = engineForMethod(info.numericalMethod);
    m_engine->setText(engineToString(info.solverEngine));
    info.simulationCategory = m_category->currentText();
    info.unitSystem = m_units->currentText();
    emit projectInfoEdited(info);
}

void ProjectModulePage::flushPendingEdits() {
    if (m_textCommit->isActive()) emitInfo();
}

void ProjectModulePage::loadFromProject(const CfdProject& project) {
    m_loading = true;
    // Never overwrite text that is still being typed, and leave the cursor alone otherwise.
    if (!m_textCommit->isActive()) {
        if (m_name->text() != project.projectInfo.name) {
            m_name->setText(project.projectInfo.name);
            m_name->setCursorPosition(0);
        }
        if (m_desc->toPlainText() != project.projectInfo.description) m_desc->setPlainText(project.projectInfo.description);
    }
    m_method->setCurrentIndex(m_method->findData(static_cast<int>(project.projectInfo.numericalMethod)));
    m_engine->setText(engineToString(project.projectInfo.solverEngine));
    m_category->setCurrentText(project.projectInfo.simulationCategory);
    m_units->setCurrentText(project.projectInfo.unitSystem);
    auto local = [](const QString& iso) {
        const auto t = QDateTime::fromString(iso, Qt::ISODate);
        return t.isValid() ? QLocale().toString(t.toLocalTime(), "d MMM yyyy, hh:mm") : QString("—");
    };
    m_dates->setRows({{"Created", local(project.projectInfo.createdAt)}, {"Modified", local(project.projectInfo.updatedAt)}});
    m_loading = false;
}

void ProjectModulePage::setSavedProjects(const QVector<CfdProject>& projects, const QString& activeId) {
    m_savedList->clear();
    for (const auto& p : projects) {
        auto* it = new QListWidgetItem(IconFactory::icon("project"),
            QString("%1 [%2]").arg(p.projectInfo.name, methodToString(p.projectInfo.numericalMethod)), m_savedList);
        it->setData(Qt::UserRole, p.projectInfo.id);
        it->setData(Qt::UserRole + 1, p.projectInfo.name);
        if (p.projectInfo.id == activeId) {
            QFont f = it->font();
            f.setBold(true);
            it->setFont(f);
            m_savedList->setCurrentItem(it);
        }
    }
    m_btnDelete->setEnabled(projects.size() > 1);
    m_btnDelete->setToolTip(projects.size() > 1 ? QString() : "At least one project must remain");
}

// ============================================================================
// 2. Mesh Module
// ============================================================================
MeshModulePage::MeshModulePage(QWidget* parent) : ModulePageBase(parent) {
    setAcceptDrops(true);
    auto* lay = pageLayout(this);

    auto* src = addSection(lay, "Mesh Source", this);
    auto* sLay = new QVBoxLayout(src->body());
    sLay->setContentsMargins(6, 0, 6, 0);
    sLay->addWidget(UiKit::banner("CGNS input only (prototype). No CGNS parsing or mesh generation is performed; demonstration geometry and statistics are displayed.",
                                  "info", this));
    auto* btnBrowse = iconButton("import", "Select .cgns Mesh File...", this);
    m_dropLabel = new QLabel("or drag and drop a .cgns file here", this);
    m_dropLabel->setAlignment(Qt::AlignCenter);
    m_dropLabel->setProperty("role", "drop");
    sLay->addWidget(btnBrowse);
    sLay->addWidget(m_dropLabel);

    auto* demoRow = new QHBoxLayout();
    demoRow->setSpacing(6);
    auto* b1 = new QPushButton("Demo Pipe", this);
    auto* b2 = new QPushButton("Demo CHT", this);
    auto* b3 = new QPushButton("Demo Bump", this);
    b3->setToolTip("Structured grid, suitable for FDM");
    demoRow->addWidget(b1); demoRow->addWidget(b2); demoRow->addWidget(b3);
    sLay->addLayout(demoRow);

    m_warningBanner = UiKit::banner("", "error", this);
    m_warningBanner->hide();
    lay->addWidget(m_warningBanner);

    m_emptyLabel = new QLabel("No mesh loaded.", this);
    m_emptyLabel->setProperty("role", "muted");
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    lay->addWidget(m_emptyLabel);

    m_loadedBlock = new QWidget(this);
    auto* bLay = new QVBoxLayout(m_loadedBlock);
    bLay->setContentsMargins(0, 0, 0, 0);
    bLay->setSpacing(10);
    lay->addWidget(m_loadedBlock);

    auto* stats = addSection(bLay, "Statistics (Mock)", this);
    auto* stLay = new QVBoxLayout(stats->body());
    stLay->setContentsMargins(0, 0, 0, 0);
    m_stats = new KeyValueGrid(this);
    stLay->addWidget(m_stats);

    auto* comp = addSection(bLay, "Engine Compatibility", this);
    auto* cLay = new QVBoxLayout(comp->body());
    cLay->setContentsMargins(0, 0, 0, 0);
    m_compat = new KeyValueGrid(this);
    cLay->addWidget(m_compat);

    auto* regGrp = addSection(bLay, "Regions (Click to Toggle Visibility)", this);
    auto* rLay = new QVBoxLayout(regGrp->body());
    rLay->setContentsMargins(6, 0, 6, 0);
    m_regionsList = new QListWidget(this);
    m_regionsList->setFixedHeight(60);
    m_regionsList->setIconSize(QSize(16, 16));
    rLay->addWidget(m_regionsList);

    auto* patchGrp = addSection(bLay, "Boundary Patches (Click to Highlight in 3D)", this);
    auto* pLay = new QVBoxLayout(patchGrp->body());
    pLay->setContentsMargins(6, 0, 6, 0);
    m_patchesList = new QListWidget(this);
    m_patchesList->setFixedHeight(128);
    m_patchesList->setIconSize(QSize(12, 12));
    pLay->addWidget(m_patchesList);

    auto* qual = addSection(bLay, "Quality (Simulated Metrics)", this);
    auto* qLay = new QVBoxLayout(qual->body());
    qLay->setContentsMargins(6, 0, 6, 0);
    auto* qTop = new QHBoxLayout();
    auto* btnCheck = iconButton("validate", "Check Mesh", this);
    m_qualityChip = new QLabel(this);
    qTop->addWidget(btnCheck);
    qTop->addStretch();
    qTop->addWidget(m_qualityChip);
    qLay->addLayout(qTop);
    m_quality = new KeyValueGrid(this);
    m_quality->layout()->setContentsMargins(0, 0, 0, 0);
    qLay->addWidget(m_quality);
    lay->addStretch();

    connect(btnBrowse, &QPushButton::clicked, this, [this]() {
        const QString f = QFileDialog::getOpenFileName(this, "Select CGNS Mesh File", "", "CGNS Mesh (*.cgns);;All Files (*)");
        if (!f.isEmpty()) handleFile(f);
    });
    auto useDemo = [this](SampleGeometryType t) {
        m_rejectedFile.clear();
        emit meshReplaced(DemoData::sampleMesh(t));
    };
    connect(b1, &QPushButton::clicked, this, [useDemo]() { useDemo(SampleGeometryType::Pipe); });
    connect(b2, &QPushButton::clicked, this, [useDemo]() { useDemo(SampleGeometryType::HeatedBlock); });
    connect(b3, &QPushButton::clicked, this, [useDemo]() { useDemo(SampleGeometryType::ChannelBump); });
    connect(btnCheck, &QPushButton::clicked, this, &MeshModulePage::checkMeshRequested);
    connect(m_patchesList, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        defer(this, [this, id = it->data(Qt::UserRole).toString()]() { emit patchSelected(id); });
    });
    connect(m_regionsList, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        defer(this, [this, id = it->data(Qt::UserRole).toString()]() { emit regionVisibilityToggled(id); });
    });
}

void MeshModulePage::dragEnterEvent(QDragEnterEvent* event) {
    if (!event->mimeData()->hasUrls()) return;
    event->acceptProposedAction();
    UiKit::setStyleProperty(m_dropLabel, "active", true);
}

void MeshModulePage::dragLeaveEvent(QDragLeaveEvent* event) {
    UiKit::setStyleProperty(m_dropLabel, "active", false);
    QWidget::dragLeaveEvent(event);
}

void MeshModulePage::dropEvent(QDropEvent* event) {
    UiKit::setStyleProperty(m_dropLabel, "active", false);
    const auto urls = event->mimeData()->urls();
    if (!urls.isEmpty()) handleFile(urls.first().toLocalFile());
}

void MeshModulePage::handleFile(const QString& path) {
    const QFileInfo fi(path);
    if (fi.suffix().toLower() != "cgns") {
        emit logMessage("error", "Mesh", QString("Rejected \"%1\": only .cgns files are supported.").arg(fi.fileName()));
        m_rejectedFile = fi.fileName();
        m_warningBanner->setText(QString("Unsupported file \"%1\". Only .cgns mesh files are accepted.").arg(fi.fileName()));
        m_warningBanner->show();
        return;
    }
    m_rejectedFile.clear();
    const auto geom = (m_currentMethod == NumericalMethod::FDM)
                          ? SampleGeometryType::ChannelBump
                          : (m_currentMethod == NumericalMethod::FEM ? SampleGeometryType::HeatedBlock
                                                                    : SampleGeometryType::Pipe);
    MeshInfo m = DemoData::sampleMesh(geom);
    m.fileName = fi.fileName();
    m.fileSizeBytes = fi.size();
    m.isDemoData = true;
    emit meshReplaced(m);
    emit logMessage("info", "Mesh", QString("Selected CGNS file \"%1\" (%2 KB). Displaying mock mesh geometry & stats.")
                                        .arg(fi.fileName()).arg(fi.size() / 1024));
}

void MeshModulePage::loadFromProject(const CfdProject& project) {
    m_currentMethod = project.projectInfo.numericalMethod;
    const auto& m = project.mesh;
    const bool fdmMismatch = m.loaded && m_currentMethod == NumericalMethod::FDM && m.gridStructure != "Structured";
    if (fdmMismatch) {
        m_warningBanner->setText("OpenSBLI (FDM) requires a Structured grid. Current mesh is " + m.gridStructure + ".");
        m_warningBanner->show();
    } else {
        m_warningBanner->setVisible(!m_rejectedFile.isEmpty());
    }

    m_emptyLabel->setVisible(!m.loaded);
    m_loadedBlock->setVisible(m.loaded);
    if (!m.loaded) return;

    const QLocale loc;
    m_stats->setRows({
        {"File", m.fileName},
        {"Size", QString("%1 KB").arg(loc.toString(m.fileSizeBytes / 1024))},
        {"Dimension", m.dimension},
        {"Structure", m.gridStructure},
        {"Nodes", loc.toString(m.nodeCount)},
        {"Cells", loc.toString(m.cellCount)},
        {"Faces", loc.toString(m.faceCount)},
        {"Regions / patches", QString("%1 / %2").arg(m.regionCount).arg(m.patchCount)},
        {"Cell types", m.cellTypes.join(", ")},
        {"Bounding box", QString("X %1 to %2 m\nY %3 to %4 m\nZ %5 to %6 m")
                             .arg(m.bboxMin[0]).arg(m.bboxMax[0]).arg(m.bboxMin[1]).arg(m.bboxMax[1]).arg(m.bboxMin[2]).arg(m.bboxMax[2])},
        {"Extent", QString("%1 × %2 × %3 m").arg(m.bboxMax[0] - m.bboxMin[0]).arg(m.bboxMax[1] - m.bboxMin[1]).arg(m.bboxMax[2] - m.bboxMin[2])},
    });
    QVector<QPair<QString, QString>> compat;
    for (auto e : {SolverEngine::OpenFOAM, SolverEngine::ElmerFEM, SolverEngine::OpenSBLI}) {
        const auto& caps = CapabilityRegistry::get(e);
        const bool ok = m.gridStructure == "Structured" ? caps.supportsStructuredMesh : caps.supportsUnstructuredMesh;
        compat << QPair<QString, QString>{engineToString(e) + (e == project.projectInfo.solverEngine ? " (active)" : ""),
                                          ok ? "Compatible" : "Not compatible: needs a structured grid"};
    }
    m_compat->setRows(compat);

    m_regionsList->clear();
    for (const auto& r : m.regions) {
        auto* it = new QListWidgetItem(IconFactory::icon("region"),
            QString("%1 (%2) — %3").arg(r.name, r.type, r.visible ? "visible" : "hidden"), m_regionsList);
        it->setData(Qt::UserRole, r.id);
        if (!r.visible) it->setForeground(Theme::colors().muted);
    }

    const auto* cur = m_patchesList->currentItem();
    const QString selected = cur ? cur->data(Qt::UserRole).toString() : QString();
    m_patchesList->clear();
    for (const auto& pt : m.patches) {
        QPixmap swatch(12, 12);
        swatch.fill(QColor(pt.color));
        auto* it = new QListWidgetItem(QIcon(swatch), QString("%1 (%2, %3 faces)").arg(pt.name, pt.category, loc.toString(pt.faceCount)), m_patchesList);
        it->setData(Qt::UserRole, pt.id);
        if (pt.id == selected) m_patchesList->setCurrentItem(it);
    }

    const bool passed = m.quality.status == "passed";
    UiKit::setStyleProperty(m_qualityChip, "chip", passed ? "ok" : (m.quality.status == "warning" ? "warn" : "idle"));
    m_qualityChip->setText(passed ? "Passed" : (m.quality.status == "warning" ? "Warning" : "Unchecked"));
    m_quality->setRows({
        {"Skewness max / avg", QString("%1 / %2").arg(m.quality.maxSkewness).arg(m.quality.avgSkewness)},
        {"Non-orthogonality max / avg", QString("%1° / %2°").arg(m.quality.maxNonOrthogonality).arg(m.quality.avgNonOrthogonality)},
        {"Max aspect ratio", QString::number(m.quality.maxAspectRatio)},
        {"Min cell volume", QString("%1 m³").arg(m.quality.minCellVolume)},
        {"Max cell volume", QString("%1 m³").arg(m.quality.maxCellVolume)},
        {"Invalid cells", QString::number(m.quality.invalidCells)},
        {"Connectivity", m.quality.connectivity},
        {"Checked", m.quality.checkedAt.isEmpty() ? QString("—") : m.quality.checkedAt},
    });
}

// ============================================================================
// 3. Physics Module
// ============================================================================
PhysicsModulePage::PhysicsModulePage(QWidget* parent) : ModulePageBase(parent), m_bind([this]() { commit(); }) {
    auto* lay = pageLayout(this);
    m_capBanner = UiKit::banner("", "warn", this);
    m_capBanner->hide();
    lay->addWidget(m_capBanner);

    auto* form = UiKit::form(addSection(lay, "Flow Models", this)->body());
    m_simType = keyedCombo({{"steady", "Steady State"}, {"transient", "Transient"}}, this);
    m_flowType = keyedCombo({{"incompressible", "Incompressible"}, {"compressible", "Compressible"}}, this);
    m_flowRegime = keyedCombo({{"laminar", "Laminar"}, {"turbulent", "Turbulent"}}, this);
    form->addRow("Simulation Type", m_simType);
    form->addRow("Flow Type", m_flowType);
    form->addRow("Flow Regime", m_flowRegime);
    m_bind.bind(m_simType, &m_cfg.simulationType);
    m_bind.bind(m_flowType, &m_cfg.flowType);
    m_bind.bind(m_flowRegime, &m_cfg.flowRegime);

    m_turbGroup = addSection(lay, "Turbulence Modelling", this);
    m_turbForm = UiKit::form(m_turbGroup->body());
    m_turbFamily = combo({"RANS", "LES"}, this);
    m_ransModel = keyedCombo({{"Spalart-Allmaras", "Spalart–Allmaras"}, {"Standard k-epsilon", "Standard k-epsilon"},
                              {"RNG k-epsilon", "RNG k-epsilon"}, {"Realizable k-epsilon", "Realizable k-epsilon"},
                              {"Standard k-omega", "Standard k-omega"}, {"k-omega SST", "k-omega SST"}}, this);
    m_lesModel = combo({"Smagorinsky", "WALE", "Dynamic k-equation"}, this);
    m_turbForm->addRow("Family", m_turbFamily);
    m_turbForm->addRow("RANS Model", m_ransModel);
    m_turbForm->addRow("LES Model", m_lesModel);
    m_bind.bind(m_turbFamily, &m_cfg.turbulenceFamily);
    m_bind.bind(m_ransModel, &m_cfg.ransModel);
    m_bind.bind(m_lesModel, &m_cfg.lesModel);

    // Each coefficient lists the models it belongs to; only those are shown.
    m_turbAdvanced = addAdvanced(lay, this, "Advanced Settings: Model Coefficients");
    m_coefForm = UiKit::form(m_turbAdvanced->body());
    auto coef = [&](const QString& label, double* field, double hi, int dec, std::function<bool(const PhysicsConfig&)> when) {
        auto* s = UiKit::doubleSpin(0.001, hi, 0.01, dec, "", this);
        m_coefForm->addRow(label, s);
        m_bind.bind(s, field);
        m_coefs.push_back({s, std::move(when)});
    };
    auto les = [](const QString& model) {
        return [model](const PhysicsConfig& p) { return p.turbulenceFamily == "LES" && p.lesModel == model; };
    };
    auto sa = [](const PhysicsConfig& p) { return p.turbulenceFamily == "RANS" && p.ransModel == "Spalart-Allmaras"; };
    coef("Coefficient Cμ", &m_cfg.cmu, 1.0, 4, usesEpsilon);
    coef("Coefficient C1ε", &m_cfg.c1Eps, 5.0, 3, usesEpsilon);
    coef("Coefficient C2ε", &m_cfg.c2Eps, 5.0, 3, usesEpsilon);
    coef("Coefficient σk", &m_cfg.sigmaK, 5.0, 3, [](const PhysicsConfig& p) { return usesEpsilon(p) || usesOmega(p); });
    coef("Coefficient σε", &m_cfg.sigmaEps, 5.0, 3, usesEpsilon);
    coef("Coefficient β*", &m_cfg.betaStar, 1.0, 4, usesOmega);
    coef("Coefficient Cb1", &m_cfg.cb1, 1.0, 4, sa);
    coef("Coefficient Cb2", &m_cfg.cb2, 2.0, 4, sa);
    coef("Coefficient Cs", &m_cfg.csSmagorinsky, 1.0, 3, les("Smagorinsky"));
    coef("Coefficient Cw", &m_cfg.cwWale, 1.0, 3, les("WALE"));
    coef("Coefficient Ck", &m_cfg.ckDynamic, 1.0, 4, les("Dynamic k-equation"));

    m_heatForm = UiKit::form(addSection(lay, "Heat Transfer", this)->body());
    m_htEnable = new QCheckBox("Heat transfer", this);
    m_energy = new QCheckBox("Energy equation", this);
    m_htMode = keyedCombo({{"fluid", "Fluid Heat Transfer"}, {"conjugate", "Conjugate Heat Transfer (CHT)"}}, this);
    m_heatForm->addRow(m_htEnable);
    m_heatForm->addRow(m_energy);
    m_heatForm->addRow("Heat Mode", m_htMode);
    m_bind.bind(m_htEnable, &m_cfg.heatTransferEnabled);
    m_bind.bind(m_energy, &m_cfg.energyEquation);
    m_bind.bind(m_htMode, &m_cfg.heatTransferMode);

    auto* multi = addSection(lay, "Multiphase", this);
    auto* mLay = new QVBoxLayout(multi->body());
    mLay->setContentsMargins(0, 0, 0, 0);
    auto* mForm = UiKit::form();
    m_mpMode = keyedCombo({{"single", "Single Phase"}, {"vof", "Multiphase: Volume of Fluid (VOF)"},
                           {"eulerian", "Multiphase: Eulerian"}}, this);
    mForm->addRow("Multiphase Model", m_mpMode);
    mLay->addLayout(mForm);
    m_bind.bind(m_mpMode, &m_cfg.multiphaseMode);
    auto* tWrap = new QVBoxLayout();
    tWrap->setContentsMargins(6, 0, 6, 0);
    m_phaseTable = new QTableWidget(0, 4, this);
    m_phaseTable->setHorizontalHeaderLabels({"Phase", "Role", "Material", "σ (N/m)"});
    UiKit::prepareTable(m_phaseTable);
    m_phaseTable->verticalHeader()->setDefaultSectionSize(32);
    m_phaseTable->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    m_phaseTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_phaseTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_phaseTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_phaseTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_phaseTable->setColumnWidth(3, 78);
    m_phaseTable->setToolTip("Double-click a phase name to rename it. σ is the surface tension against the primary phase.");
    tWrap->addWidget(m_phaseTable);
    auto* pRow = new QHBoxLayout();
    m_addPhase = iconButton("add", "Add Phase", this);
    m_removePhase = iconButton("delete", "Remove Phase", this);
    pRow->addWidget(m_addPhase);
    pRow->addWidget(m_removePhase);
    tWrap->addLayout(pRow);
    mLay->addLayout(tWrap);

    m_gravForm = UiKit::form(addSection(lay, "Gravity", this)->body());
    m_gravEnable = new QCheckBox("Gravity", this);
    m_gravX = UiKit::doubleSpin(-50.0, 50.0, 0.1, 2, "m/s²", this);
    m_gravY = UiKit::doubleSpin(-50.0, 50.0, 0.1, 2, "m/s²", this);
    m_gravZ = UiKit::doubleSpin(-50.0, 50.0, 0.1, 2, "m/s²", this);
    m_gravMag = new QLabel(this);
    m_gravForm->addRow(m_gravEnable);
    m_gravForm->addRow("Gravity X", m_gravX);
    m_gravForm->addRow("Gravity Y", m_gravY);
    m_gravForm->addRow("Gravity Z", m_gravZ);
    m_gravForm->addRow("Magnitude", m_gravMag);
    m_bind.bind(m_gravEnable, &m_cfg.gravityEnabled);
    m_bind.bind(m_gravX, &m_cfg.gravityX);
    m_bind.bind(m_gravY, &m_cfg.gravityY);
    m_bind.bind(m_gravZ, &m_cfg.gravityZ);
    lay->addStretch();
    UiKit::hardenInputs(this);

    connect(m_phaseTable, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (m_loading || it->column() != 0 || it->row() >= m_cfg.phases.size()) return;
        if (it->text().trimmed().isEmpty()) { fillPhaseTable(); return; }
        m_cfg.phases[it->row()].name = it->text().trimmed();
        defer(this, [this]() { commit(); });
    });
    connect(m_addPhase, &QPushButton::clicked, this, [this]() {
        int n = static_cast<int>(m_cfg.phases.size()) + 1;
        for (const auto& p : m_cfg.phases) n = std::max(n, p.id.section('-', -1).toInt() + 1);
        m_cfg.phases.push_back({QString("phase-%1").arg(n), QString("Phase %1").arg(n), "mat-water", "secondary", 0.072});
        commit();
    });
    connect(m_removePhase, &QPushButton::clicked, this, [this]() {
        const int row = m_phaseTable->currentRow() > 0 ? m_phaseTable->currentRow() : static_cast<int>(m_cfg.phases.size()) - 1;
        if (row <= 0) return;
        m_cfg.phases.removeAt(row);
        commit();
    });
}

void PhysicsModulePage::commit() {
    if (m_loading) return;
    if (m_cfg.heatTransferEnabled) {
        m_cfg.energyEquation = true;
        if (m_cfg.heatTransferMode == "none") m_cfg.heatTransferMode = "fluid";
    } else {
        m_cfg.heatTransferMode = "none";
    }
    emit physicsEdited(m_cfg);
}

void PhysicsModulePage::fillPhaseTable() {
    const bool outer = m_loading;
    m_loading = true;
    const bool multi = isMultiphase(m_cfg);
    m_phaseTable->setRowCount(m_cfg.phases.size());
    for (int i = 0; i < m_cfg.phases.size(); ++i) {
        const auto& ph = m_cfg.phases[i];
        m_phaseTable->setItem(i, 0, new QTableWidgetItem(ph.name));
        auto* role = new QTableWidgetItem(ph.role);
        role->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_phaseTable->setItem(i, 1, role);
        auto* mat = new QComboBox(m_phaseTable);
        for (const auto& m : m_materials) if (m.category == "fluid") mat->addItem(m.name, m.id);
        mat->setCurrentIndex(mat->findData(ph.materialId));
        connect(mat, &QComboBox::currentIndexChanged, this, [this, i, mat]() {
            if (m_loading || i >= m_cfg.phases.size()) return;
            m_cfg.phases[i].materialId = mat->currentData().toString();
            defer(this, [this]() { commit(); });
        });
        m_phaseTable->setCellWidget(i, 2, mat);
        if (i > 0) {
            auto* s = UiKit::doubleSpin(0.0, 5.0, 0.001, 4, "", m_phaseTable);
            s->setValue(ph.surfaceTension);
            s->setEnabled(multi);
            connect(s, &QDoubleSpinBox::valueChanged, this, [this, i](double v) {
                if (m_loading || i >= m_cfg.phases.size()) return;
                m_cfg.phases[i].surfaceTension = v;
                defer(this, [this]() { commit(); });
            });
            m_phaseTable->setCellWidget(i, 3, s);
        } else {
            m_phaseTable->removeCellWidget(i, 3);
            auto* dash = new QTableWidgetItem("—");
            dash->setFlags(Qt::ItemIsEnabled);
            m_phaseTable->setItem(i, 3, dash);
        }
    }
    UiKit::hardenInputs(m_phaseTable);
    UiKit::fitTableHeight(m_phaseTable, 5);
    m_addPhase->setEnabled(multi);
    m_removePhase->setEnabled(multi && m_cfg.phases.size() > 2);
    m_addPhase->setToolTip(multi ? QString() : "Select a multiphase model first");
    m_loading = outer;
}

void PhysicsModulePage::loadFromProject(const CfdProject& project) {
    m_loading = true;
    const SolverEngine engine = project.projectInfo.solverEngine;
    m_cfg = project.physics;
    m_materials = project.materials;
    m_bind.load();
    fillPhaseTable();
    const auto& ph = m_cfg;

    UiKit::applySupport(m_simType, [&](const QString& k) { return CapabilityRegistry::checkSimulationType(engine, k); });
    UiKit::applySupport(m_flowType, [&](const QString& k) { return CapabilityRegistry::checkFlowType(engine, k); });
    UiKit::applySupport(m_turbFamily, [&](const QString& k) {
        if (k == "LES" && ph.simulationType == "steady") return CapabilityCheck{SupportLevel::Unsupported, "LES needs a transient simulation."};
        return CapabilityRegistry::checkTurbulenceFamily(engine, k);
    });
    UiKit::applySupport(m_ransModel, [&](const QString& k) { return CapabilityRegistry::checkTurbulenceModel(engine, "RANS", k); });
    UiKit::applySupport(m_lesModel, [&](const QString& k) { return CapabilityRegistry::checkTurbulenceModel(engine, "LES", k); });
    UiKit::applySupport(m_htMode, [&](const QString& k) { return CapabilityRegistry::checkHeatTransfer(engine, k); });
    UiKit::applySupport(m_mpMode, [&](const QString& k) { return CapabilityRegistry::checkMultiphase(engine, k); });

    const bool turb = isTurbulent(ph), les = ph.turbulenceFamily == "LES";
    m_turbGroup->setVisible(turb);
    m_turbAdvanced->setVisible(turb);
    m_turbForm->setRowVisible(m_ransModel, !les);
    m_turbForm->setRowVisible(m_lesModel, les);
    for (const auto& c : m_coefs) m_coefForm->setRowVisible(c.first, turb && c.second(ph));
    m_heatForm->setRowVisible(m_htMode, ph.heatTransferEnabled);
    const bool forced = ph.heatTransferEnabled || ph.flowType == "compressible";
    m_energy->setEnabled(!forced);
    for (auto* w : {m_gravX, m_gravY, m_gravZ}) m_gravForm->setRowVisible(w, ph.gravityEnabled);
    m_gravForm->setRowVisible(m_gravMag, ph.gravityEnabled);
    m_gravMag->setText(QString("%1 m/s²").arg(std::sqrt(ph.gravityX * ph.gravityX + ph.gravityY * ph.gravityY + ph.gravityZ * ph.gravityZ), 0, 'f', 2));

    QStringList notes;
    auto note = [&](const CapabilityCheck& c) {
        if (!c.reason.isEmpty() && !notes.contains(c.reason)) notes << c.reason;
    };
    note(CapabilityRegistry::checkSimulationType(engine, ph.simulationType));
    note(CapabilityRegistry::checkFlowType(engine, ph.flowType));
    if (turb) {
        note(CapabilityRegistry::checkTurbulenceFamily(engine, ph.turbulenceFamily));
        note(CapabilityRegistry::checkTurbulenceModel(engine, ph.turbulenceFamily, les ? ph.lesModel : ph.ransModel));
    }
    if (ph.heatTransferEnabled) note(CapabilityRegistry::checkHeatTransfer(engine, ph.heatTransferMode));
    note(CapabilityRegistry::checkMultiphase(engine, ph.multiphaseMode));
    m_capBanner->setText(notes.join("\n"));
    m_capBanner->setVisible(!notes.isEmpty());
    m_loading = false;
}

// ============================================================================
// 4. Materials Module
// ============================================================================
MaterialsModulePage::MaterialsModulePage(QWidget* parent)
    : ModulePageBase(parent), m_bind([this]() { if (!m_loading && !m_mat.id.isEmpty()) emit materialUpserted(m_mat); }) {
    auto* lay = pageLayout(this);

    auto* regGrp = addSection(lay, "Region Material Assignment", this);
    auto* rLay = new QVBoxLayout(regGrp->body());
    rLay->setContentsMargins(6, 0, 6, 0);
    m_regionTable = new QTableWidget(0, 3, this);
    m_regionTable->setHorizontalHeaderLabels({"Region", "Type", "Material"});
    UiKit::prepareTable(m_regionTable);
    m_regionTable->verticalHeader()->setDefaultSectionSize(32);
    m_regionTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_regionTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_regionTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    rLay->addWidget(m_regionTable);

    auto* lib = addSection(lay, "Material Library", this);
    auto* lLay = new QVBoxLayout(lib->body());
    lLay->setContentsMargins(0, 0, 0, 0);
    lLay->setSpacing(8);
    auto* topRow = new QHBoxLayout();
    topRow->setContentsMargins(6, 0, 6, 0);
    m_matCombo = new QComboBox(this);
    auto* btnCustom = iconButton("add", "Custom Material", this);
    topRow->addWidget(m_matCombo, 1);
    topRow->addWidget(btnCustom);
    lLay->addLayout(topRow);

    m_form = UiKit::form();
    m_name = new QLineEdit(this);
    m_cat = combo({"fluid", "solid"}, this);
    m_rho = UiKit::doubleSpin(0.001, 50000.0, 1.0, 3, "kg/m³", this);
    m_mu = UiKit::sciSpin(1e-8, 1e14, "Pa·s", this);
    m_nu = UiKit::sciSpin(1e-12, 1e14, "m²/s", this);
    m_cp = UiKit::doubleSpin(1.0, 50000.0, 10.0, 1, "J/(kg·K)", this);
    m_k = UiKit::doubleSpin(0.0001, 1000.0, 0.01, 5, "W/(m·K)", this);
    m_mw = UiKit::doubleSpin(1.0, 1000.0, 1.0, 3, "g/mol", this);
    m_gas = UiKit::doubleSpin(0.0, 5000.0, 1.0, 2, "J/(kg·K)", this);
    m_gamma = UiKit::doubleSpin(1.0, 2.0, 0.05, 2, "", this);
    m_tempDep = new QCheckBox("Temperature-dependent properties", this);
    m_form->addRow("Name", m_name);
    m_form->addRow("Category", m_cat);
    m_form->addRow("Density", m_rho);
    m_form->addRow("Dynamic Viscosity", m_mu);
    m_form->addRow("Kinematic Viscosity", m_nu);
    m_form->addRow("Specific Heat", m_cp);
    m_form->addRow("Thermal Conductivity", m_k);
    m_form->addRow("Molecular Weight", m_mw);
    m_form->addRow("Gas Constant", m_gas);
    m_form->addRow("Gamma (Cp/Cv)", m_gamma);
    m_form->addRow(m_tempDep);
    lLay->addLayout(m_form);

    auto syncNu = [this]() { m_mat.kinematicViscosity = m_mat.density > 0 ? m_mat.dynamicViscosity / m_mat.density : 0.0; };
    m_bind.bind(m_cat, &m_mat.category);
    m_bind.bind(m_rho, &m_mat.density, syncNu);
    m_bind.bind(m_mu, &m_mat.dynamicViscosity, syncNu);
    m_bind.bind(m_nu, &m_mat.kinematicViscosity, [this]() { m_mat.dynamicViscosity = m_mat.kinematicViscosity * m_mat.density; });
    m_bind.bind(m_cp, &m_mat.specificHeat);
    m_bind.bind(m_k, &m_mat.thermalConductivity);
    m_bind.bind(m_mw, &m_mat.molecularWeight);
    m_bind.bind(m_gas, &m_mat.gasConstant);
    m_bind.bind(m_gamma, &m_mat.gamma);
    m_bind.bind(m_tempDep, &m_mat.temperatureDependent);

    m_tempSection = addSection(lay, "Temperature Dependence", this);
    m_tempForm = UiKit::form(m_tempSection->body());
    auto* tRef = UiKit::doubleSpin(1.0, 5000.0, 1.0, 2, "K", this);
    m_law = keyedCombo({{"sutherland", "Sutherland"}, {"power_law", "Power Law"}}, this);
    m_suth = UiKit::doubleSpin(1.0, 2000.0, 1.0, 1, "K", this);
    m_exponent = UiKit::doubleSpin(-5.0, 5.0, 0.05, 3, "", this);
    auto* dk = UiKit::doubleSpin(-1.0, 1.0, 0.00001, 6, "W/(m·K²)", this);
    auto* dcp = UiKit::doubleSpin(-100.0, 100.0, 0.01, 3, "J/(kg·K²)", this);
    m_tempForm->addRow("Reference Temperature", tRef);
    m_tempForm->addRow("Viscosity Law", m_law);
    m_tempForm->addRow("Sutherland Constant", m_suth);
    m_tempForm->addRow("Power-Law Exponent", m_exponent);
    m_tempForm->addRow("Conductivity Slope", dk);
    m_tempForm->addRow("Specific Heat Slope", dcp);
    m_bind.bind(tRef, &m_mat.referenceTemp);
    m_bind.bind(m_law, &m_mat.viscosityLaw);
    m_bind.bind(m_suth, &m_mat.sutherlandConstant);
    m_bind.bind(m_exponent, &m_mat.powerLawExponent);
    m_bind.bind(dk, &m_mat.conductivitySlope);
    m_bind.bind(dcp, &m_mat.specificHeatSlope);
    lay->addStretch();
    UiKit::hardenInputs(this);

    connect(m_matCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (!m_loading) showMaterial(idx);
    });
    connect(btnCustom, &QPushButton::clicked, this, [this]() {
        int n = 1;
        for (const auto& m : m_materials) n = std::max(n, m.id.startsWith("mat-custom-") ? m.id.section('-', -1).toInt() + 1 : 1);
        MaterialProperties m;
        m.id = QString("mat-custom-%1").arg(n);
        m.name = QString("Custom Material %1").arg(n);
        m.isPredefined = false;
        m_selectNewest = true; // open the new material for editing right away
        emit materialUpserted(m);
    });
    connect(m_name, &QLineEdit::editingFinished, this, [this]() {
        const QString n = m_name->text().trimmed();
        if (m_loading || m_mat.id.isEmpty() || n == m_mat.name) return;
        if (n.isEmpty()) { m_name->setText(m_mat.name); return; }
        m_mat.name = n;
        emit materialUpserted(m_mat);
    });
}

void MaterialsModulePage::showMaterial(int index) {
    if (index < 0 || index >= m_materials.size()) return;
    const bool outer = m_loading;
    m_loading = true;
    m_mat = m_materials[index];
    if (!m_name->hasFocus() || m_name->text().trimmed() == m_mat.name || m_name->property("matId") != m_mat.id) {
        m_name->setText(m_mat.name);
        m_name->setCursorPosition(0);
    }
    m_name->setProperty("matId", m_mat.id);
    m_bind.load();
    const bool fluid = m_mat.category == "fluid";
    for (auto* w : {m_mu, m_nu, m_mw, m_gas, m_gamma}) m_form->setRowVisible(w, fluid);
    m_tempSection->setVisible(m_mat.temperatureDependent);
    m_tempForm->setRowVisible(m_law, fluid);
    m_tempForm->setRowVisible(m_suth, fluid && m_mat.viscosityLaw == "sutherland");
    m_tempForm->setRowVisible(m_exponent, fluid && m_mat.viscosityLaw == "power_law");
    m_loading = outer;
}

void MaterialsModulePage::loadFromProject(const CfdProject& project) {
    m_loading = true;
    m_materials = project.materials;
    const int prevIdx = m_selectNewest ? static_cast<int>(m_materials.size()) - 1 : std::max(0, m_matCombo->currentIndex());
    m_selectNewest = false;
    m_matCombo->clear();
    for (const auto& m : m_materials) m_matCombo->addItem(QString("%1 (%2)").arg(m.name, m.category), m.id);
    if (!m_materials.isEmpty()) {
        const int idx = std::min(prevIdx, static_cast<int>(m_materials.size()) - 1);
        m_matCombo->setCurrentIndex(idx);
        showMaterial(idx);
    }

    m_regionTable->setRowCount(project.mesh.regions.size());
    for (int i = 0; i < project.mesh.regions.size(); ++i) {
        const auto& r = project.mesh.regions[i];
        m_regionTable->setItem(i, 0, new QTableWidgetItem(r.name));
        m_regionTable->setItem(i, 1, new QTableWidgetItem(r.type));
        auto* c = new QComboBox(m_regionTable);
        for (const auto& m : m_materials) if (m.category == r.type) c->addItem(m.name, m.id);
        c->setCurrentIndex(c->findData(r.materialId));
        connect(c, &QComboBox::currentIndexChanged, this, [this, regId = r.id, c]() {
            if (!m_loading) defer(this, [this, regId, id = c->currentData().toString()]() { emit regionMaterialAssigned(regId, id); });
        });
        m_regionTable->setCellWidget(i, 2, c);
    }
    UiKit::hardenInputs(m_regionTable);
    UiKit::fitTableHeight(m_regionTable, 4);
    m_loading = false;
}

void MaterialsModulePage::selectMaterial(const QString& materialId) {
    const int idx = m_matCombo->findData(materialId);
    if (idx >= 0) m_matCombo->setCurrentIndex(idx);
}

// ============================================================================
// 5. Boundary Conditions Module
// ============================================================================
namespace {
const QVector<QPair<QString, QString>>& bcTypes() {
    static const QVector<QPair<QString, QString>> t = {
        {"velocity_inlet", "Velocity Inlet"}, {"pressure_inlet", "Pressure Inlet"},
        {"mass_flow_inlet", "Mass Flow Inlet"}, {"pressure_outlet", "Pressure Outlet"},
        {"outflow", "Outflow"}, {"no_slip_wall", "No-Slip Wall"},
        {"slip_wall", "Slip Wall"}, {"moving_wall", "Moving Wall"},
        {"symmetry", "Symmetry"}, {"periodic", "Periodic"},
        {"far_field", "Far Field"}, {"fixed_temperature", "Fixed Temperature"},
        {"heat_flux", "Heat Flux"}, {"adiabatic_wall", "Adiabatic Wall"},
    };
    return t;
}
} // namespace

QString BoundaryConditionsModulePage::typeLabel(const QString& typeKey) {
    for (const auto& p : bcTypes()) if (p.first == typeKey) return p.second;
    return typeKey;
}

BoundaryConditionsModulePage::BoundaryConditionsModulePage(QWidget* parent)
    : ModulePageBase(parent), m_bind([this]() {
          if (m_activePatchId.isEmpty()) return;
          m_bc.assigned = true;
          emit bcUpdated(m_activePatchId, m_bc);
      }) {
    auto* lay = pageLayout(this);
    auto* list = addSection(lay, "Boundaries", this);
    auto* tLay = new QVBoxLayout(list->body());
    tLay->setContentsMargins(6, 0, 6, 0);
    m_table = new QTableWidget(0, 3, this);
    m_table->setHorizontalHeaderLabels({"Patch", "Condition", "Area (m²)"});
    UiKit::prepareTable(m_table);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    tLay->addWidget(m_table);

    auto* edit = addSection(lay, "Physics Values", this);
    auto* eLay = new QVBoxLayout(edit->body());
    eLay->setContentsMargins(0, 0, 0, 0);
    m_patchTitle = new QLabel(this);
    m_patchTitle->setProperty("role", "heading");
    m_patchTitle->setIndent(6);
    eLay->addWidget(m_patchTitle);
    m_form = UiKit::form();
    eLay->addLayout(m_form);

    m_type = keyedCombo(bcTypes(), this);
    m_form->addRow("Boundary Type", m_type);
    m_bind.bind(m_type, &m_bc.type);
    m_velSpec = keyedCombo({{"magnitude", "Magnitude (normal to patch)"}, {"components", "Components"}}, this);
    m_form->addRow("Velocity Specification", m_velSpec);
    m_bind.bind(m_velSpec, &m_bc.velocitySpecification);
    auto num = [&](const QString& label, QDoubleSpinBox* w, double* field) {
        m_form->addRow(label, w);
        m_bind.bind(w, field);
        return w;
    };
    m_velMag = num("Velocity Magnitude", UiKit::doubleSpin(0.0, 2000.0, 0.1, 3, "m/s", this), &m_bc.velocityMagnitude);
    m_ux = num("Velocity Ux", UiKit::doubleSpin(-2000.0, 2000.0, 0.1, 3, "m/s", this), &m_bc.velocityX);
    m_uy = num("Velocity Uy", UiKit::doubleSpin(-2000.0, 2000.0, 0.1, 3, "m/s", this), &m_bc.velocityY);
    m_uz = num("Velocity Uz", UiKit::doubleSpin(-2000.0, 2000.0, 0.1, 3, "m/s", this), &m_bc.velocityZ);
    m_press = num("Static Pressure", UiKit::doubleSpin(0.0, 1e7, 100.0, 1, "Pa", this), &m_bc.staticPressure);
    m_massFlow = num("Mass Flow Rate", UiKit::doubleSpin(0.0, 10000.0, 0.05, 4, "kg/s", this), &m_bc.massFlowRate);
    m_temp = num("Temperature", UiKit::doubleSpin(1.0, 5000.0, 1.0, 2, "K", this), &m_bc.temperature);
    m_heatFlux = num("Heat Flux", UiKit::doubleSpin(-1e6, 1e6, 10.0, 1, "W/m²", this), &m_bc.heatFlux);
    m_turbSpec = keyedCombo({{"intensity_length", "Intensity and Length Scale"}, {"k_eps_omega", "Turbulence Variables"}}, this);
    m_form->addRow("Turbulence Specification", m_turbSpec);
    m_bind.bind(m_turbSpec, &m_bc.turbulenceSpecMethod);
    m_turbI = num("Turbulence Intensity", UiKit::doubleSpin(0.0, 50.0, 0.5, 2, "%", this), &m_bc.turbulenceIntensity);
    m_turbL = num("Turbulence Length Scale", UiKit::sciSpin(1e-6, 100.0, "m", this), &m_bc.turbulenceLengthScale);
    m_k = num("Turbulent k", UiKit::sciSpin(0.0, 1e5, "m²/s²", this), &m_bc.turbulentKineticEnergy);
    m_eps = num("Dissipation Rate ε", UiKit::sciSpin(0.0, 1e8, "m²/s³", this), &m_bc.turbulentDissipationRate);
    m_omega = num("Specific Dissipation ω", UiKit::sciSpin(0.0, 1e9, "1/s", this), &m_bc.specificDissipationRate);
    m_alpha = num("Phase Fraction", UiKit::doubleSpin(0.0, 1.0, 0.05, 2, "", this), &m_bc.phaseVolumeFraction);
    m_noParams = new QLabel("This boundary type needs no values.", this);
    m_noParams->setProperty("role", "muted");
    m_noParams->setIndent(6);
    eLay->addWidget(m_noParams);
    lay->addStretch();
    UiKit::hardenInputs(this);

    connect(m_table, &QTableWidget::cellClicked, this, [this](int row, int) {
        if (row < 0 || row >= m_proj.mesh.patches.size()) return;
        const QString id = m_proj.mesh.patches[row].id;
        loadPatchForm(id);
        defer(this, [this, id]() { emit patchSelected(id); });
    });
}

void BoundaryConditionsModulePage::selectPatch(const QString& patchId) { loadPatchForm(patchId); }

void BoundaryConditionsModulePage::loadPatchForm(const QString& patchId) {
    m_activePatchId = patchId;
    m_bc = m_proj.boundaryConditions.value(patchId, DemoData::createDefaultBc(patchId));
    const bool has = !patchId.isEmpty();
    m_patchTitle->setText("Load a mesh to define boundary conditions.");
    for (int i = 0; i < m_proj.mesh.patches.size(); ++i) {
        if (m_proj.mesh.patches[i].id != patchId) continue;
        m_patchTitle->setText(m_proj.mesh.patches[i].name);
        m_table->selectRow(i);
    }
    m_bind.load();

    // Show only what this boundary type and the active physics actually use.
    const auto& ph = m_proj.physics;
    const QString& t = m_bc.type;
    const bool inflow = isInflowType(t);
    const bool vel = t == "velocity_inlet" || t == "moving_wall" || t == "far_field";
    const bool comps = m_bc.velocitySpecification == "components";
    const bool turb = isTurbulent(ph) && inflow;
    const bool byIntensity = m_bc.turbulenceSpecMethod == "intensity_length";
    QVector<QPair<QWidget*, bool>> rows = {
        {m_velSpec, vel}, {m_velMag, vel && !comps}, {m_ux, vel && comps}, {m_uy, vel && comps}, {m_uz, vel && comps},
        {m_press, t == "pressure_inlet" || t == "pressure_outlet" || t == "far_field"},
        {m_massFlow, t == "mass_flow_inlet"},
        {m_temp, usesThermal(ph) && (inflow || t == "pressure_outlet" || t == "fixed_temperature")},
        {m_heatFlux, t == "heat_flux"},
        {m_turbSpec, turb}, {m_turbI, turb && byIntensity}, {m_turbL, turb && byIntensity},
        {m_k, turb && !byIntensity && usesTurbulentK(ph)}, {m_eps, turb && !byIntensity && usesEpsilon(ph)},
        {m_omega, turb && !byIntensity && usesOmega(ph)}, {m_alpha, isMultiphase(ph) && inflow}};
    bool any = false;
    for (const auto& r : rows) {
        m_form->setRowVisible(r.first, has && r.second);
        any = any || r.second;
    }
    m_form->setRowVisible(m_type, has);
    m_noParams->setVisible(has && !any);
    UiKit::applySupport(m_turbSpec, [&](const QString& k) {
        const bool ok = k == "intensity_length" || usesTurbulentK(ph);
        return ok ? CapabilityCheck{} : CapabilityCheck{SupportLevel::Unsupported, "The selected turbulence model does not solve for k."};
    });
    UiKit::applySupport(m_type, [&](const QString& k) {
        const bool thermalOnly = k == "fixed_temperature" || k == "heat_flux" || k == "adiabatic_wall";
        return thermalOnly && !usesThermal(ph) ? CapabilityCheck{SupportLevel::Unsupported, "Turn on heat transfer in the Physics module first."}
                                               : CapabilityCheck{};
    });
}

void BoundaryConditionsModulePage::loadFromProject(const CfdProject& project) {
    m_proj = project;
    m_table->setRowCount(project.mesh.patches.size());
    bool known = false;
    for (int i = 0; i < project.mesh.patches.size(); ++i) {
        const auto& pt = project.mesh.patches[i];
        const auto bc = project.boundaryConditions.value(pt.id);
        known = known || pt.id == m_activePatchId;
        m_table->setItem(i, 0, new QTableWidgetItem(pt.name));
        m_table->setItem(i, 1, new QTableWidgetItem(bc.assigned ? typeLabel(bc.type) : "Unassigned"));
        m_table->setItem(i, 2, new QTableWidgetItem(QString::number(pt.area, 'f', 3)));
        if (!bc.assigned) m_table->item(i, 1)->setForeground(Theme::colors().error);
    }
    UiKit::fitTableHeight(m_table, 6);
    // The previously edited patch may not exist in this mesh any more.
    if (!known) m_activePatchId = project.mesh.patches.isEmpty() ? QString() : project.mesh.patches.first().id;
    loadPatchForm(m_activePatchId);
}

// ============================================================================
// 6. Initial Conditions Module
// ============================================================================
InitialConditionsModulePage::InitialConditionsModulePage(QWidget* parent)
    : ModulePageBase(parent),
      m_modeBind([this]() { emit icUpdated(m_ic); }),
      m_bind([this]() {
          if (m_loading) return;
          if (editingRegion()) m_ic.regions[m_region->currentData().toString()] = m_field;
          else m_ic.uniform = m_field;
          emit icUpdated(m_ic);
      }) {
    auto* lay = pageLayout(this);
    m_modeForm = UiKit::form(addSection(lay, "Initialization", this)->body());
    m_mode = keyedCombo({{"uniform", "Uniform Initialization"}, {"region", "Region-Based Initialization"}}, this);
    m_region = new QComboBox(this);
    m_modeForm->addRow("Mode", m_mode);
    m_modeForm->addRow("Region", m_region);
    m_modeBind.bind(m_mode, &m_ic.mode);

    m_form = UiKit::form(addSection(lay, "Initial Field Values", this)->body());
    auto num = [&](const QString& label, QDoubleSpinBox* w, double* field) {
        m_form->addRow(label, w);
        m_bind.bind(w, field);
        return w;
    };
    m_ux = num("Velocity Ux", UiKit::doubleSpin(-2000.0, 2000.0, 0.1, 3, "m/s", this), &m_field.velocityX);
    m_uy = num("Velocity Uy", UiKit::doubleSpin(-2000.0, 2000.0, 0.1, 3, "m/s", this), &m_field.velocityY);
    m_uz = num("Velocity Uz", UiKit::doubleSpin(-2000.0, 2000.0, 0.1, 3, "m/s", this), &m_field.velocityZ);
    m_p = num("Pressure", UiKit::doubleSpin(0.0, 1e7, 100.0, 1, "Pa", this), &m_field.pressure);
    m_t = num("Temperature", UiKit::doubleSpin(1.0, 5000.0, 1.0, 2, "K", this), &m_field.temperature);
    m_rho = num("Density", UiKit::doubleSpin(0.001, 50000.0, 0.1, 4, "kg/m³", this), &m_field.density);
    m_k = num("Turbulent k", UiKit::sciSpin(0.0, 1e5, "m²/s²", this), &m_field.turbulentKineticEnergy);
    m_eps = num("Dissipation Rate ε", UiKit::sciSpin(0.0, 1e8, "m²/s³", this), &m_field.turbulentDissipationRate);
    m_omega = num("Specific Dissipation ω", UiKit::sciSpin(0.0, 1e9, "1/s", this), &m_field.specificDissipationRate);
    m_alpha = num("Phase Fraction", UiKit::doubleSpin(0.0, 1.0, 0.05, 2, "", this), &m_field.phaseVolumeFraction);

    auto* btnReset = iconButton("restart", "Reset to Default Values", this);
    lay->addWidget(btnReset);
    lay->addStretch();
    UiKit::hardenInputs(this);

    connect(m_region, &QComboBox::currentIndexChanged, this, [this]() { if (!m_loading) loadFields(); });
    connect(btnReset, &QPushButton::clicked, this, &InitialConditionsModulePage::icResetRequested);
}

bool InitialConditionsModulePage::editingRegion() const { return m_ic.mode == "region" && m_region->currentIndex() >= 0; }

void InitialConditionsModulePage::loadFields() {
    const QString rid = m_region->currentData().toString();
    // A region without values of its own starts from the uniform ones.
    m_field = editingRegion() ? m_ic.regions.value(rid, m_ic.uniform) : m_ic.uniform;
    m_bind.load();
    bool solid = false;
    if (editingRegion()) for (const auto& r : m_proj.mesh.regions) solid = solid || (r.id == rid && r.type == "solid");
    const auto& ph = m_proj.physics;
    for (auto* w : {m_ux, m_uy, m_uz, m_p}) m_form->setRowVisible(w, !solid);
    m_form->setRowVisible(m_t, solid || usesThermal(ph));
    m_form->setRowVisible(m_rho, !solid && (ph.flowType == "compressible" || isMultiphase(ph)));
    m_form->setRowVisible(m_k, !solid && usesTurbulentK(ph));
    m_form->setRowVisible(m_eps, !solid && usesEpsilon(ph));
    m_form->setRowVisible(m_omega, !solid && usesOmega(ph));
    m_form->setRowVisible(m_alpha, !solid && isMultiphase(ph));
}

void InitialConditionsModulePage::loadFromProject(const CfdProject& project) {
    m_loading = true;
    m_proj = project;
    m_ic = project.initialConditions;
    m_modeBind.load();
    const QString prev = m_region->currentData().toString();
    m_region->clear();
    for (const auto& r : project.mesh.regions) m_region->addItem(QString("%1 (%2)").arg(r.name, r.type), r.id);
    m_region->setCurrentIndex(std::max(m_region->count() ? 0 : -1, m_region->findData(prev)));
    m_modeForm->setRowVisible(m_region, m_ic.mode == "region");
    loadFields();
    m_loading = false;
}

// ============================================================================
// 7. Numerical Settings Module
// ============================================================================
namespace {
struct MethodPage {
    QWidget* page;
    QFormLayout* basic;
    QFormLayout* advanced;
};
MethodPage methodPage(const QString& title, QWidget* parent) {
    MethodPage m;
    m.page = new QWidget(parent);
    auto* l = new QVBoxLayout(m.page);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(10);
    m.basic = UiKit::form(addSection(l, title, m.page)->body());
    m.advanced = UiKit::form(addAdvanced(l, m.page)->body());
    l->addStretch();
    return m;
}
} // namespace

NumericalSettingsModulePage::NumericalSettingsModulePage(QWidget* parent)
    : ModulePageBase(parent), m_bind([this]() { emit numericalUpdated(m_cfg); }) {
    auto* lay = pageLayout(this);
    m_banner = UiKit::banner("", "warn", this);
    m_banner->hide();
    lay->addWidget(m_banner);
    m_methodStack = new QStackedWidget(this);
    m_methodStack->addWidget(buildFvm());
    m_methodStack->addWidget(buildFem());
    m_methodStack->addWidget(buildFdm());
    lay->addWidget(m_methodStack, 1);
    UiKit::hardenInputs(this);
}

QWidget* NumericalSettingsModulePage::buildFvm() {
    auto m = methodPage("Basic Settings: Finite Volume, OpenFOAM", this);
    auto& f = m_cfg.fvm;
    auto pick = [&](QFormLayout* form, const QString& label, const QStringList& items, QString* field, FormBinder::Handler extra = {}) {
        auto* c = combo(items, m.page);
        form->addRow(label, c);
        m_bind.bind(c, field, std::move(extra));
        return c;
    };
    auto num = [&](QFormLayout* form, const QString& label, QDoubleSpinBox* w, double* field) { form->addRow(label, w); m_bind.bind(w, field); };
    auto count = [&](QFormLayout* form, const QString& label, QSpinBox* w, int* field) { form->addRow(label, w); m_bind.bind(w, field); return w; };

    pick(m.basic, "Spatial Scheme", {"First-order upwind", "Second-order upwind", "Central differencing", "Linear", "Limited linear"}, &f.spatialScheme,
         [this]() { // the convection scheme follows the basic choice; it can still be changed under Advanced
             const QMap<QString, QString> div = {{"First-order upwind", "Gauss upwind"}, {"Second-order upwind", "Gauss linearUpwind"},
                                                 {"Central differencing", "Gauss linear"}, {"Linear", "Gauss linear"}, {"Limited linear", "Gauss limitedLinear 1"}};
             m_cfg.fvm.divergenceScheme = div.value(m_cfg.fvm.spatialScheme, m_cfg.fvm.divergenceScheme);
         });
    m_temporal = pick(m.basic, "Temporal Scheme", {"Steady state", "Euler", "Backward", "Crank-Nicolson"}, &f.temporalScheme);
    m_coupling = pick(m.basic, "P–V Coupling", {"SIMPLE", "SIMPLEC", "PISO", "PIMPLE"}, &f.pressureVelocityCoupling);
    pick(m.basic, "Pressure Solver", {"GAMG", "PCG", "PBiCGStab", "Smooth solver"}, &f.linearSolverPressure);
    m_uSolver = pick(m.basic, "Velocity Solver", {"PBiCGStab", "Smooth solver", "GAMG", "PCG"}, &f.linearSolverVelocity);
    num(m.basic, "Solver Tolerance", UiKit::sciSpin(1e-12, 0.1, "", m.page), &f.solverTolerance);
    num(m.basic, "Under-Relaxation P", UiKit::doubleSpin(0.05, 1.0, 0.05, 2, "", m.page), &f.underRelaxationPressure);
    num(m.basic, "Under-Relaxation U", UiKit::doubleSpin(0.05, 1.0, 0.05, 2, "", m.page), &f.underRelaxationVelocity);

    m_fvmAdvanced = m.advanced;
    pick(m.advanced, "Gradient Scheme", {"Gauss linear", "leastSquares", "cellLimited Gauss linear 1"}, &f.gradientScheme);
    pick(m.advanced, "Divergence Scheme", {"Gauss linearUpwind", "Gauss upwind", "Gauss linear", "Gauss limitedLinear 1"}, &f.divergenceScheme);
    pick(m.advanced, "Laplacian Scheme", {"Gauss linear corrected", "Gauss linear limited 0.5", "Gauss linear uncorrected", "Gauss linear orthogonal"}, &f.laplacianScheme);
    pick(m.advanced, "Interpolation Scheme", {"Linear", "Limited linear", "Upwind"}, &f.interpolationScheme);
    m_precond = pick(m.advanced, "Velocity Preconditioner", {"DILU", "DIC", "Diagonal", "None"}, &f.preconditioner);
    num(m.advanced, "Relative Tolerance", UiKit::sciSpin(0.0, 0.9, "", m.page), &f.relativeTolerance);
    count(m.advanced, "Max Linear Iterations", intSpin(1, 100000, m.page), &f.maxLinearIterations);
    num(m.advanced, "Under-Relaxation Turbulence", UiKit::doubleSpin(0.05, 1.0, 0.05, 2, "", m.page), &f.underRelaxationTurbulence);
    m_pCorr = count(m.advanced, "Pressure Corrections", intSpin(1, 10, m.page), &f.pressureCorrectionIterations);
    return m.page;
}

QWidget* NumericalSettingsModulePage::buildFem() {
    auto m = methodPage("Basic Settings: Finite Element, Elmer FEM", this);
    auto& f = m_cfg.fem;
    auto pick = [&](QFormLayout* form, const QString& label, const QStringList& items, QString* field) {
        auto* c = combo(items, m.page);
        form->addRow(label, c);
        m_bind.bind(c, field);
        return c;
    };
    pick(m.basic, "Element Order", {"Linear (P1)", "Quadratic (P2)"}, &f.elementOrder);
    m_femStab = pick(m.basic, "Stabilization", {"SUPG/PSPG", "VMS", "Galerkin (None)"}, &f.stabilization);
    m_femSolver = pick(m.basic, "Linear Solver", {"MUMPS (Direct)", "GMRES", "BiCGStab", "CG"}, &f.linearSolver);
    pick(m.basic, "Nonlinear Solver", {"Newton-Raphson", "Picard"}, &f.nonlinearSolver);
    auto* tol = UiKit::sciSpin(1e-12, 0.1, "", m.page);
    m.basic->addRow("Convergence Tolerance", tol);
    m_bind.bind(tol, &f.convergenceTolerance);

    m_femAdvanced = m.advanced;
    m_femPrecond = pick(m.advanced, "FEM Preconditioner", {"ILU", "ILU(1)", "Diagonal", "Multigrid", "None"}, &f.preconditioner);
    auto* it = intSpin(1, 1000, m.page);
    m.advanced->addRow("Max Nonlinear Iterations", it);
    m_bind.bind(it, &f.maxNonlinearIterations);
    auto* rel = UiKit::doubleSpin(0.05, 1.0, 0.05, 2, "", m.page);
    m.advanced->addRow("Relaxation Factor", rel);
    m_bind.bind(rel, &f.relaxationFactor);
    return m.page;
}

void NumericalSettingsModulePage::alignFdmToScheme() {
    auto& f = m_cfg.fdm;
    const QMap<QString, QPair<int, int>> orderAndStencil = {
        {"Central 4th-order", {4, 5}}, {"Central 6th-order", {6, 7}}, {"WENO-5", {5, 5}}, {"TENO-6", {6, 6}}};
    const auto v = orderAndStencil.value(f.finiteDifferenceScheme, {f.spatialAccuracyOrder, f.stencilWidth});
    f.spatialAccuracyOrder = v.first;
    f.stencilWidth = v.second;
}

QWidget* NumericalSettingsModulePage::buildFdm() {
    auto m = methodPage("Basic Settings: Finite Difference, OpenSBLI", this);
    auto& f = m_cfg.fdm;
    auto* grid = combo({"Uniform Cartesian", "Stretched Curvilinear", "Multi-block Structured"}, m.page);
    auto* cls = combo({"Central", "Upwind"}, m.page);
    m_fdmScheme = combo({"Central 4th-order", "Central 6th-order", "WENO-5", "TENO-6"}, m.page);
    m_fdmTime = combo({"RK3-TVD", "RK4-Classic", "Implicit Dual-Time"}, m.page);
    auto* filter = new QCheckBox("Shock-capturing filter", m.page);
    m.basic->addRow("Structured Grid", grid);
    m.basic->addRow("Scheme Class", cls);
    m.basic->addRow("FD Scheme", m_fdmScheme);
    m.basic->addRow("Time Integration", m_fdmTime);
    m.basic->addRow(filter);
    m_bind.bind(grid, &f.structuredGridConfig);
    m_bind.bind(cls, &f.schemeClass, [this]() {
        auto& c = m_cfg.fdm;
        if (c.finiteDifferenceScheme.startsWith("Central") != (c.schemeClass == "Central")) {
            c.finiteDifferenceScheme = c.schemeClass == "Central" ? "Central 4th-order" : "WENO-5";
            alignFdmToScheme();
        }
    });
    m_bind.bind(m_fdmScheme, &f.finiteDifferenceScheme, [this]() { alignFdmToScheme(); });
    m_bind.bind(m_fdmTime, &f.timeIntegrationScheme);
    m_bind.bind(filter, &f.shockCapturingFilter);

    auto* order = new QComboBox(m.page);
    for (int o : {2, 3, 4, 5, 6}) order->addItem(QString("Order %1").arg(o), o);
    auto* stencil = intSpin(3, 11, m.page);
    stencil->setSuffix(" points");
    m.advanced->addRow("Spatial Accuracy", order);
    m.advanced->addRow("Stencil Width", stencil);
    m_bind.bind(order, &f.spatialAccuracyOrder);
    m_bind.bind(stencil, &f.stencilWidth);
    return m.page;
}

void NumericalSettingsModulePage::loadFromProject(const CfdProject& project) {
    m_cfg = project.numericalSettings;
    m_bind.load();
    m_methodStack->setCurrentIndex(static_cast<int>(project.projectInfo.numericalMethod));
    auto support = [&](QComboBox* c, const QString& category) {
        UiKit::applySupport(c, [&](const QString& k) { return CapabilityRegistry::checkNumericalOption(category, k, project); });
    };
    support(m_temporal, "temporal");
    support(m_coupling, "coupling");
    support(m_uSolver, "velocitySolver");
    support(m_precond, "preconditioner");
    support(m_femSolver, "femSolver");
    support(m_femStab, "femStabilization");
    support(m_fdmScheme, "fdmScheme");
    support(m_fdmTime, "fdmTime");
    m_fvmAdvanced->setRowVisible(m_pCorr, project.physics.simulationType == "transient");
    m_femAdvanced->setRowVisible(m_femPrecond, !m_cfg.fem.linearSolver.startsWith("MUMPS"));

    QStringList notes;
    for (const auto& i : ProjectValidator::validate(project).issues) {
        if (i.module == WorkflowModuleId::NumericalSettings) notes << i.message;
    }
    m_banner->setText(notes.join("\n"));
    m_banner->setVisible(!notes.isEmpty());
}

// ============================================================================
// 8. Solver Module
// ============================================================================
SolverModulePage::SolverModulePage(QWidget* parent)
    : ModulePageBase(parent), m_bind([this]() {
          m_cfg.processorCount = m_cfg.executionMode == "serial" ? 1 : std::max(2, m_cfg.processorCount);
          emit solverConfigUpdated(m_cfg);
      }) {
    auto* lay = pageLayout(this);

    auto* run = addSection(lay, "Execution", this);
    auto* rLay = new QVBoxLayout(run->body());
    rLay->setContentsMargins(6, 0, 6, 0);
    rLay->setSpacing(8);
    auto* top = new QHBoxLayout();
    m_engineLbl = new QLabel(this);
    m_engineLbl->setProperty("role", "heading");
    m_engineLbl->setWordWrap(true);
    m_statusLbl = new QLabel(this);
    top->addWidget(m_engineLbl, 1);
    top->addWidget(m_statusLbl, 0, Qt::AlignTop);
    rLay->addLayout(top);

    auto* grid = new QGridLayout();
    grid->setSpacing(6);
    auto* btnVal = iconButton("validate", "Validate Configuration", this);
    m_btnInit = iconButton("init", "Initialize", this);
    m_btnRun = new QPushButton(IconFactory::onAccent("run"), "Run (Sim)", this);
    m_btnRun->setProperty("role", "primary");
    m_btnPause = iconButton("pause", "Pause", this);
    m_btnResume = iconButton("resume", "Resume", this);
    m_btnStop = iconButton("stop", "Stop", this);
    m_btnRestart = iconButton("restart", "Restart (Sim)", this);
    grid->addWidget(btnVal, 0, 0, 1, 2);
    grid->addWidget(m_btnInit, 1, 0);
    grid->addWidget(m_btnRun, 1, 1);
    grid->addWidget(m_btnPause, 2, 0);
    grid->addWidget(m_btnResume, 2, 1);
    grid->addWidget(m_btnStop, 3, 0);
    grid->addWidget(m_btnRestart, 3, 1);
    rLay->addLayout(grid);
    rLay->addWidget(UiKit::banner("Simulated execution. Run validates the configuration and generates demonstration residuals; no CFD solver is executed.",
                                  "info", this));

    auto* form = UiKit::form(addSection(lay, "Stopping Criteria", this)->body());
    auto* maxIter = intSpin(1, 100000, this);
    auto* conv = UiKit::sciSpin(1e-12, 0.1, "", this);
    auto* writeInt = intSpin(1, 10000, this);
    form->addRow("Max Iterations", maxIter);
    form->addRow("Convergence Criteria", conv);
    form->addRow("Write Interval", writeInt);
    m_bind.bind(maxIter, &m_cfg.maxIterations);
    m_bind.bind(conv, &m_cfg.convergenceCriteria);
    m_bind.bind(writeInt, &m_cfg.outputWriteInterval);

    m_timeSection = addSection(lay, "Time Control", this);
    m_timeForm = UiKit::form(m_timeSection->body());
    auto* start = UiKit::sciSpin(0.0, 100000.0, "s", this);
    auto* end = UiKit::sciSpin(1e-9, 100000.0, "s", this);
    auto* dt = UiKit::sciSpin(1e-9, 100.0, "s", this);
    m_adaptive = new QCheckBox("Adaptive time-stepping", this);
    m_courant = UiKit::doubleSpin(0.01, 100.0, 0.1, 2, "", this);
    m_timeForm->addRow("Start Time", start);
    m_timeForm->addRow("End Time", end);
    m_timeForm->addRow("Time-Step Size", dt);
    m_timeForm->addRow(m_adaptive);
    m_timeForm->addRow("Max Courant Number", m_courant);
    m_bind.bind(start, &m_cfg.startTime);
    m_bind.bind(end, &m_cfg.endTime);
    m_bind.bind(dt, &m_cfg.timeStepSize);
    m_bind.bind(m_adaptive, &m_cfg.adaptiveTimeStepping);
    m_bind.bind(m_courant, &m_cfg.maxCourantNumber);

    auto* par = addSection(lay, "Parallel", this);
    m_parForm = UiKit::form(par->body());
    auto* mode = keyedCombo({{"serial", "Serial"}, {"parallel", "Parallel"}}, this);
    m_cores = intSpin(1, 512, this);
    m_decomp = combo({"scotch", "metis", "simple", "hierarchical"}, this);
    m_decompNote = new QLabel(this);
    m_decompNote->setProperty("role", "muted");
    m_decompNote->setWordWrap(true);
    m_parForm->addRow("Execution Mode", mode);
    m_parForm->addRow("Processor Cores", m_cores);
    m_parForm->addRow("Decomposition", m_decomp);
    m_parForm->addRow(m_decompNote);
    m_bind.bind(mode, &m_cfg.executionMode);
    m_bind.bind(m_cores, &m_cfg.processorCount);
    m_bind.bind(m_decomp, &m_cfg.decompositionMethod);
    lay->addStretch();
    UiKit::hardenInputs(this);

    connect(btnVal, &QPushButton::clicked, this, &SolverModulePage::validateRequested);
    connect(m_btnInit, &QPushButton::clicked, this, &SolverModulePage::initializeRequested);
    connect(m_btnRun, &QPushButton::clicked, this, &SolverModulePage::runRequested);
    connect(m_btnPause, &QPushButton::clicked, this, &SolverModulePage::pauseRequested);
    connect(m_btnResume, &QPushButton::clicked, this, &SolverModulePage::resumeRequested);
    connect(m_btnStop, &QPushButton::clicked, this, &SolverModulePage::stopRequested);
    connect(m_btnRestart, &QPushButton::clicked, this, &SolverModulePage::restartRequested);
}

void SolverModulePage::loadFromProject(const CfdProject& project) {
    const auto engine = project.projectInfo.solverEngine;
    const auto& caps = CapabilityRegistry::get(engine);
    m_engineLbl->setText(QString("%1 (%2), %3").arg(engineToString(engine), methodToString(project.projectInfo.numericalMethod),
                                                    project.physics.simulationType));
    m_cfg = project.solverConfig;
    m_bind.load();
    m_timeSection->setVisible(project.physics.simulationType == "transient");
    m_adaptive->setEnabled(caps.supportsAdaptiveTimeStepping || m_cfg.adaptiveTimeStepping);
    m_adaptive->setText(caps.supportsAdaptiveTimeStepping ? "Adaptive time-stepping"
                                                          : "Adaptive time-stepping (not available in " + engineToString(engine) + ")");
    m_timeForm->setRowVisible(m_courant, m_cfg.adaptiveTimeStepping);
    const bool parallel = m_cfg.executionMode == "parallel";
    m_parForm->setRowVisible(m_cores, parallel);
    m_parForm->setRowVisible(m_decomp, parallel && caps.supportsDecompositionMethods);
    m_parForm->setRowVisible(m_decompNote, parallel && !caps.supportsDecompositionMethods);
    m_decompNote->setText(engineToString(engine) + " partitions the domain itself; no decomposition method is needed here.");
}

void SolverModulePage::setRuntimeState(SolverRunStatus status, bool canRun) {
    const bool running = status == SolverRunStatus::Running, paused = status == SolverRunStatus::Paused;
    m_btnRun->setEnabled(canRun && !running);
    m_btnRestart->setEnabled(canRun);
    m_btnPause->setEnabled(running);
    m_btnResume->setEnabled(paused);
    m_btnStop->setEnabled(running || paused);
    m_btnInit->setEnabled(!running && !paused);
    m_btnRun->setToolTip(canRun ? QString() : "Fix the errors listed under Errors & Warnings first");
    QString st = "Idle", chip = "idle";
    if (running) { st = "Running"; chip = "busy"; }
    else if (paused) { st = "Paused"; chip = "warn"; }
    else if (status == SolverRunStatus::Completed) { st = "Completed"; chip = "ok"; }
    else if (status == SolverRunStatus::Stopped) { st = "Stopped"; chip = "warn"; }
    else if (status == SolverRunStatus::Failed) { st = "Failed"; chip = "error"; }
    UiKit::setStyleProperty(m_statusLbl, "chip", chip);
    m_statusLbl->setText(st + " (simulated)");
}

// ============================================================================
// 9. Results Module
// ============================================================================
ResultsModulePage::ResultsModulePage(QWidget* parent)
    : ModulePageBase(parent), m_bind([this]() { emit resultsUpdated(m_cfg); }) {
    auto* lay = pageLayout(this);

    auto* form = UiKit::form(addSection(lay, "Scalar Field", this)->body());
    auto* var = new QComboBox(this);
    for (const auto& m : resultVariablesMeta()) var->addItem(QString("%1 [%2]").arg(m.label, m.unit), m.key);
    auto* cmap = new QComboBox(this);
    cmap->setIconSize(QSize(56, 12));
    for (const QString& name : {QString("Jet"), QString("Viridis"), QString("Plasma"), QString("Coolwarm"), QString("Turbo")}) {
        QImage ramp(56, 12, QImage::Format_RGB32);
        for (int x = 0; x < ramp.width(); ++x) {
            const auto rgb = sampleColorMap(name, x / double(ramp.width() - 1));
            for (int y = 0; y < ramp.height(); ++y) ramp.setPixelColor(x, y, QColor::fromRgbF(rgb[0], rgb[1], rgb[2]));
        }
        cmap->addItem(QIcon(QPixmap::fromImage(ramp)), name);
    }
    auto* levels = intSpin(2, 64, this);
    m_timeStep = new QComboBox(this);
    auto* autoScale = new QCheckBox("Automatic min/max scaling", this);
    m_minV = UiKit::doubleSpin(-1e6, 1e6, 0.1, 4, "", this);
    m_maxV = UiKit::doubleSpin(-1e6, 1e6, 0.1, 4, "", this);
    auto* opacity = UiKit::doubleSpin(0.05, 1.0, 0.05, 2, "", this);
    form->addRow("Variable", var);
    form->addRow("Time Step", m_timeStep);
    form->addRow("Colour Map", cmap);
    form->addRow("Contour Levels", levels);
    form->addRow("Opacity", opacity);
    form->addRow(autoScale);
    form->addRow("Min Value", m_minV);
    form->addRow("Max Value", m_maxV);
    m_bind.bind(var, &m_cfg.selectedVariable);
    m_bind.bind(cmap, &m_cfg.colorMap);
    m_bind.bind(levels, &m_cfg.contourLevels);
    m_bind.bind(opacity, &m_cfg.opacity);
    m_bind.bind(autoScale, &m_cfg.autoScale, [this]() {
        // Manual scaling starts from the range currently on screen
        const auto meta = metaForVariable(m_cfg.selectedVariable);
        m_cfg.minValue = meta.defaultMin;
        m_cfg.maxValue = meta.defaultMax;
    });
    m_bind.bind(m_minV, &m_cfg.minValue);
    m_bind.bind(m_maxV, &m_cfg.maxValue);

    auto* dGrid = new QGridLayout(addSection(lay, "Displayers", this)->body());
    dGrid->setContentsMargins(6, 0, 6, 0);
    dGrid->setVerticalSpacing(7);
    int cell = 0;
    auto toggle = [&](const QString& text, bool* field) {
        auto* c = new QCheckBox(text, this);
        dGrid->addWidget(c, cell / 2, cell % 2);
        ++cell;
        m_bind.bind(c, field);
    };
    toggle("Surface", &m_cfg.showSurface);
    toggle("Scalar contours", &m_cfg.showScalarContours);
    toggle("Vector plot", &m_cfg.showVectorPlot);
    toggle("Streamlines", &m_cfg.showStreamlines);
    toggle("Mesh edges overlay", &m_cfg.showMeshOverlay);
    toggle("Colour legend", &m_cfg.showLegend);

    m_sliceForm = UiKit::form(addSection(lay, "Slice Plane", this)->body());
    auto* slice = new QCheckBox("Show slice plane", this);
    m_sliceAxis = combo({"X", "Y", "Z"}, this);
    m_slicePos = UiKit::doubleSpin(0.0, 1.0, 0.05, 2, "", this);
    m_sliceForm->addRow(slice);
    m_sliceForm->addRow("Normal Axis", m_sliceAxis);
    m_sliceForm->addRow("Position (0–1)", m_slicePos);
    m_bind.bind(slice, &m_cfg.showSlicePlane);
    m_bind.bind(m_sliceAxis, &m_cfg.slicePlaneAxis);
    m_bind.bind(m_slicePos, &m_cfg.slicePlanePosition);

    m_isoForm = UiKit::form(addSection(lay, "Iso-Surface", this)->body());
    auto* iso = new QCheckBox("Show iso-surface", this);
    m_iso = UiKit::doubleSpin(0.0, 1.0, 0.02, 3, "", this);
    m_isoForm->addRow(iso);
    m_isoForm->addRow("Iso Level (0–1)", m_iso);
    m_bind.bind(iso, &m_cfg.showIsoSurface);
    m_bind.bind(m_iso, &m_cfg.isoValueNormalized);

    m_probeForm = UiKit::form(addSection(lay, "Probe", this)->body());
    auto* probe = new QCheckBox("Show probe point", this);
    m_px = UiKit::doubleSpin(-2.0, 2.0, 0.05, 3, "m", this);
    m_py = UiKit::doubleSpin(-0.6, 0.6, 0.02, 3, "m", this);
    m_pz = UiKit::doubleSpin(-0.5, 0.5, 0.02, 3, "m", this);
    m_probeForm->addRow(probe);
    m_probeForm->addRow("Probe X", m_px);
    m_probeForm->addRow("Probe Y", m_py);
    m_probeForm->addRow("Probe Z", m_pz);
    m_bind.bind(probe, &m_cfg.probeEnabled);
    m_bind.bind(m_px, &m_cfg.probePoint[0]);
    m_bind.bind(m_py, &m_cfg.probePoint[1]);
    m_bind.bind(m_pz, &m_cfg.probePoint[2]);

    auto* rep = addSection(lay, "Engineering Reports (Demo)", this);
    auto* oLay = new QVBoxLayout(rep->body());
    oLay->setContentsMargins(0, 0, 0, 0);
    m_stats = new KeyValueGrid(this);
    m_outputs = new KeyValueGrid(this);
    oLay->addWidget(m_stats);
    oLay->addWidget(m_outputs);

    auto* exp = addSection(lay, "Export", this);
    auto* eGrid = new QGridLayout(exp->body());
    eGrid->setContentsMargins(6, 0, 6, 0);
    eGrid->setSpacing(6);
    auto* btnCsv = iconButton("csv", "Reports CSV", this);
    auto* btnPlot = iconButton("plot", "Plot Image", this);
    auto* btnShot = iconButton("camera", "Screenshot", this);
    auto* btnJson = iconButton("export", "JSON Config", this);
    auto* btnCgns = new QPushButton("CGNS: Backend Required", this);
    auto* btnVtk = new QPushButton("VTK: Backend Required", this);
    btnCgns->setEnabled(false);
    btnVtk->setEnabled(false);
    eGrid->addWidget(btnCsv, 0, 0);
    eGrid->addWidget(btnPlot, 0, 1);
    eGrid->addWidget(btnShot, 1, 0);
    eGrid->addWidget(btnJson, 1, 1);
    eGrid->addWidget(btnCgns, 2, 0);
    eGrid->addWidget(btnVtk, 2, 1);

    lay->addWidget(UiKit::banner("Demonstration post-processing. Fields and reports are predefined demonstration data, not calculated by a CFD solver.",
                                 "warn", this));
    lay->addStretch();
    UiKit::hardenInputs(this);

    connect(m_timeStep, &QComboBox::activated, this, [this](int i) {
        m_cfg.timeStepIndex = i;
        emit resultsUpdated(m_cfg);
    });
    connect(btnCsv, &QPushButton::clicked, this, &ResultsModulePage::exportCsvRequested);
    connect(btnPlot, &QPushButton::clicked, this, &ResultsModulePage::exportPlotRequested);
    connect(btnShot, &QPushButton::clicked, this, &ResultsModulePage::screenshotRequested);
    connect(btnJson, &QPushButton::clicked, this, &ResultsModulePage::exportJsonRequested);
}

void ResultsModulePage::loadFromProject(const CfdProject& project) {
    m_cfg = project.resultsConfig;
    m_timeStep->clear();
    for (int i = 0; i < m_cfg.availableTimeSteps.size(); ++i) {
        m_timeStep->addItem(QString("%1: t = %2 s").arg(i + 1).arg(m_cfg.availableTimeSteps[i], 0, 'f', 2));
    }
    m_timeStep->setCurrentIndex(m_cfg.timeStepIndex);
    m_bind.load();
    m_minV->setEnabled(!m_cfg.autoScale);
    m_maxV->setEnabled(!m_cfg.autoScale);
    m_sliceForm->setRowVisible(m_sliceAxis, m_cfg.showSlicePlane);
    m_sliceForm->setRowVisible(m_slicePos, m_cfg.showSlicePlane);
    m_isoForm->setRowVisible(m_iso, m_cfg.showIsoSurface);
    for (auto* w : {m_px, m_py, m_pz}) m_probeForm->setRowVisible(w, m_cfg.probeEnabled);

    const auto meta = metaForVariable(m_cfg.selectedVariable);
    const QString unit = meta.unit == "-" ? QString() : " " + meta.unit;
    if (project.mesh.loaded) {
        const auto s = DemoScene::fieldStats(project.mesh.sampleGeometryType, m_cfg.selectedVariable, m_cfg.timeStepIndex);
        m_stats->setRows({{"Field", meta.label},
                          {"Minimum", QString::number(s.min, 'g', 6) + unit},
                          {"Maximum", QString::number(s.max, 'g', 6) + unit},
                          {"Average", QString::number(s.avg, 'g', 6) + unit}});
    } else {
        m_stats->setRows({{"Field", "No mesh loaded"}});
    }
    const auto& o = project.engineeringOutputs;
    m_outputs->setRows({
        {"Mass flow rate", QString("%1 kg/s").arg(o.massFlowRate)},
        {"Pressure drop", QString("%1 Pa").arg(o.pressureDrop)},
        {"Lift coefficient", QString::number(o.liftCoefficient)},
        {"Drag coefficient", QString::number(o.dragCoefficient)},
        {"Force X / Y", QString("%1 / %2 N").arg(o.forceX).arg(o.forceY)},
        {"Moment Z", QString("%1 N·m").arg(o.momentZ)},
        {"Heat transfer rate", QString("%1 W").arg(o.heatTransferRate)},
    });
}

// ============================================================================
// 10. Verification & Validation Module
// ============================================================================
VerificationModulePage::VerificationModulePage(QWidget* parent) : ModulePageBase(parent) {
    auto* lay = pageLayout(this);

    auto* cases = addSection(lay, "Benchmark Cases", this);
    auto* tLay = new QVBoxLayout(cases->body());
    tLay->setContentsMargins(6, 0, 6, 0);
    m_filter = keyedCombo({{"all", "All Methods"}, {"FVM", "FVM"}, {"FEM", "FEM"}, {"FDM", "FDM"}}, this);
    auto* fForm = UiKit::form();
    fForm->setContentsMargins(0, 0, 0, 0);
    fForm->addRow("Show Method", m_filter);
    tLay->addLayout(fForm);
    m_table = new QTableWidget(0, 8, this);
    m_table->setHorizontalHeaderLabels({"Benchmark", "Method", "Reference Quantity", "Reference", "Simulation", "Error", "Tolerance", "Status"});
    UiKit::prepareTable(m_table);
    m_table->horizontalHeader()->setStretchLastSection(true);
    tLay->addWidget(m_table);

    auto* detail = addSection(lay, "Profile Comparison", this);
    auto* dLay = new QVBoxLayout(detail->body());
    dLay->setContentsMargins(6, 0, 6, 0);
    m_chart = new BenchmarkChartWidget(this);
    dLay->addWidget(m_chart);
    m_details = new KeyValueGrid(this);
    m_details->layout()->setContentsMargins(0, 0, 0, 0);
    dLay->addWidget(m_details);
    auto* tForm = UiKit::form();
    tForm->setContentsMargins(0, 0, 0, 0);
    m_tolerance = UiKit::doubleSpin(0.01, 100.0, 0.5, 2, "%", this);
    tForm->addRow("Acceptance Tolerance", m_tolerance);
    dLay->addLayout(tForm);

    lay->addWidget(UiKit::banner("Demonstration benchmarks. Values and statuses are demonstration data and do not represent actual numerical verification or project acceptance.",
                                 "warn", this));
    lay->addStretch();
    UiKit::hardenInputs(this);

    connect(m_table, &QTableWidget::cellClicked, this, [this](int row, int) {
        if (row >= 0 && row < m_benchmarks.size()) selectBenchmark(m_benchmarks[row].id);
    });
    connect(m_filter, &QComboBox::currentIndexChanged, this, [this]() {
        const QString m = m_filter->currentData().toString();
        for (int i = 0; i < m_benchmarks.size(); ++i) {
            m_table->setRowHidden(i, m != "all" && methodToString(m_benchmarks[i].numericalMethod) != m);
        }
    });
    connect(m_tolerance, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        if (!m_loading) emit toleranceEdited(m_activeId, v);
    });
}

void VerificationModulePage::selectBenchmark(const QString& benchmarkId) {
    for (int i = 0; i < m_benchmarks.size(); ++i) {
        const auto& b = m_benchmarks[i];
        if (b.id != benchmarkId) continue;
        m_activeId = benchmarkId;
        m_table->selectRow(i);
        m_chart->setBenchmark(b);
        m_details->setRows({
            {"Case", b.description},
            {"Quantity", b.unit == "-" ? b.referenceQuantity : QString("%1 (%2)").arg(b.referenceQuantity, b.unit)},
        });
        m_loading = true;
        m_tolerance->setValue(b.acceptanceTolerancePercent);
        m_loading = false;
    }
}

void VerificationModulePage::loadFromProject(const CfdProject& project) {
    m_benchmarks = project.benchmarks;
    m_table->setRowCount(m_benchmarks.size());
    bool known = false;
    for (int i = 0; i < m_benchmarks.size(); ++i) {
        const auto& b = m_benchmarks[i];
        known = known || b.id == m_activeId;
        const double errPct = (b.referenceValue != 0.0)
                                  ? std::abs(b.simulationValue - b.referenceValue) / std::abs(b.referenceValue) * 100.0
                                  : 0.0;
        const bool pass = errPct <= b.acceptanceTolerancePercent;
        auto* name = new QTableWidgetItem(b.name);
        name->setToolTip(b.description);
        m_table->setItem(i, 0, name);
        m_table->setItem(i, 1, new QTableWidgetItem(methodToString(b.numericalMethod)));
        m_table->setItem(i, 2, new QTableWidgetItem(b.unit == "-" ? b.referenceQuantity : QString("%1 (%2)").arg(b.referenceQuantity, b.unit)));
        m_table->setItem(i, 3, new QTableWidgetItem(QString::number(b.referenceValue)));
        m_table->setItem(i, 4, new QTableWidgetItem(QString::number(b.simulationValue)));
        m_table->setItem(i, 5, new QTableWidgetItem(QString::number(errPct, 'f', 2) + " %"));
        m_table->setItem(i, 6, new QTableWidgetItem(QString("± %1 %").arg(b.acceptanceTolerancePercent)));
        m_table->setItem(i, 7, new QTableWidgetItem(IconFactory::icon(pass ? "ok" : "error"), pass ? "PASS (DEMO)" : "FAIL (DEMO)"));
    }
    m_table->resizeColumnsToContents();
    m_table->setColumnWidth(0, 170);
    UiKit::fitTableHeight(m_table, 7);
    m_table->setFixedHeight(m_table->height() + 12); // room for the horizontal scroll bar
    if (!known) m_activeId = m_benchmarks.isEmpty() ? QString() : m_benchmarks.first().id;
    selectBenchmark(m_activeId);
}

} // namespace nstl::cfd
