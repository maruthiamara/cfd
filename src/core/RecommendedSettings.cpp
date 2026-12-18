#include "RecommendedSettings.h"
#include "DemoData.h"
#include <algorithm>
#include <cmath>

namespace nstl::cfd {

bool RecommendedSettings::availableFor(WorkflowModuleId module) {
    return module != WorkflowModuleId::Project && module != WorkflowModuleId::Mesh && module != WorkflowModuleId::Verification;
}

BoundaryConditionEntry RecommendedSettings::boundaryFor(const BoundaryPatch& patch) {
    auto bc = DemoData::createDefaultBc(patch.id);
    if (patch.category == "inlet") bc.type = "velocity_inlet";
    else if (patch.category == "outlet") bc.type = "pressure_outlet";
    else if (patch.category == "symmetry") bc.type = "symmetry";
    else if (patch.category == "far_field") bc.type = "far_field";
    else bc.type = "no_slip_wall";
    bc.assigned = true;
    return bc;
}

QStringList RecommendedSettings::syncToPhysics(CfdProject& p) {
    QStringList notes;
    auto& fvm = p.numericalSettings.fvm;
    const bool steady = p.physics.simulationType == "steady";
    if (steady && fvm.temporalScheme != "Steady state") { fvm.temporalScheme = "Steady state"; notes << "temporal scheme: Steady state"; }
    if (!steady && fvm.temporalScheme == "Steady state") { fvm.temporalScheme = "Euler"; notes << "temporal scheme: Euler"; }
    const QString& c = fvm.pressureVelocityCoupling;
    if (steady && (c == "PISO" || c == "PIMPLE")) { fvm.pressureVelocityCoupling = "SIMPLE"; notes << "coupling: SIMPLE"; }
    if (!steady && (c == "SIMPLE" || c == "SIMPLEC")) { fvm.pressureVelocityCoupling = "PIMPLE"; notes << "coupling: PIMPLE"; }
    if (p.physics.flowType == "compressible" && !p.physics.energyEquation) { p.physics.energyEquation = true; notes << "energy equation: on"; }
    if (isMultiphase(p.physics) && p.physics.phases.size() < 2) {
        const bool firstIsAir = !p.physics.phases.isEmpty() && p.physics.phases.first().materialId == "mat-air";
        p.physics.phases.push_back({"phase-2", firstIsAir ? "Water" : "Air", firstIsAir ? "mat-water" : "mat-air", "secondary", 0.072});
        notes << "second phase added";
    }
    return notes;
}

void RecommendedSettings::apply(CfdProject& p, WorkflowModuleId module) {
    const auto method = p.projectInfo.numericalMethod;
    switch (module) {
        case WorkflowModuleId::Physics: {
            PhysicsConfig ph;
            if (!p.physics.phases.isEmpty()) ph.phases = {p.physics.phases.first()};
            ph.gravityEnabled = p.physics.gravityEnabled;
            bool solid = false;
            for (const auto& r : p.mesh.regions) solid = solid || r.type == "solid";
            if (method == NumericalMethod::FVM) {
                ph.flowRegime = "turbulent";
            } else if (method == NumericalMethod::FDM) {
                ph.simulationType = "transient";
                ph.flowType = "compressible";
                ph.flowRegime = "turbulent";
                ph.turbulenceFamily = "LES";
                ph.energyEquation = true;
            }
            if (solid && method != NumericalMethod::FDM) {
                ph.heatTransferEnabled = ph.energyEquation = true;
                ph.heatTransferMode = "conjugate";
            }
            p.physics = ph;
            syncToPhysics(p);
            break;
        }
        case WorkflowModuleId::Materials:
            for (auto& r : p.mesh.regions) r.materialId = r.type == "solid" ? "mat-aluminium" : "mat-air";
            break;
        case WorkflowModuleId::BoundaryConditions:
            p.boundaryConditions.clear();
            for (const auto& pt : p.mesh.patches) p.boundaryConditions[pt.id] = boundaryFor(pt);
            break;
        case WorkflowModuleId::InitialConditions: {
            InitialConditionsConfig ic;
            auto& u = ic.uniform;
            for (const auto& bc : p.boundaryConditions) {
                if (!isInflowType(bc.type)) continue;
                u.velocityX = bc.velocitySpecification == "components" ? bc.velocityX : bc.velocityMagnitude;
                u.temperature = bc.temperature;
                break;
            }
            for (const auto& r : p.mesh.regions) {
                for (const auto& m : p.materials) if (r.type == "fluid" && m.id == r.materialId) u.density = m.density;
            }
            const double k = 1.5 * std::pow(std::max(0.1, std::abs(u.velocityX)) * 0.05, 2);
            const double length = 0.01;
            u.turbulentKineticEnergy = k;
            u.turbulentDissipationRate = std::pow(0.09, 0.75) * std::pow(k, 1.5) / length;
            u.specificDissipationRate = std::sqrt(k) / (std::pow(0.09, 0.25) * length);
            p.initialConditions = ic;
            break;
        }
        case WorkflowModuleId::NumericalSettings:
            p.numericalSettings = NumericalSettingsConfig{};
            p.numericalSettings.fdm.spatialAccuracyOrder = 5;
            syncToPhysics(p);
            break;
        case WorkflowModuleId::Solver: {
            SolverConfig sc;
            if (method == NumericalMethod::FEM) sc.convergenceCriteria = 1e-6;
            if (method == NumericalMethod::FDM) { sc.timeStepSize = 1e-4; sc.endTime = 0.02; sc.maxIterations = 200; }
            p.solverConfig = sc;
            break;
        }
        case WorkflowModuleId::Results: {
            ResultsConfig rc;
            if (p.mesh.sampleGeometryType == SampleGeometryType::HeatedBlock) rc.selectedVariable = "temperature";
            if (p.mesh.sampleGeometryType == SampleGeometryType::ChannelBump) rc.selectedVariable = "machNumber";
            rc.showStreamlines = true;
            p.resultsConfig = rc;
            break;
        }
        default: break;
    }
}

} // namespace nstl::cfd
