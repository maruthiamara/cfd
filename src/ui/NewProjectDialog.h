#pragma once

#include "core/CfdTypes.h"
#include <QDialog>

namespace Ui {
class NewProjectDialog;
}

namespace nstl::cfd {

class NewProjectDialog final : public QDialog {
    Q_OBJECT
public:
    explicit NewProjectDialog(QWidget* parent = nullptr);
    ~NewProjectDialog() override;

    QString projectName() const;
    QString description() const;
    NumericalMethod numericalMethod() const;
    QString simulationCategory() const;
    QString unitSystem() const;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Ui::NewProjectDialog* ui = nullptr;
};

} // namespace nstl::cfd
