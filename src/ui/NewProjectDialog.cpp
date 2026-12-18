#include "NewProjectDialog.h"
#include "ui_NewProjectDialog.h"
#include "IconFactory.h"
#include "Theme.h"
#include "UiKit.h"
#include "core/CapabilityRegistry.h"
#include <QPainter>
#include <QPushButton>

namespace nstl::cfd {

NewProjectDialog::NewProjectDialog(QWidget* parent)
    : QDialog(parent), ui(new Ui::NewProjectDialog) {
    ui->setupUi(this);

    const QVector<QPair<QToolButton*, NumericalMethod>> cards = {
        {ui->btnMethodFvm, NumericalMethod::FVM},
        {ui->btnMethodFem, NumericalMethod::FEM},
        {ui->btnMethodFdm, NumericalMethod::FDM},
    };
    const QStringList icons = {"region", "mesh", "csv"};
    for (int i = 0; i < cards.size(); ++i) {
        cards[i].first->setProperty("role", "card");
        cards[i].first->setIcon(IconFactory::icon(icons[i]));
        ui->methodGroup->setId(cards[i].first, static_cast<int>(cards[i].second));
    }

    ui->comboCategory->addItems({
        "Internal Flow",
        "External Aerodynamics",
        "Thermal & Conjugate Heat Transfer",
        "Multiphase Flow",
        "Compressible / High-Speed Flow",
    });

    ui->comboUnits->addItems({
        "SI (m, kg, s, K)",
        "SI-mm (mm, kg, s, K)",
    });

    auto syncEngine = [this]() {
        const SolverEngine engine = engineForMethod(numericalMethod());
        ui->editEngine->setText(engineToString(engine));
        ui->lblMethodInfo->setText(CapabilityRegistry::get(engine).description);
    };
    connect(ui->methodGroup, &QButtonGroup::idClicked, this, syncEngine);
    syncEngine();

    ui->buttonBox->button(QDialogButtonBox::Ok)->setText("Create Project");
    connect(ui->editName, &QLineEdit::textChanged, this, [this](const QString& t) {
        ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(!t.trimmed().isEmpty());
    });
    UiKit::hardenInputs(this);
    ui->editName->setFocus();
    ui->editName->selectAll();
}

NewProjectDialog::~NewProjectDialog() {
    delete ui;
}

void NewProjectDialog::paintEvent(QPaintEvent*) {
    QPainter p(this);
    Theme::paintAmbientBackdrop(p, rect());
}

QString NewProjectDialog::projectName() const { return ui->editName->text(); }
QString NewProjectDialog::description() const { return ui->editDescription->toPlainText(); }
NumericalMethod NewProjectDialog::numericalMethod() const {
    return static_cast<NumericalMethod>(ui->methodGroup->checkedId());
}
QString NewProjectDialog::simulationCategory() const { return ui->comboCategory->currentText(); }
QString NewProjectDialog::unitSystem() const { return ui->comboUnits->currentText(); }

} // namespace nstl::cfd
