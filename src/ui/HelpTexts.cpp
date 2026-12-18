#include "HelpTexts.h"
#include <QCheckBox>
#include <QFormLayout>
#include <QHash>
#include <QLabel>

namespace nstl::cfd {

namespace {
struct Help { QString text; QString recommended; };

const QHash<QString, Help>& fieldHelp() {
    static const QHash<QString, Help> h = {
        // Project
        {"Project Name", {"Name shown in the project list and in exported files.", ""}},
        {"Description", {"Purpose, conditions or revision notes of this simulation.", ""}},
        {"Numerical Method", {"How the equations are discretized. The method decides which engine is used.", "FVM for general flow problems"}},
        {"Solver Engine", {"Selected automatically from the numerical method.", ""}},
        {"Simulation Type", {"In Project: the application category. In Physics: steady state finds one final solution, transient follows the flow in time.", "Steady, unless the flow changes with time"}},
        {"Unit System", {"Units used for the project data.", "SI"}},
        // Physics
        {"Flow Type", {"Compressible flow solves for density changes; needed above about Mach 0.3.", "Incompressible below Mach 0.3"}},
        {"Flow Regime", {"Laminar for low Reynolds numbers, turbulent otherwise. Pipe flow turns turbulent near Re = 2300.", ""}},
        {"Family", {"RANS models all turbulence and is fast. LES resolves the large eddies and needs a fine mesh and a transient run.", "RANS for design work"}},
        {"RANS Model", {"Closure model for the averaged equations.", "k-omega SST for wall-bounded and separating flow"}},
        {"LES Model", {"Model for eddies smaller than the mesh.", "WALE near walls"}},
        {"Coefficient Cμ", {"Eddy viscosity constant of the k-epsilon models.", "0.09"}},
        {"Coefficient C1ε", {"Production constant of the epsilon equation.", "1.44"}},
        {"Coefficient C2ε", {"Destruction constant of the epsilon equation.", "1.92"}},
        {"Coefficient σk", {"Turbulent Prandtl number for k.", "1.0 for k-epsilon, 0.85 for SST"}},
        {"Coefficient σε", {"Turbulent Prandtl number for epsilon.", "1.3"}},
        {"Coefficient β*", {"Destruction constant of k in the k-omega models.", "0.09"}},
        {"Coefficient Cb1", {"Production constant of the Spalart–Allmaras model.", "0.1355"}},
        {"Coefficient Cb2", {"Diffusion constant of the Spalart–Allmaras model.", "0.622"}},
        {"Coefficient Cs", {"Smagorinsky constant; larger values damp more of the resolved eddies.", "0.1 for channel flow"}},
        {"Coefficient Cw", {"WALE model constant.", "0.325"}},
        {"Coefficient Ck", {"Eddy viscosity constant of the k-equation LES model.", "0.094"}},
        {"Heat transfer", {"Solves for temperature and enables thermal boundary conditions.", ""}},
        {"Energy equation", {"Always on with heat transfer or compressible flow; optional otherwise.", ""}},
        {"Heat Mode", {"Conjugate heat transfer couples fluid and solid regions.", "Conjugate if the mesh has a solid region"}},
        {"Multiphase Model", {"VOF tracks a sharp interface. Eulerian treats phases as mixed, for example bubbly flow.", "Single phase unless two fluids interact"}},
        {"Gravity", {"Adds body force; needed for buoyancy and free surfaces.", "On for multiphase and natural convection"}},
        {"Gravity X", {"Gravity component along X.", "0"}},
        {"Gravity Y", {"Gravity component along Y.", "-9.81 m/s²"}},
        {"Gravity Z", {"Gravity component along Z.", "0"}},
        {"Magnitude", {"Length of the gravity vector.", "9.81 m/s²"}},
        // Materials
        {"Name", {"Material name.", ""}},
        {"Category", {"Fluids can be assigned to fluid regions, solids to solid regions.", ""}},
        {"Density", {"Mass per volume.", "Air 1.204, water 998.2 kg/m³ at 20 °C"}},
        {"Dynamic Viscosity", {"Resistance to shear. Changing it updates the kinematic viscosity.", "Air 1.825e-5, water 1.002e-3 Pa·s"}},
        {"Kinematic Viscosity", {"Dynamic viscosity divided by density. Changing it updates the dynamic viscosity.", ""}},
        {"Specific Heat", {"Heat needed to warm 1 kg by 1 K at constant pressure.", "Air 1007, water 4182 J/(kg·K)"}},
        {"Thermal Conductivity", {"How well the material conducts heat.", "Air 0.025, aluminium 167 W/(m·K)"}},
        {"Molecular Weight", {"Molar mass, used by the ideal gas law.", "Air 28.97 g/mol"}},
        {"Gas Constant", {"Specific gas constant R.", "Air 287.05 J/(kg·K)"}},
        {"Gamma (Cp/Cv)", {"Ratio of specific heats; sets the speed of sound.", "1.4 for air"}},
        {"Temperature-dependent properties", {"Lets viscosity, conductivity and specific heat vary with temperature.", "On for temperature differences above about 50 K"}},
        {"Reference Temperature", {"Temperature at which the constant values above apply.", "293.15 K"}},
        {"Viscosity Law", {"Sutherland suits gases; the power law is a simpler fit.", "Sutherland for air"}},
        {"Sutherland Constant", {"Sutherland temperature S.", "110.4 K for air"}},
        {"Power-Law Exponent", {"Exponent n in μ = μref (T/Tref)^n.", "0.7 for air"}},
        {"Conductivity Slope", {"Linear change of conductivity per kelvin.", "0 if unknown"}},
        {"Specific Heat Slope", {"Linear change of specific heat per kelvin.", "0 if unknown"}},
        // Boundary and initial conditions
        {"Boundary Type", {"What happens at this patch. Thermal types need heat transfer.", ""}},
        {"Velocity Specification", {"Give one speed normal to the patch, or the three components.", "Magnitude"}},
        {"Velocity Magnitude", {"Speed normal to the patch.", ""}},
        {"Velocity Ux", {"Velocity component along X.", ""}},
        {"Velocity Uy", {"Velocity component along Y.", ""}},
        {"Velocity Uz", {"Velocity component along Z.", ""}},
        {"Static Pressure", {"Absolute static pressure at the patch.", "101325 Pa at an open outlet"}},
        {"Pressure", {"Absolute starting pressure in the domain.", "101325 Pa"}},
        {"Mass Flow Rate", {"Total mass entering through the patch.", ""}},
        {"Temperature", {"Absolute temperature. 20 °C is 293.15 K.", "293.15 K"}},
        {"Heat Flux", {"Heat per area entering the domain; negative values remove heat.", ""}},
        {"Turbulence Specification", {"Give intensity and length scale, or k with epsilon or omega directly.", "Intensity and length scale"}},
        {"Turbulence Intensity", {"Velocity fluctuation relative to the mean speed.", "1 % in wind tunnels, 5 % in pipes"}},
        {"Turbulence Length Scale", {"Size of the energy-carrying eddies.", "0.07 × hydraulic diameter"}},
        {"Turbulent k", {"Turbulent kinetic energy, 1.5 (U × intensity)².", ""}},
        {"Dissipation Rate ε", {"Rate at which turbulent energy turns into heat.", ""}},
        {"Specific Dissipation ω", {"Dissipation per unit of turbulent kinetic energy.", ""}},
        {"Phase Fraction", {"Share of the primary phase: 1 is only primary, 0 is none.", ""}},
        {"Mode", {"Same values everywhere, or separate values for each mesh region.", "Uniform"}},
        {"Region", {"Region whose starting values are shown below.", ""}},
        // Numerics
        {"Spatial Scheme", {"Accuracy of the convection terms. First order is stable but smears gradients.", "Second-order upwind"}},
        {"Temporal Scheme", {"Time discretization; only steady state applies to steady runs.", "Backward for accurate transient runs"}},
        {"P–V Coupling", {"Links pressure and velocity. SIMPLE and SIMPLEC are for steady, PISO and PIMPLE for transient runs.", "SIMPLE steady, PIMPLE transient"}},
        {"Pressure Solver", {"Linear solver for the pressure equation.", "GAMG"}},
        {"Velocity Solver", {"Linear solver for the momentum equation.", "PBiCGStab or smooth solver"}},
        {"Solver Tolerance", {"Absolute residual at which the linear solver stops.", "1e-6"}},
        {"Under-Relaxation P", {"Fraction of the pressure update applied; lower is more stable but slower.", "0.3"}},
        {"Under-Relaxation U", {"Fraction of the velocity update applied.", "0.7"}},
        {"Under-Relaxation Turbulence", {"Fraction of the turbulence update applied.", "0.7"}},
        {"Gradient Scheme", {"How cell gradients are computed. The limited variant helps on poor meshes.", "Gauss linear"}},
        {"Divergence Scheme", {"Convection scheme. Follows the spatial scheme until changed here.", "Gauss linearUpwind"}},
        {"Laplacian Scheme", {"Diffusion scheme; corrected handles non-orthogonal meshes.", "Gauss linear corrected"}},
        {"Interpolation Scheme", {"Interpolation from cell centres to faces.", "Linear"}},
        {"Velocity Preconditioner", {"Speeds up the momentum solver. The matrix is asymmetric, so DIC does not apply.", "DILU"}},
        {"Relative Tolerance", {"Residual reduction per outer iteration at which the linear solver stops.", "0.01 steady, 0 transient"}},
        {"Max Linear Iterations", {"Upper limit of linear iterations per solve.", "1000"}},
        {"Pressure Corrections", {"Pressure corrections per time step (PISO, PIMPLE).", "2"}},
        {"Element Order", {"Quadratic elements are more accurate and more expensive.", "Linear (P1)"}},
        {"Stabilization", {"Prevents oscillations in convection-dominated flow.", "SUPG/PSPG"}},
        {"Linear Solver", {"Direct solvers are robust for small cases, iterative ones scale better.", "GMRES"}},
        {"Nonlinear Solver", {"Newton converges fast near the solution; Picard is more forgiving.", "Newton-Raphson"}},
        {"Convergence Tolerance", {"Residual at which the nonlinear iteration stops.", "1e-6"}},
        {"FEM Preconditioner", {"Speeds up the iterative solver. Not used with a direct solver.", "ILU"}},
        {"Max Nonlinear Iterations", {"Upper limit of nonlinear iterations.", "25"}},
        {"Relaxation Factor", {"Fraction of each nonlinear update applied.", "0.85"}},
        {"Structured Grid", {"Grid family used by the finite difference stencils.", "Stretched curvilinear near walls"}},
        {"Scheme Class", {"Central schemes are accurate for smooth flow, upwind schemes handle shocks.", "Upwind with shocks"}},
        {"FD Scheme", {"Finite difference scheme of the selected class. Sets order and stencil.", "WENO-5"}},
        {"Time Integration", {"Explicit Runge–Kutta or implicit dual-time stepping.", "RK3-TVD"}},
        {"Shock-capturing filter", {"Damps oscillations at shocks.", "On for compressible flow"}},
        {"Spatial Accuracy", {"Formal order of the spatial derivatives.", "Order of the selected scheme"}},
        {"Stencil Width", {"Grid points used per derivative. Central schemes need order + 1.", ""}},
        // Solver
        {"Max Iterations", {"The run stops after this many iterations.", "150 to 2000"}},
        {"Convergence Criteria", {"The run stops once residuals fall below this value.", "1e-5"}},
        {"Write Interval", {"Iterations between two output writes.", "25"}},
        {"Start Time", {"Physical time at which the run starts.", "0 s"}},
        {"End Time", {"Physical time at which the run ends.", "Several flow-through times"}},
        {"Time-Step Size", {"Physical time per step.", "Courant number below 1"}},
        {"Adaptive time-stepping", {"Adjusts the time step to keep the Courant number below the limit.", "On when the engine supports it"}},
        {"Max Courant Number", {"Cells the flow may cross in one step.", "1 for PISO, up to 5 for PIMPLE"}},
        {"Execution Mode", {"Serial uses one core, parallel splits the mesh over several.", "Parallel above about 100 000 cells"}},
        {"Processor Cores", {"Number of cores; at least 2 in parallel.", "20 000 to 50 000 cells per core"}},
        {"Decomposition", {"How the mesh is split between cores.", "scotch"}},
        // Results
        {"Variable", {"Field used for contours, streamlines, probe and statistics.", ""}},
        {"Time Step", {"Demonstration time level to display.", ""}},
        {"Colour Map", {"Colours from minimum to maximum.", "Viridis for print and colour-blind readers"}},
        {"Contour Levels", {"Number of colour bands.", "12"}},
        {"Opacity", {"Opacity of the surfaces; lower it to see inside.", "0.92"}},
        {"Automatic min/max scaling", {"Uses the standard range of the variable.", "On"}},
        {"Min Value", {"Lower end of the colour range.", ""}},
        {"Max Value", {"Upper end of the colour range.", ""}},
        {"Surface", {"Shows or hides the boundary surfaces.", ""}},
        {"Scalar contours", {"Colours the surfaces by the selected variable.", ""}},
        {"Vector plot", {"Velocity arrows on the mid plane.", ""}},
        {"Streamlines", {"Paths that follow the flow direction.", ""}},
        {"Mesh edges overlay", {"Draws the mesh on top of the results.", ""}},
        {"Colour legend", {"Shows the colour scale with units.", ""}},
        {"Show slice plane", {"Cuts the domain and colours the cut.", ""}},
        {"Normal Axis", {"Axis perpendicular to the slice.", ""}},
        {"Position (0–1)", {"0 and 1 are the domain ends along the normal axis.", "0.5"}},
        {"Show iso-surface", {"Surface on which the variable has one constant value.", ""}},
        {"Iso Level (0–1)", {"Position of the value within the colour range.", ""}},
        {"Show probe point", {"Reads the variable at one point.", ""}},
        {"Probe X", {"Probe position along X.", ""}},
        {"Probe Y", {"Probe position along Y.", ""}},
        {"Probe Z", {"Probe position along Z.", ""}},
        // Verification
        {"Show Method", {"Lists only benchmarks of one numerical method.", ""}},
        {"Acceptance Tolerance", {"Largest error that still counts as a pass in this demonstration.", ""}},
    };
    return h;
}
} // namespace

QString HelpTexts::field(const QString& label) {
    const auto it = fieldHelp().find(label);
    if (it == fieldHelp().end()) return {};
    QString t = "<p style='white-space:normal'><b>" + label.toHtmlEscaped() + "</b><br>" + it->text.toHtmlEscaped();
    if (!it->recommended.isEmpty()) t += "<br><i>Recommended: " + it->recommended.toHtmlEscaped() + "</i>";
    return t + "</p>";
}

QString HelpTexts::module(WorkflowModuleId module) {
    switch (module) {
        case WorkflowModuleId::Project: return "Name the simulation and choose the numerical method. The engine follows from the method: FVM uses OpenFOAM, FEM uses Elmer FEM, FDM uses OpenSBLI.";
        case WorkflowModuleId::Mesh: return "Load a .cgns file or a demo mesh, then run Check Mesh. FDM needs a structured grid. Click a patch to highlight it in the 3D view.";
        case WorkflowModuleId::Physics: return "Work from top to bottom: time, compressibility, turbulence, heat, phases, gravity. Options the engine cannot run are disabled; hover over them to see why.";
        case WorkflowModuleId::Materials: return "Assign a material to every region. Edit a library material or add your own; values are in SI units.";
        case WorkflowModuleId::BoundaryConditions: return "Select a patch in the table or in the 3D view and choose its type. Only the values that type needs are shown. Every patch needs a condition, and flow needs a way out.";
        case WorkflowModuleId::InitialConditions: return "Starting values for the solver. Values close to the expected solution converge faster. Use region mode for different values per region.";
        case WorkflowModuleId::NumericalSettings: return "The basic settings are enough for most cases. Open Advanced Settings to change individual schemes and solver limits.";
        case WorkflowModuleId::Solver: return "Validate, then run. The run ends at the iteration limit or when residuals fall below the convergence criteria. Execution is simulated.";
        case WorkflowModuleId::Results: return "Pick a variable and turn displayers on or off. Use a slice, an iso-surface or lower opacity to look inside. All fields are demonstration data.";
        case WorkflowModuleId::Verification: return "Compare demonstration results with reference values. Select a case to see its profile and to change its tolerance.";
    }
    return {};
}

void HelpTexts::attachTooltips(QWidget* page) {
    for (auto* form : page->findChildren<QFormLayout*>()) {
        for (int r = 0; r < form->rowCount(); ++r) {
            auto* l = form->itemAt(r, QFormLayout::LabelRole);
            auto* f = form->itemAt(r, QFormLayout::FieldRole);
            auto* label = l ? qobject_cast<QLabel*>(l->widget()) : nullptr;
            if (!label) continue;
            const QString tip = field(label->text());
            if (tip.isEmpty()) continue;
            label->setToolTip(tip);
            if (f && f->widget()) f->widget()->setToolTip(tip);
        }
    }
    for (auto* c : page->findChildren<QCheckBox*>()) {
        const QString tip = field(c->text());
        if (!tip.isEmpty()) c->setToolTip(tip);
    }
}

} // namespace nstl::cfd
