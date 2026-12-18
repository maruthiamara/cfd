#pragma once

#include "core/CfdTypes.h"
#include "BenchmarkChartWidget.h"
#include "FormBinder.h"
#include "UiKit.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTimer>
#include <QWidget>

namespace nstl::cfd {

class ModulePageBase : public QWidget {
    Q_OBJECT
public:
    explicit ModulePageBase(QWidget* parent = nullptr) : QWidget(parent) {}
    virtual void loadFromProject(const CfdProject& project) = 0;

signals:
    void projectModified();
    void logMessage(const QString& level, const QString& source, const QString& msg);
};

class ProjectModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit ProjectModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;
    void setSavedProjects(const QVector<CfdProject>& projects, const QString& activeId);
    void flushPendingEdits(); // commits typed name/description before the project changes

signals:
    void newProjectRequested();
    void openProjectRequested(const QString& id);
    void duplicateProjectRequested(const QString& id);
    void renameProjectRequested(const QString& id, const QString& name);
    void deleteProjectRequested(const QString& id);
    void exportJsonRequested();
    void importJsonRequested();
    void projectInfoEdited(const ProjectInfo& info);

private:
    void emitInfo();
    bool m_loading = false;
    QTimer* m_textCommit = nullptr; // groups typing into one undo step
    QPushButton* m_btnDelete = nullptr;
    QLineEdit* m_name = nullptr;
    QPlainTextEdit* m_desc = nullptr;
    QComboBox* m_method = nullptr;
    QLineEdit* m_engine = nullptr;
    QComboBox* m_category = nullptr;
    QComboBox* m_units = nullptr;
    QListWidget* m_savedList = nullptr;
    KeyValueGrid* m_dates = nullptr;
};

class MeshModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit MeshModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;

signals:
    void meshReplaced(const MeshInfo& mesh);
    void checkMeshRequested();
    void patchSelected(const QString& patchId);
    void regionVisibilityToggled(const QString& regionId);

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void handleFile(const QString& path);
    QString m_rejectedFile;
    NumericalMethod m_currentMethod = NumericalMethod::FVM;
    QLabel* m_dropLabel = nullptr;
    QLabel* m_warningBanner = nullptr;
    KeyValueGrid* m_stats = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QWidget* m_loadedBlock = nullptr;
    QListWidget* m_regionsList = nullptr;
    QListWidget* m_patchesList = nullptr;
    KeyValueGrid* m_quality = nullptr;
    KeyValueGrid* m_compat = nullptr;
    QLabel* m_qualityChip = nullptr;
};

class PhysicsModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit PhysicsModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;

signals:
    void physicsEdited(const PhysicsConfig& physics);

private:
    void commit();
    void fillPhaseTable();
    FormBinder m_bind;
    bool m_loading = false;
    PhysicsConfig m_cfg;
    QVector<MaterialProperties> m_materials;
    QLabel* m_capBanner = nullptr;
    QComboBox *m_simType, *m_flowType, *m_flowRegime, *m_turbFamily, *m_ransModel, *m_lesModel, *m_htMode, *m_mpMode;
    CollapsibleSection *m_turbGroup, *m_turbAdvanced;
    QFormLayout *m_turbForm, *m_coefForm, *m_heatForm, *m_gravForm;
    QVector<QPair<QWidget*, std::function<bool(const PhysicsConfig&)>>> m_coefs;
    QCheckBox *m_htEnable, *m_energy, *m_gravEnable;
    QDoubleSpinBox *m_gravX, *m_gravY, *m_gravZ;
    QLabel* m_gravMag;
    QTableWidget* m_phaseTable;
    QPushButton *m_addPhase, *m_removePhase;
};

class MaterialsModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit MaterialsModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;
    void selectMaterial(const QString& materialId);

signals:
    void materialUpserted(const MaterialProperties& mat);
    void regionMaterialAssigned(const QString& regionId, const QString& materialId);

private:
    void showMaterial(int index);
    FormBinder m_bind;
    bool m_loading = false;
    bool m_selectNewest = false;
    MaterialProperties m_mat;
    QVector<MaterialProperties> m_materials;
    QComboBox *m_matCombo, *m_cat, *m_law;
    QTableWidget* m_regionTable;
    QLineEdit* m_name;
    QFormLayout *m_form, *m_tempForm;
    CollapsibleSection* m_tempSection;
    QDoubleSpinBox *m_rho, *m_mu, *m_nu, *m_cp, *m_k, *m_mw, *m_gas, *m_gamma, *m_suth, *m_exponent;
    QCheckBox* m_tempDep;
};

class BoundaryConditionsModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit BoundaryConditionsModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;
    void selectPatch(const QString& patchId);
    static QString typeLabel(const QString& typeKey);

signals:
    void patchSelected(const QString& patchId);
    void bcUpdated(const QString& patchId, const BoundaryConditionEntry& bc);

private:
    void loadPatchForm(const QString& patchId);
    FormBinder m_bind;
    CfdProject m_proj;
    BoundaryConditionEntry m_bc;
    QString m_activePatchId;
    QTableWidget* m_table;
    QLabel *m_patchTitle, *m_noParams;
    QFormLayout* m_form;
    QComboBox *m_type, *m_velSpec, *m_turbSpec;
    QDoubleSpinBox *m_velMag, *m_ux, *m_uy, *m_uz, *m_press, *m_temp, *m_massFlow, *m_heatFlux;
    QDoubleSpinBox *m_turbI, *m_turbL, *m_k, *m_eps, *m_omega, *m_alpha;
};

class InitialConditionsModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit InitialConditionsModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;

signals:
    void icUpdated(const InitialConditionsConfig& ic);
    void icResetRequested();

private:
    void loadFields();
    bool editingRegion() const;
    FormBinder m_modeBind;
    FormBinder m_bind;
    bool m_loading = false;
    CfdProject m_proj;
    InitialConditionsConfig m_ic;
    FieldValues m_field;
    QFormLayout *m_modeForm, *m_form;
    QComboBox *m_mode, *m_region;
    QDoubleSpinBox *m_ux, *m_uy, *m_uz, *m_p, *m_t, *m_rho, *m_k, *m_eps, *m_omega, *m_alpha;
};

class NumericalSettingsModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit NumericalSettingsModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;

signals:
    void numericalUpdated(const NumericalSettingsConfig& cfg);

private:
    QWidget* buildFvm();
    QWidget* buildFem();
    QWidget* buildFdm();
    void alignFdmToScheme();
    FormBinder m_bind;
    NumericalSettingsConfig m_cfg;
    QStackedWidget* m_methodStack;
    QLabel* m_banner;
    QFormLayout *m_fvmAdvanced, *m_femAdvanced;
    QComboBox *m_temporal, *m_coupling, *m_uSolver, *m_precond;
    QSpinBox* m_pCorr;
    QComboBox *m_femSolver, *m_femStab, *m_femPrecond;
    QComboBox *m_fdmScheme, *m_fdmTime;
};

class SolverModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit SolverModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;
    void setRuntimeState(SolverRunStatus status, bool canRun);

signals:
    void solverConfigUpdated(const SolverConfig& cfg);
    void validateRequested();
    void initializeRequested();
    void runRequested();
    void pauseRequested();
    void resumeRequested();
    void stopRequested();
    void restartRequested();

private:
    FormBinder m_bind;
    SolverConfig m_cfg;
    QLabel *m_engineLbl, *m_statusLbl, *m_decompNote;
    CollapsibleSection* m_timeSection;
    QFormLayout *m_timeForm, *m_parForm;
    QCheckBox* m_adaptive;
    QDoubleSpinBox* m_courant;
    QSpinBox* m_cores;
    QComboBox* m_decomp;
    QPushButton *m_btnInit, *m_btnRun, *m_btnPause, *m_btnResume, *m_btnStop, *m_btnRestart;
};

class ResultsModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit ResultsModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;

signals:
    void resultsUpdated(const ResultsConfig& cfg);
    void exportCsvRequested();
    void exportPlotRequested();
    void screenshotRequested();
    void exportJsonRequested();

private:
    FormBinder m_bind;
    ResultsConfig m_cfg;
    QComboBox *m_timeStep, *m_sliceAxis;
    QDoubleSpinBox *m_minV, *m_maxV, *m_slicePos, *m_iso, *m_px, *m_py, *m_pz;
    QFormLayout *m_sliceForm, *m_isoForm, *m_probeForm;
    KeyValueGrid *m_stats, *m_outputs;
};

class VerificationModulePage final : public ModulePageBase {
    Q_OBJECT
public:
    explicit VerificationModulePage(QWidget* parent = nullptr);
    void loadFromProject(const CfdProject& project) override;
    void selectBenchmark(const QString& benchmarkId);

signals:
    void toleranceEdited(const QString& benchmarkId, double tolerancePercent);

private:
    bool m_loading = false;
    QVector<BenchmarkCase> m_benchmarks;
    QString m_activeId;
    QComboBox* m_filter;
    QTableWidget* m_table;
    BenchmarkChartWidget* m_chart;
    KeyValueGrid* m_details;
    QDoubleSpinBox* m_tolerance;
};

} // namespace nstl::cfd
