#include "SettingsDialog.h"
#include "ui_SettingsDialog.h"
#include "IconFactory.h"
#include "Theme.h"
#include <QMessageBox>
#include <QPainter>

namespace nstl::cfd {

SettingsDialog::SettingsDialog(bool darkMode, bool showAxes, QWidget* parent)
    : QDialog(parent), ui(new Ui::SettingsDialog) {
    ui->setupUi(this);
    ui->chkDarkMode->setChecked(darkMode);
    ui->chkShowAxes->setChecked(showAxes);

    connect(ui->chkDarkMode, &QCheckBox::toggled, this, &SettingsDialog::darkModeToggled);
    connect(ui->chkShowAxes, &QCheckBox::toggled, this, &SettingsDialog::showAxesToggled);
    ui->btnRestoreDemos->setIcon(IconFactory::icon("restart"));
    connect(ui->btnRestoreDemos, &QPushButton::clicked, this, [this]() {
        if (QMessageBox::question(this, "Restore Demonstration Projects",
                                  "This replaces every saved project with the three factory demos. Continue?") != QMessageBox::Yes) {
            return;
        }
        emit restoreDemosRequested();
        accept();
    });
}

SettingsDialog::~SettingsDialog() {
    delete ui;
}

void SettingsDialog::paintEvent(QPaintEvent*) {
    QPainter p(this);
    Theme::paintAmbientBackdrop(p, rect());
}

} // namespace nstl::cfd
