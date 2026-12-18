#pragma once

#include "core/CfdTypes.h"
#include <QString>

class QWidget;

namespace nstl::cfd {

// Parameter tooltips (with recommended values) and the contextual help of each module.
class HelpTexts {
public:
    static QString field(const QString& label);
    static QString module(WorkflowModuleId module);
    static void attachTooltips(QWidget* page); // by form label and check box text
};

} // namespace nstl::cfd
