#pragma once

#include <QIcon>
#include <QString>

namespace nstl::cfd {

// Vector icons drawn at paint time in the current theme colours: they stay sharp
// at any DPI, recolour on theme change and need no image files or QtSvg.
class IconFactory {
public:
    static QIcon icon(const QString& name);
    static QIcon onAccent(const QString& name); // for icons placed on an accent-filled button
};

} // namespace nstl::cfd
