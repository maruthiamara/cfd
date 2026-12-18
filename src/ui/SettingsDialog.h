#pragma once

#include <QDialog>

namespace Ui {
class SettingsDialog;
}

namespace nstl::cfd {

class SettingsDialog final : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(bool darkMode, bool showAxes, QWidget* parent = nullptr);
    ~SettingsDialog() override;

signals:
    void darkModeToggled(bool enabled);
    void showAxesToggled(bool enabled);
    void restoreDemosRequested();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    Ui::SettingsDialog* ui = nullptr;
};

} // namespace nstl::cfd
