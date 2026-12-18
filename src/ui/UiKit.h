#pragma once

#include "core/CapabilityRegistry.h"
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPair>
#include <QString>
#include <QToolButton>
#include <QVector>
#include <QWidget>
#include <functional>

class QTableWidget;
class QComboBox;

namespace nstl::cfd {

// Titled block with a click-to-collapse header; replaces plain group boxes.
class CollapsibleSection final : public QWidget {
    Q_OBJECT
public:
    explicit CollapsibleSection(const QString& title, QWidget* parent = nullptr);
    QWidget* body() const { return m_body; }
    void setExpanded(bool expanded);
    QString title() const;

private:
    QToolButton* m_header = nullptr;
    QWidget* m_body = nullptr;
};

// Spin box for quantities spanning many decades (viscosity, tolerances).
// Displays 1.825e-05 instead of rounding to 0.0000183; arrows step the leading digit.
class ScientificSpinBox final : public QDoubleSpinBox {
    Q_OBJECT
public:
    explicit ScientificSpinBox(QWidget* parent = nullptr);
    QString textFromValue(double value) const override;
    double valueFromText(const QString& text) const override;
    QValidator::State validate(QString& text, int& pos) const override;
    void stepBy(int steps) override;

private:
    QString stripped(const QString& text) const;
};

// Two-column read-only value list, like a property sheet.
class KeyValueGrid final : public QWidget {
    Q_OBJECT
public:
    explicit KeyValueGrid(QWidget* parent = nullptr);
    void setRows(const QVector<QPair<QString, QString>>& rows);

private:
    QGridLayout* m_grid = nullptr;
    QVector<QPair<QLabel*, QLabel*>> m_labels;
};

namespace UiKit {
QLabel* banner(const QString& text, const QString& role, QWidget* parent);      // role: info | warn | error
QDoubleSpinBox* doubleSpin(double minV, double maxV, double step, int decimals, const QString& unit, QWidget* parent);
ScientificSpinBox* sciSpin(double minV, double maxV, const QString& unit, QWidget* parent);
// Marks an option as available, needing qualification, or disabled, with the reason as tooltip.
void setOptionSupport(QComboBox* combo, int index, const CapabilityCheck& check);
void applySupport(QComboBox* combo, const std::function<CapabilityCheck(const QString&)>& check);
QFormLayout* form(QWidget* parent = nullptr);
void setStyleProperty(QWidget* w, const char* name, const QVariant& value);     // sets and re-polishes
void prepareTable(QTableWidget* table);
void fitTableHeight(QTableWidget* table, int maxRows);
void hardenInputs(QWidget* root);   // no accidental wheel edits, commit on Enter/focus-out, elastic combos
}

} // namespace nstl::cfd
