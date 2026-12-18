#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QVector>
#include <functional>

namespace nstl::cfd {

// Connects form controls to fields of a configuration struct owned by the page.
// load() fills the controls; a user edit writes the one field and calls the handler.
class FormBinder {
public:
    using Handler = std::function<void()>;
    explicit FormBinder(Handler changed) : m_changed(std::move(changed)) {}

    void load() {
        const bool outer = m_loading;
        m_loading = true;
        for (const auto& f : m_loaders) f();
        m_loading = outer;
    }

    void bind(QDoubleSpinBox* w, double* field, Handler extra = {}) {
        m_loaders << [=]() { w->setValue(*field); };
        QObject::connect(w, &QDoubleSpinBox::valueChanged, w, [=, this](double v) { commit([=]() { *field = v; }, extra); });
    }
    void bind(QSpinBox* w, int* field, Handler extra = {}) {
        m_loaders << [=]() { w->setValue(*field); };
        QObject::connect(w, &QSpinBox::valueChanged, w, [=, this](int v) { commit([=]() { *field = v; }, extra); });
    }
    void bind(QCheckBox* w, bool* field, Handler extra = {}) {
        m_loaders << [=]() { w->setChecked(*field); };
        QObject::connect(w, &QCheckBox::toggled, w, [=, this](bool v) { commit([=]() { *field = v; }, extra); });
    }
    // Uses item data when present, otherwise the item text.
    void bind(QComboBox* w, QString* field, Handler extra = {}) {
        m_loaders << [=]() { w->setCurrentIndex(indexOf(w, *field)); };
        QObject::connect(w, &QComboBox::currentIndexChanged, w, [=, this](int i) {
            if (i >= 0) commit([=]() { *field = keyAt(w, i); }, extra);
        });
    }
    void bind(QComboBox* w, int* field, Handler extra = {}) {
        m_loaders << [=]() { w->setCurrentIndex(w->findData(*field)); };
        QObject::connect(w, &QComboBox::currentIndexChanged, w, [=, this](int i) {
            if (i >= 0) commit([=]() { *field = w->itemData(i).toInt(); }, extra);
        });
    }

    static QString keyAt(const QComboBox* w, int i) {
        const QVariant d = w->itemData(i);
        return d.isValid() ? d.toString() : w->itemText(i);
    }
    static int indexOf(const QComboBox* w, const QString& key) {
        for (int i = 0; i < w->count(); ++i) if (keyAt(w, i) == key) return i;
        return -1;
    }

private:
    void commit(const Handler& write, const Handler& extra) {
        if (m_loading) return;
        write();
        if (extra) extra();
        m_changed();
    }

    Handler m_changed;
    QVector<Handler> m_loaders;
    bool m_loading = false;
};

} // namespace nstl::cfd
