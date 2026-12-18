#pragma once

#include "core/CfdTypes.h"
#include <QWidget>

namespace nstl::cfd {

class BenchmarkChartWidget final : public QWidget {
    Q_OBJECT
public:
    explicit BenchmarkChartWidget(QWidget* parent = nullptr);
    void setBenchmark(const BenchmarkCase& bm);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    BenchmarkCase m_bm;
};

} // namespace nstl::cfd
