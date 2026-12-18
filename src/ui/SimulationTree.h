#pragma once

#include "core/CfdTypes.h"
#include "core/Validation.h"
#include <QTreeWidget>

namespace nstl::cfd {

// Simulation object tree: the ten workflow modules with the live objects of the
// active project below them (patches, regions, models, displayers, benchmarks).
class SimulationTree final : public QTreeWidget {
    Q_OBJECT
public:
    explicit SimulationTree(QWidget* parent = nullptr);

    void refresh(const CfdProject& project, const ValidationSummary& validation);
    void selectModule(WorkflowModuleId module);
    void selectPatch(const QString& patchId);   // moves between patches of the current module only
    void setFilter(const QString& text);
    static QString moduleIcon(WorkflowModuleId module);

signals:
    // kind: "module", "patch", "region", "material", "benchmark" or "item"
    void nodeSelected(nstl::cfd::WorkflowModuleId module, const QString& kind, const QString& id);
    void regionVisibilityToggled(const QString& regionId);
    void displayerToggled(const QString& displayerId, bool on);

private:
    struct Node {
        QString icon;
        QString text;
        QString detail;
        QString kind;
        QString id;
        int check = -1; // -1 none, 0 off, 1 on
    };
    QVector<Node> childrenFor(WorkflowModuleId module, const CfdProject& project) const;
    void applyNode(QTreeWidgetItem* item, WorkflowModuleId module, const Node& node);
    void applyFilter();

    QString m_filter;
};

} // namespace nstl::cfd
