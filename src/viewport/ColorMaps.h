#pragma once

#include <QColor>
#include <QMap>
#include <QString>
#include <QVector>
#include <algorithm>
#include <array>
#include <cmath>

namespace nstl::cfd {

struct ResultVariableMeta {
    QString key;
    QString label;
    QString unit;
    double defaultMin = 0.0;
    double defaultMax = 1.0;
};

inline const QVector<ResultVariableMeta>& resultVariablesMeta() {
    static const QVector<ResultVariableMeta> kVars = {
        {"velocityMagnitude", "Velocity Magnitude", "m/s", 0.0, 2.4},
        {"velocityX", "Velocity X (u)", "m/s", -0.2, 2.4},
        {"velocityY", "Velocity Y (v)", "m/s", -0.5, 0.5},
        {"velocityZ", "Velocity Z (w)", "m/s", -0.3, 0.3},
        {"pressure", "Static Pressure", "Pa", 100900.0, 101750.0},
        {"temperature", "Temperature", "K", 293.15, 363.15},
        {"density", "Density", "kg/m^3", 1.05, 1.25},
        {"machNumber", "Mach Number", "-", 0.0, 1.48},
        {"turbulentKineticEnergy", "Turbulent Kinetic Energy (k)", "m^2/s^2", 0.0, 0.18},
        {"turbulentViscosity", "Turbulent Viscosity (nu_t)", "m^2/s", 0.0, 0.002},
        {"vorticity", "Vorticity Magnitude", "1/s", 0.0, 45.0},
        {"phaseVolumeFraction", "Phase Volume Fraction (alpha)", "-", 0.0, 1.0},
    };
    return kVars;
}

inline ResultVariableMeta metaForVariable(const QString& key) {
    for (const auto& m : resultVariablesMeta()) {
        if (m.key == key) return m;
    }
    return resultVariablesMeta().first();
}

inline std::array<float, 3> sampleColorMap(const QString& name, double tRaw, int levels = 0) {
    double t = std::clamp(tRaw, 0.0, 1.0);
    if (levels > 1) {
        t = std::floor(t * levels) / levels;
    }
    static const QMap<QString, QVector<std::array<int, 3>>> kStops = {
        {"Jet", {{0,0,131},{0,60,170},{5,255,255},{255,255,0},{250,0,0},{128,0,0}}},
        {"Viridis", {{68,1,84},{59,82,139},{33,145,140},{94,201,98},{253,231,37}}},
        {"Plasma", {{13,8,135},{126,3,168},{204,71,120},{248,149,64},{240,249,33}}},
        {"Coolwarm", {{59,76,192},{140,175,254},{221,221,221},{244,152,122},{180,4,38}}},
        {"Turbo", {{48,18,59},{40,188,235},{164,252,60},{251,126,33},{122,4,3}}},
    };
    const auto& pal = kStops.contains(name) ? kStops[name] : kStops["Jet"];
    const double scaled = t * (pal.size() - 1);
    const int idx = std::min(static_cast<int>(pal.size()) - 2, static_cast<int>(std::floor(scaled)));
    const double frac = scaled - idx;
    const auto& c0 = pal[idx];
    const auto& c1 = pal[idx + 1];
    return {
        static_cast<float>((c0[0] + (c1[0] - c0[0]) * frac) / 255.0),
        static_cast<float>((c0[1] + (c1[1] - c0[1]) * frac) / 255.0),
        static_cast<float>((c0[2] + (c1[2] - c0[2]) * frac) / 255.0),
    };
}

} // namespace nstl::cfd
