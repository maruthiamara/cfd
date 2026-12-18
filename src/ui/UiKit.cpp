#include "UiKit.h"
#include "IconFactory.h"
#include <QApplication>
#include <QAbstractItemView>
#include <QComboBox>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QEvent>
#include <QHeaderView>
#include <QLineEdit>
#include <QStyle>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QVariant>
#include <algorithm>
#include <cmath>

namespace nstl::cfd {

CollapsibleSection::CollapsibleSection(const QString& title, QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(6);
    m_header = new QToolButton(this);
    m_header->setText(title);
    m_header->setProperty("role", "section");
    m_header->setCheckable(true);
    m_header->setChecked(true);
    m_header->setIconSize(QSize(12, 12));
    m_header->setIcon(IconFactory::icon("chevron-down"));
    m_header->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_body = new QWidget(this);
    lay->addWidget(m_header);
    lay->addWidget(m_body);
    connect(m_header, &QToolButton::toggled, this, [this](bool on) {
        m_body->setVisible(on);
        m_header->setIcon(IconFactory::icon(on ? "chevron-down" : "chevron-right"));
    });
}

void CollapsibleSection::setExpanded(bool expanded) { m_header->setChecked(expanded); }
QString CollapsibleSection::title() const { return m_header->text(); }

// ---------------------------------------------------------------------------
ScientificSpinBox::ScientificSpinBox(QWidget* parent) : QDoubleSpinBox(parent) {
    setDecimals(16);
}

QString ScientificSpinBox::stripped(const QString& text) const {
    QString t = text;
    if (!suffix().isEmpty() && t.endsWith(suffix())) t.chop(suffix().size());
    return t.trimmed();
}

QString ScientificSpinBox::textFromValue(double value) const {
    if (value == 0.0) return "0";
    const double a = std::abs(value);
    return (a >= 0.01 && a < 1e5) ? QString::number(value, 'g', 6) : QString::number(value, 'g', 5);
}

double ScientificSpinBox::valueFromText(const QString& text) const { return stripped(text).toDouble(); }

QValidator::State ScientificSpinBox::validate(QString& text, int&) const {
    const QString t = stripped(text);
    bool ok = false;
    const double v = t.toDouble(&ok);
    if (ok) return (v >= minimum() && v <= maximum()) ? QValidator::Acceptable : QValidator::Intermediate;
    static const QString allowed = "0123456789.eE+-";
    for (const QChar c : t) {
        if (!allowed.contains(c)) return QValidator::Invalid;
    }
    return QValidator::Intermediate;
}

void ScientificSpinBox::stepBy(int steps) {
    double v = value();
    for (int i = 0; i < std::abs(steps); ++i) {
        double decade = std::pow(10.0, std::floor(std::log10(std::max(std::abs(v), 1e-15)) + 1e-9));
        // 1e-5 stepped down becomes 9e-6, not 0
        if (steps < 0 && v > 0.0 && v <= decade * 1.0000001) decade /= 10.0;
        v += steps > 0 ? decade : -decade;
    }
    setValue(QString::number(v, 'g', 6).toDouble());
}

// ---------------------------------------------------------------------------
KeyValueGrid::KeyValueGrid(QWidget* parent) : QWidget(parent) {
    m_grid = new QGridLayout(this);
    m_grid->setContentsMargins(6, 0, 6, 0);
    m_grid->setHorizontalSpacing(12);
    m_grid->setVerticalSpacing(4);
    m_grid->setColumnStretch(1, 1);
}

void KeyValueGrid::setRows(const QVector<QPair<QString, QString>>& rows) {
    while (m_labels.size() < rows.size()) {
        auto* k = new QLabel(this);
        k->setProperty("role", "muted");
        k->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        auto* v = new QLabel(this);
        v->setWordWrap(true);
        v->setTextInteractionFlags(Qt::TextSelectableByMouse);
        const int r = m_labels.size();
        m_grid->addWidget(k, r, 0);
        m_grid->addWidget(v, r, 1);
        m_labels.push_back({k, v});
    }
    for (int i = 0; i < m_labels.size(); ++i) {
        const bool used = i < rows.size();
        m_labels[i].first->setVisible(used);
        m_labels[i].second->setVisible(used);
        if (used) {
            m_labels[i].first->setText(rows[i].first);
            m_labels[i].second->setText(rows[i].second);
        }
    }
}

// ---------------------------------------------------------------------------
namespace {
// Scrolling the inspector must never change a value the pointer happens to cross.
class WheelGuard final : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject* obj, QEvent* ev) override {
        if (ev->type() == QEvent::Wheel) {
            auto* w = qobject_cast<QWidget*>(obj);
            if (w && !w->hasFocus()) {
                ev->ignore();
                return true;
            }
        }
        return QObject::eventFilter(obj, ev);
    }
};
} // namespace

namespace {
constexpr int kSupportRole = Qt::UserRole + 40;

// Adds "not supported" / "needs qualification" after the option name in the popup.
class SupportDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem* opt, const QModelIndex& index) const override {
        QStyledItemDelegate::initStyleOption(opt, index);
        const int level = index.data(kSupportRole).toInt();
        if (level == 1) opt->text += "   (needs backend qualification)";
        if (level == 2) opt->text += "   (not available)";
    }
};
} // namespace

void UiKit::setOptionSupport(QComboBox* combo, int index, const CapabilityCheck& check) {
    auto* model = qobject_cast<QStandardItemModel*>(combo->model());
    if (!model || index < 0 || index >= combo->count()) return;
    if (!combo->property("supportDelegate").toBool()) {
        combo->setProperty("supportDelegate", true);
        combo->setItemDelegate(new SupportDelegate(combo));
        combo->view()->setMinimumWidth(330); // the popup may be wider than the field
    }
    model->item(index)->setEnabled(check.isSupported());
    combo->setItemData(index, check.reason.isEmpty() ? QVariant() : QVariant(check.reason), Qt::ToolTipRole);
    combo->setItemData(index, check.level == SupportLevel::Unsupported ? 2 : (check.requiresQualification() ? 1 : 0), kSupportRole);
}

void UiKit::applySupport(QComboBox* combo, const std::function<CapabilityCheck(const QString&)>& check) {
    for (int i = 0; i < combo->count(); ++i) {
        const QVariant d = combo->itemData(i);
        setOptionSupport(combo, i, check(d.isValid() ? d.toString() : combo->itemText(i)));
    }
}

QLabel* UiKit::banner(const QString& text, const QString& role, QWidget* parent) {
    auto* l = new QLabel(text, parent);
    l->setWordWrap(true);
    l->setMinimumWidth(120); // long sentences must wrap, not widen the panel
    l->setProperty("role", role);
    return l;
}

QDoubleSpinBox* UiKit::doubleSpin(double minV, double maxV, double step, int decimals, const QString& unit, QWidget* parent) {
    auto* s = new QDoubleSpinBox(parent);
    s->setDecimals(decimals);
    s->setRange(minV, maxV);
    s->setSingleStep(step);
    if (!unit.isEmpty()) s->setSuffix(" " + unit);
    return s;
}

ScientificSpinBox* UiKit::sciSpin(double minV, double maxV, const QString& unit, QWidget* parent) {
    auto* s = new ScientificSpinBox(parent);
    s->setRange(minV, maxV);
    if (!unit.isEmpty()) s->setSuffix(" " + unit);
    return s;
}

QFormLayout* UiKit::form(QWidget* parent) {
    auto* f = new QFormLayout(parent);
    f->setContentsMargins(6, 0, 6, 0);
    f->setHorizontalSpacing(10);
    f->setVerticalSpacing(6);
    f->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    f->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    return f;
}

void UiKit::setStyleProperty(QWidget* w, const char* name, const QVariant& value) {
    if (w->property(name) == value) return;
    w->setProperty(name, value);
    w->style()->unpolish(w);
    w->style()->polish(w);
    QEvent ev(QEvent::StyleChange); // lets labels pick up the new padding
    QApplication::sendEvent(w, &ev);
    w->updateGeometry();
    w->update();
}

void UiKit::prepareTable(QTableWidget* table) {
    table->viewport()->setAutoFillBackground(false);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(27);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setShowGrid(false);
}

void UiKit::fitTableHeight(QTableWidget* table, int maxRows) {
    const int rows = std::clamp(table->rowCount(), 1, maxRows);
    table->setFixedHeight(rows * table->verticalHeader()->defaultSectionSize() +
                          table->horizontalHeader()->sizeHint().height() + 4);
}

void UiKit::hardenInputs(QWidget* root) {
    static auto* guard = new WheelGuard(qApp);
    for (auto* s : root->findChildren<QAbstractSpinBox*>()) {
        s->setFocusPolicy(Qt::StrongFocus);
        s->setKeyboardTracking(false);
        s->setMinimumWidth(90);
        s->installEventFilter(guard);
    }
    for (auto* c : root->findChildren<QComboBox*>()) {
        c->setFocusPolicy(Qt::StrongFocus);
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(10);
        c->installEventFilter(guard);
    }
}

} // namespace nstl::cfd
