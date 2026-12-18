#include "SimulationTree.h"
#include "IconFactory.h"
#include "Theme.h"
#include "WorkflowModules.h"
#include "viewport/ColorMaps.h"
#include <QMenu>
#include <QPainter>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QTimer>

namespace nstl::cfd {

namespace {
enum Roles { ModuleRole = Qt::UserRole, KindRole, IdRole, DetailRole, StatusRole };
constexpr int kModuleCount = 10;

// Paints the value of a node right-aligned in muted text, and the module status icon.
class TreeDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        const auto& c = Theme::colors();
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        const QString status = index.data(StatusRole).toString();
        const QString detail = index.data(DetailRole).toString();

        int reserved = status.isEmpty() ? 8 : 28;
        const int nameW = opt.fontMetrics.horizontalAdvance(opt.text) + 30 + (opt.features & QStyleOptionViewItem::HasCheckIndicator ? 20 : 0);
        const int free = std::max(0, option.rect.width() - reserved - nameW - 10);
        const QString shown = detail.isEmpty() || free < 30 ? QString() : opt.fontMetrics.elidedText(detail, Qt::ElideRight, free);

        QStyledItemDelegate::paint(p, option, index);
        if (!shown.isEmpty()) {
            p->setPen(c.muted);
            p->setFont(opt.font);
            p->drawText(option.rect.adjusted(0, 0, -reserved, 0), Qt::AlignRight | Qt::AlignVCenter, shown);
        }
        if (!status.isEmpty()) {
            const QRect r(option.rect.right() - 22, option.rect.center().y() - 7, 15, 15);
            IconFactory::icon(status).paint(p, r);
        }
    }
};

QString statusIcon(ModuleStatus s) {
    switch (s) {
        case ModuleStatus::Completed: return "ok";
        case ModuleStatus::InProgress: return "busy";
        case ModuleStatus::Warning: return "warning";
        case ModuleStatus::Error: return "error";
        case ModuleStatus::NotConfigured: return "pending";
    }
    return "pending";
}

QString statusText(ModuleStatus s) {
    switch (s) {
        case ModuleStatus::Completed: return "Complete";
        case ModuleStatus::InProgress: return "In progress";
        case ModuleStatus::Warning: return "Has warnings";
        case ModuleStatus::Error: return "Has errors";
        case ModuleStatus::NotConfigured: return "Not configured";
    }
    return {};
}

QString num(double v) { return QString::number(v, 'g', 6); }
} // namespace

SimulationTree::SimulationTree(QWidget* parent) : QTreeWidget(parent) {
    setItemDelegate(new TreeDelegate(this));
    setContextMenuPolicy(Qt::CustomContextMenu);

    // Queued: the handlers refresh this tree, which must not happen inside its own event handling.
    connect(this, &QTreeWidget::itemSelectionChanged, this, [this]() {
        const auto sel = selectedItems();
        if (sel.isEmpty()) return;
        const auto* it = sel.first();
        emit nodeSelected(static_cast<WorkflowModuleId>(it->data(0, ModuleRole).toInt()),
                          it->data(0, KindRole).toString(), it->data(0, IdRole).toString());
    }, Qt::QueuedConnection);

    connect(this, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* it, int) {
        const QString kind = it->data(0, KindRole).toString();
        const QString id = it->data(0, IdRole).toString();
        const bool on = it->checkState(0) == Qt::Checked;
        QTimer::singleShot(0, this, [this, kind, id, on]() {
            if (kind == "region") emit regionVisibilityToggled(id);
            else if (kind == "displayer") emit displayerToggled(id, on);
        });
    });

    connect(this, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QMenu menu(this);
        if (auto* it = itemAt(pos); it && it->data(0, KindRole).toString() == "region") {
            menu.addAction(it->checkState(0) == Qt::Checked ? "Hide Region" : "Show Region", this, [it]() {
                it->setCheckState(0, it->checkState(0) == Qt::Checked ? Qt::Unchecked : Qt::Checked);
            });
            menu.addSeparator();
        }
        menu.addAction("Expand All", this, &QTreeWidget::expandAll);
        menu.addAction("Collapse All", this, &QTreeWidget::collapseAll);
        menu.exec(viewport()->mapToGlobal(pos));
    });
}

QString SimulationTree::moduleIcon(WorkflowModuleId module) {
    switch (module) {
        case WorkflowModuleId::Project: return "project";
        case WorkflowModuleId::Mesh: return "mesh";
        case WorkflowModuleId::Physics: return "physics";
        case WorkflowModuleId::Materials: return "materials";
        case WorkflowModuleId::BoundaryConditions: return "boundary";
        case WorkflowModuleId::InitialConditions: return "initial";
        case WorkflowModuleId::NumericalSettings: return "numerics";
        case WorkflowModuleId::Solver: return "solver";
        case WorkflowModuleId::Results: return "results";
        case WorkflowModuleId::Verification: return "verify";
    }
    return "item";
}

QVector<SimulationTree::Node> SimulationTree::childrenFor(WorkflowModuleId module, const CfdProject& p) const {
    QVector<Node> n;
    auto item = [&](const QString& text, const QString& detail) { n.push_back({"item", text, detail, "item", text, -1}); };

    switch (module) {
        case WorkflowModuleId::Project:
            item("Method", methodToString(p.projectInfo.numericalMethod));
            item("Engine", engineToString(p.projectInfo.solverEngine));
            item("Type", p.projectInfo.simulationCategory);
            break;
        case WorkflowModuleId::Mesh:
            for (const auto& r : p.mesh.regions) n.push_back({"region", r.name, r.type, "region", r.id, r.visible ? 1 : 0});
            for (const auto& pt : p.mesh.patches) n.push_back({"patch", pt.name, pt.category, "patch", pt.id, -1});
            break;
        case WorkflowModuleId::Physics: {
            const auto& ph = p.physics;
            item("Time", ph.simulationType == "steady" ? "Steady" : "Transient");
            item("Flow", ph.flowType == "compressible" ? "Compressible" : "Incompressible");
            item("Regime", ph.flowRegime == "turbulent" ? ph.turbulenceFamily + ", " + (ph.turbulenceFamily == "LES" ? ph.lesModel : ph.ransModel)
                                                        : QString("Laminar"));
            item("Energy", !ph.heatTransferEnabled ? "Off" : (ph.heatTransferMode == "conjugate" ? "Conjugate (CHT)" : "Fluid"));
            item("Phases", ph.multiphaseMode == "single" ? QString("Single") : QString("%1, %2 phases").arg(ph.multiphaseMode == "vof" ? "VOF" : "Eulerian").arg(ph.phases.size()));
            item("Gravity", ph.gravityEnabled ? QString("[%1, %2, %3] m/s²").arg(num(ph.gravityX), num(ph.gravityY), num(ph.gravityZ)) : QString("Off"));
            break;
        }
        case WorkflowModuleId::Materials:
            for (const auto& r : p.mesh.regions) {
                QString mat = "Unassigned";
                for (const auto& m : p.materials) if (m.id == r.materialId) mat = m.name;
                n.push_back({"region", r.name, mat, "material", r.materialId + "|" + r.id, -1});
            }
            break;
        case WorkflowModuleId::BoundaryConditions:
            for (const auto& pt : p.mesh.patches) {
                const auto bc = p.boundaryConditions.value(pt.id);
                n.push_back({"patch", pt.name, bc.assigned ? BoundaryConditionsModulePage::typeLabel(bc.type) : "Unassigned", "patch", pt.id, -1});
            }
            break;
        case WorkflowModuleId::InitialConditions: {
            const auto& u = p.initialConditions.uniform;
            item("Velocity", QString("[%1, %2, %3] m/s").arg(num(u.velocityX), num(u.velocityY), num(u.velocityZ)));
            item("Pressure", num(u.pressure) + " Pa");
            item("Temperature", num(u.temperature) + " K");
            item("Mode", p.initialConditions.mode == "region" ? "Region-based" : "Uniform");
            break;
        }
        case WorkflowModuleId::NumericalSettings: {
            const auto& s = p.numericalSettings;
            if (p.projectInfo.numericalMethod == NumericalMethod::FVM) {
                item("Spatial", s.fvm.spatialScheme);
                item("Coupling", s.fvm.pressureVelocityCoupling);
            } else if (p.projectInfo.numericalMethod == NumericalMethod::FEM) {
                item("Elements", s.fem.elementOrder);
                item("Linear solver", s.fem.linearSolver);
            } else {
                item("Scheme", s.fdm.finiteDifferenceScheme);
                item("Time", s.fdm.timeIntegrationScheme);
            }
            break;
        }
        case WorkflowModuleId::Solver:
            item("Max iterations", QString::number(p.solverConfig.maxIterations));
            item("Convergence", QString::number(p.solverConfig.convergenceCriteria, 'g', 3));
            item("Execution", p.solverConfig.executionMode == "parallel" ? QString("%1 cores").arg(p.solverConfig.processorCount) : QString("Serial"));
            break;
        case WorkflowModuleId::Results: {
            const auto& r = p.resultsConfig;
            n.push_back({"results", "Scalar contours", metaForVariable(r.selectedVariable).label, "displayer", "contours", r.showScalarContours});
            n.push_back({"results", "Vector plot", "", "displayer", "vectors", r.showVectorPlot});
            n.push_back({"results", "Streamlines", "", "displayer", "streamlines", r.showStreamlines});
            n.push_back({"results", "Mesh edges", "", "displayer", "edges", r.showMeshOverlay});
            n.push_back({"results", "Surface", "", "displayer", "surface", r.showSurface});
            n.push_back({"results", "Iso-surface", "", "displayer", "iso", r.showIsoSurface});
            n.push_back({"results", "Slice plane", r.slicePlaneAxis + " normal", "displayer", "slice", r.showSlicePlane});
            n.push_back({"results", "Probe point", "", "displayer", "probe", r.probeEnabled});
            break;
        }
        case WorkflowModuleId::Verification:
            for (const auto& b : p.benchmarks) n.push_back({"benchmark", b.name, methodToString(b.numericalMethod), "benchmark", b.id, -1});
            break;
    }
    return n;
}

void SimulationTree::applyNode(QTreeWidgetItem* item, WorkflowModuleId module, const Node& node) {
    if (item->data(0, KindRole).toString() != node.kind || item->icon(0).isNull()) item->setIcon(0, IconFactory::icon(node.icon));
    item->setText(0, node.text);
    item->setData(0, ModuleRole, static_cast<int>(module));
    item->setData(0, KindRole, node.kind);
    item->setData(0, IdRole, node.id);
    item->setData(0, DetailRole, node.detail);
    item->setToolTip(0, node.detail.isEmpty() ? node.text : node.text + ": " + node.detail);
    if (node.check >= 0) {
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(0, node.check ? Qt::Checked : Qt::Unchecked);
    } else {
        item->setFlags(item->flags() & ~Qt::ItemIsUserCheckable);
        item->setData(0, Qt::CheckStateRole, QVariant());
    }
}

void SimulationTree::refresh(const CfdProject& project, const ValidationSummary& validation) {
    const QSignalBlocker block(this);
    while (topLevelItemCount() < kModuleCount) addTopLevelItem(new QTreeWidgetItem());

    for (int i = 0; i < kModuleCount; ++i) {
        const auto id = static_cast<WorkflowModuleId>(i);
        auto* top = topLevelItem(i);
        applyNode(top, id, {moduleIcon(id), ProjectValidator::moduleTitle(id), "", "module", "", -1});
        const auto st = validation.moduleStatuses.value(id);
        top->setData(0, StatusRole, statusIcon(st));
        top->setToolTip(0, statusText(st));

        // Reuse items in place so expansion, scroll position and selection survive a refresh.
        const auto nodes = childrenFor(id, project);
        while (top->childCount() > nodes.size()) delete top->child(top->childCount() - 1);
        while (top->childCount() < nodes.size()) new QTreeWidgetItem(top);
        for (int k = 0; k < nodes.size(); ++k) applyNode(top->child(k), id, nodes[k]);
    }
    applyFilter();
    viewport()->update();
}

void SimulationTree::selectModule(WorkflowModuleId module) {
    auto* top = topLevelItem(static_cast<int>(module));
    if (!top) return;
    const QSignalBlocker block(this);
    auto* cur = currentItem();
    if (!cur || (cur != top && cur->parent() != top)) setCurrentItem(top);
}

void SimulationTree::selectPatch(const QString& patchId) {
    auto* cur = currentItem();
    if (!cur || cur->data(0, KindRole).toString() != "patch") return;
    auto* top = cur->parent();
    const QSignalBlocker block(this);
    for (int i = 0; top && i < top->childCount(); ++i) {
        auto* ch = top->child(i);
        if (ch->data(0, KindRole).toString() == "patch" && ch->data(0, IdRole).toString() == patchId) setCurrentItem(ch);
    }
    viewport()->update();
}

void SimulationTree::setFilter(const QString& text) {
    m_filter = text.trimmed();
    applyFilter();
}

void SimulationTree::applyFilter() {
    for (int i = 0; i < topLevelItemCount(); ++i) {
        auto* top = topLevelItem(i);
        const bool topHit = m_filter.isEmpty() || top->text(0).contains(m_filter, Qt::CaseInsensitive);
        bool anyChild = false;
        for (int k = 0; k < top->childCount(); ++k) {
            auto* ch = top->child(k);
            const bool hit = topHit || ch->text(0).contains(m_filter, Qt::CaseInsensitive) ||
                             ch->data(0, DetailRole).toString().contains(m_filter, Qt::CaseInsensitive);
            ch->setHidden(!hit);
            anyChild = anyChild || hit;
        }
        top->setHidden(!topHit && !anyChild);
        if (!m_filter.isEmpty() && anyChild && !topHit) top->setExpanded(true);
    }
}

} // namespace nstl::cfd
