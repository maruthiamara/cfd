# NSTL CFD — Unified Engineering Simulation Workbench (C++20 / Qt 6)

**One interface. Multiple computational engines. One unified simulation workflow.**

NSTL CFD is a native desktop Computational Fluid Dynamics (CFD) workbench built with **C++20**, **Qt 6** (`Qt6::Widgets`, `Qt6::OpenGLWidgets`), **Qt Designer** (`.ui` forms), **QOpenGLWidget**, and **CMake** (compatible with **Qt Creator**, **GCC/MinGW**, and **MSVC** on **Linux** and **Windows**).

> **Prototype Disclaimer:** This application is a **frontend-only prototype**. It does **not** execute a backend solver, parse binary `.cgns` meshes, generate meshes, or connect to an external database. All meshes, solver runs, residual histories, scalar/vector fields, and verification benchmarks use clearly labelled demonstration/mock data.

---

## Table of Contents

1. [Supported Numerical Methods & Engines](#supported-numerical-methods--engines)
2. [Built-In Demonstration Projects](#built-in-demonstration-projects)
3. [Workspace Layout & Glassmorphism UI](#workspace-layout--glassmorphism-ui)
4. [10-Module Simulation Workflow](#10-module-simulation-workflow)
5. [3D Viewport & Interactive Residual Plots](#3d-viewport--interactive-residual-plots)
6. [Validation, Persistence & Undo/Redo](#validation-persistence--undoredo)
7. [Keyboard Shortcuts](#keyboard-shortcuts)
8. [Project Architecture & File Map](#project-architecture--file-map)
9. [Build & Run](#build--run)
10. [Connecting a Real Solver Backend](#connecting-a-real-solver-backend)

---

## Supported Numerical Methods & Engines

Every project is bound to one numerical method and its corresponding solver adapter, with capability checking enforced dynamically by [`CapabilityRegistry`](src/core/CapabilityRegistry.h):

| Method | Solver Engine | Mesh Support | Simulation & Physics Highlights |
| --- | --- | --- | --- |
| **FVM** (Finite Volume) | **OpenFOAM** | Structured & Unstructured | Steady/Transient; Incompressible & Compressible; RANS (`Spalart-Allmaras`, `Standard/RNG/Realizable k-epsilon`, `Standard k-omega`, `k-omega SST`) & LES (`Smagorinsky`, `WALE`, `Dynamic k-equation`); Fluid & Conjugate Heat Transfer (CHT); Single-phase, VOF, and Eulerian multiphase; parallel decomposition |
| **FEM** (Finite Element) | **Elmer FEM** | Structured & Unstructured | Steady/Transient; Incompressible (Compressible requires backend qualification); RANS turbulence (`Spalart-Allmaras`, `Standard k-epsilon`, `k-omega SST`); Fluid & Conjugate Heat Transfer; Single-phase; parallel execution |
| **FDM** (Finite Difference) | **OpenSBLI** | **Structured grids only** | Transient compressible/shock-dominated flows; LES (RANS & incompressible flows require backend qualification); Fluid heat transfer; Single-phase; parallel execution |

Unsupported options are automatically disabled in combo boxes with tooltip explanations, and incompatible combinations are flagged in **Errors & Warnings** before a run can start.

---

## Built-In Demonstration Projects

On first launch (or via **Application Settings → Restore Factory Demonstration Projects**), NSTL CFD loads three pre-configured cases from [`DemoData`](src/core/DemoData.cpp):

1. **Demo 1: Incompressible Pipe Flow (FVM)** — Steady turbulent pipe flow in water (`SampleGeometryType::Pipe`, `OpenFOAM`).
2. **Demo 2: Thermal-Fluid Conjugate Heat Transfer (FEM)** — Steady laminar conjugate heat transfer over an aluminium heat sink in air (`SampleGeometryType::HeatedBlock`, `Elmer FEM`).
3. **Demo 3: Structured-Grid Compressible Flow (FDM)** — Transient compressible LES flow over a curvilinear channel bump in air (`SampleGeometryType::ChannelBump`, `OpenSBLI`).

---

## Workspace Layout & Glassmorphism UI

The workbench uses a **Glassmorphism** design system implemented in [`Theme`](src/ui/Theme.h) / [`Theme.cpp`](src/ui/Theme.cpp) supporting both **Light** and **Dark** themes:

- **Ambient Backdrop**: Multi-stop diagonal gradients with soft radial glow orbs painted on the main window and dialogs (`Theme::paintAmbientBackdrop`).
- **Frosted Glass Chrome**: Translucent panels, docks, toolbars, menus, input fields, cards, banners, status chips, and tabs with specular edge highlights (`glassPanel`, `glassField`, `glassEdge`, `glassInnerHighlight`).
- **4-Area Dockable Workbench** ([`MainWindow.ui`](ui/MainWindow.ui)):
  - **Left Dock (`Simulation`)**: Active project switcher, readiness progress bar (`X/Y ready`), live tree filter, and the 10-module object tree (`SimulationTree`) with inline status icons, region visibility checkboxes, and results displayer toggles.
  - **Center (`Viewport`)**: `Geometry Scene` and `Scalar Scene` tabs, render-mode & camera toolbar, OpenGL 3D canvas (`CfdGlCanvas`), and frosted glass HUD overlays (`Theme::paintGlassCard`).
  - **Right Dock (`Properties`)**: Active module header, status chip (`Ready` / `Running` / `Warning` / `Error` / `Not set`), collapsible contextual help (`?`), **Use Recommended**, **Reset** (Undo), and **Apply** (Save). Can be moved to the left stack via **View → Properties on Right Side**.
  - **Bottom Dock (`Output`)**:
    - **Solver Console** — timestamped HTML log (`info`, `success`, `warning`, `error`).
    - **Residual Plots (Simulated)** — interactive logarithmic convergence plot (`ResidualPlotWidget`).
    - **Progress** — solver run status, percentage bar, iteration counter, and simulated elapsed time.
    - **Messages** — structured event list.
    - **Errors & Warnings** — live validation issues; double-click an issue to jump directly to its module.

---

## 10-Module Simulation Workflow

All 10 property pages live in [`WorkflowModules.h`](src/ui/WorkflowModules.h) / [`WorkflowModules.cpp`](src/ui/WorkflowModules.cpp):

| # | Module | Purpose |
| --- | --- | --- |
| 0 | **Project** | Metadata, numerical method/engine summary, saved project list (New, Duplicate, Rename, Delete), and JSON import/export |
| 1 | **Mesh** | Drag-and-drop / browse `.cgns` metadata loader (or sample demo geometry), node/cell/face counts, bounding box, region visibility toggles, and simulated mesh quality check |
| 2 | **Physics** | Steady vs. transient, incompressible vs. compressible, laminar vs. RANS/LES turbulence models & constants, fluid/CHT energy equation, single/VOF/Eulerian multiphase, and gravity vector |
| 3 | **Materials** | Predefined library (`Air`, `Water`, `Nitrogen`, `Engine Oil`, `Aluminium`, `Stainless Steel`), custom properties (density, viscosity laws, Cp, thermal conductivity), and region-to-material assignment |
| 4 | **Boundary Conditions** | Interactive per-patch BC assignment (`velocity_inlet`, `pressure_outlet`, `no_slip_wall`, `adiabatic_wall`, `fixed_temperature`, `symmetry`, `far_field`, `outflow`, etc.) synchronized with 3D patch picking |
| 5 | **Initial Conditions** | Uniform or region-based initialization for velocity, pressure, temperature, density, turbulence quantities (`k`, `epsilon`, `omega`), and phase volume fraction |
| 6 | **Numerical Settings** | Engine-specific discretization & solver controls: FVM schemes/coupling/under-relaxation, FEM element order/stabilization/linear & nonlinear solvers, FDM stencil/accuracy/time integration/shock filter |
| 7 | **Solver** | Iteration count, convergence criteria, time step / Courant-based adaptive stepping, serial vs. parallel core count & decomposition method, and run controls |
| 8 | **Results** | Scalar variable selector, colormaps (`Turbo`, `Plasma`, etc.), contour levels, auto/manual scale, vectors, streamlines, mesh edges, slice plane, iso-surface, probe point, and engineering output summary |
| 9 | **Verification & Validation** | Benchmark case selector with [`BenchmarkChartWidget`](src/ui/BenchmarkChartWidget.h) comparing reference curves against simulated results |

---

## 3D Viewport & Interactive Residual Plots

### 3D Viewport ([`CfdViewport3D`](src/viewport/CfdViewport3D.h))
- **Mouse controls**: Left-drag to orbit, Right/Middle-drag to pan, Wheel to zoom, Left-click a geometry patch to select it (syncs with **Simulation** tree and **Boundary Conditions**).
- **Display modes**: Surface, Wireframe, Surface + Edges (remembered independently per scene tab).
- **Camera presets**: Isometric, Front, Rear, Top, Bottom, Fit View, Reset View (smoothly animated), plus PNG screenshot export (`Save Screenshot...`).
- **HUD overlays**: Data-origin badge, mouse hint, selected patch badge, 3D orientation triad, scalar colorbar legend, probe callout, and iso-surface readout.

### Residual Plot ([`ResidualPlotWidget`](src/ui/ResidualPlotWidget.h))
- **Logarithmic scale** (`1e-8` to `1e0`) with target residual dashed line and curves for `Continuity`, `Velocity X/Y/Z`, `Pressure`, `Temperature`, `Energy`, `Turb. k`, `Epsilon`, and `Omega`.
- **Interactions**: Drag horizontally to zoom a range, scroll wheel to zoom around the cursor, double-click to reset zoom, hover for an exact per-iteration glass readout card.
- **Tools**: Toggle individual curves, **Pause** live updates, **Last 50%** zoom toggle, **CSV** data export, and **PNG** image export.

---

## Validation, Persistence & Undo/Redo

- **Readiness & Validation** ([`ProjectValidator`](src/core/Validation.h)): Continuously validates required settings and engine capabilities; blocks **Run (Sim)** when errors exist and lists all issues under **Errors & Warnings**.
- **Workspace Persistence** ([`ProjectSerializer`](src/core/ProjectSerializer.h)): Automatically saves/loads the full multi-project workspace JSON (`nstl_cfd_workspace.json`) in Qt's `QStandardPaths::AppDataLocation`. Individual projects can also be exported/imported as `.nstl-cfd.json` files.
- **UI Preferences** (`QSettings`): Persists Dark Mode (`ui/darkMode`), 3D Axes visibility (`ui/showAxes`), and Properties dock side (`ui/propertiesOnRight`).
- **Undo / Redo**: Project mutations record up to **25** undo snapshots per active project (cleared cleanly when switching projects).

---

## Keyboard Shortcuts

| Shortcut | Action |
| --- | --- |
| `Ctrl+N` | New Project |
| `Ctrl+O` | Open / Import Project JSON |
| `Ctrl+S` | Save Project |
| `Ctrl+Shift+S` | Save As (Export JSON) |
| `Ctrl+Z` / `Ctrl+Y` | Undo / Redo |
| `F7` | Validate Configuration |
| `F8` | Initialize Solution |
| `F5` | Run Simulated Solver |
| `F6` | Pause Simulated Solver |
| `Shift+F6` | Resume Simulated Solver |
| `Shift+F5` | Stop Simulated Solver |
| `Ctrl+Shift+F5` | Restart Simulated Solver |

---

## Project Architecture & File Map

```text
.
├── CMakeLists.txt                     # CMake 3.21+ / C++20 build definition (AUTOUIC/AUTOMOC/AUTORCC)
├── resources/
│   ├── ui.qrc                         # Qt resource bundle for light/dark checkbox & arrow PNGs
│   └── *.png                          # Light & dark UI indicator assets (@1x, @2x, @3x)
├── ui/
│   ├── MainWindow.ui                  # Main workbench layout, menus, status bar, and 3 docks
│   ├── NewProjectDialog.ui            # New project wizard with FVM/FEM/FDM method cards
│   └── SettingsDialog.ui              # Dark mode, 3D axes, and restore factory demos dialog
└── src/
    ├── main.cpp                       # QSurfaceFormat (4x MSAA, 24-bit depth), Fusion style, app entry
    ├── core/
    │   ├── CfdTypes.h                 # All domain structs, enums, and project data model
    │   ├── CapabilityRegistry.{h,cpp} # Solver capability matrix (OpenFOAM, Elmer FEM, OpenSBLI)
    │   ├── DemoData.{h,cpp}           # Predefined materials, 3 demo meshes/projects, residuals
    │   ├── ProjectSerializer.{h,cpp}  # JSON project & workspace serialization
    │   ├── RecommendedSettings.{h,cpp}# "Use Recommended" defaults per module & engine
    │   ├── SolverAdapter.{h,cpp}      # ISolverAdapter interface + mock FVM/FEM/FDM implementations
    │   └── Validation.{h,cpp}         # Cross-module validation & readiness scoring
    ├── viewport/
    │   ├── CfdViewport3D.{h,cpp}      # OpenGL 3D scene canvas, picking, camera, & glass HUD
    │   ├── ColorMaps.h                # Scientific colormap sampling (Turbo, Plasma, etc.)
    │   └── DemoScene.{h,cpp}          # Procedural 3D geometries & analytic scalar/vector fields
    └── ui/
        ├── MainWindow.{h,cpp}         # Workbench controller, solver timer loop, undo/redo, theme
        ├── WorkflowModules.{h,cpp}    # The 10 workflow module property pages
        ├── SimulationTree.{h,cpp}     # Left workflow tree & custom right-aligned detail delegate
        ├── ResidualPlotWidget.{h,cpp} # Logarithmic residual canvas, zoom, hover, CSV/PNG export
        ├── BenchmarkChartWidget.{h,cpp}# Reference vs. simulation verification plot
        ├── NewProjectDialog.{h,cpp}   # New project creation dialog
        ├── SettingsDialog.{h,cpp}     # Application preferences dialog
        ├── Theme.{h,cpp}              # Light/Dark Glassmorphism palette, QSS, & paint helpers
        ├── IconFactory.{h,cpp}        # Vector QIconEngine rendering theme-aware 24x24 icons
        ├── HelpTexts.{h,cpp}          # Contextual module help & widget tooltips
        ├── FormBinder.h               # Declarative widget-to-model binding helpers
        └── UiKit.{h,cpp}              # CollapsibleSection, ScientificSpinBox, KeyValueGrid, helpers
```

---

## Build & Run

### Linux (GCC + Qt 6 + Ninja)

```bash
cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=/home/user/Qt/6.12.1/gcc_64
cmake --build build/linux
./build/linux/nstl_cfd
```

### Windows (Qt 6 + MinGW / Ninja)

```powershell
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/mingw_64" -DCMAKE_C_COMPILER="C:/Qt/Tools/mingw1510_64/bin/gcc.exe" -DCMAKE_CXX_COMPILER="C:/Qt/Tools/mingw1510_64/bin/g++.exe"
cmake --build build
```

### Qt Creator

1. Open `CMakeLists.txt` directly in **Qt Creator**.
2. Select your **Qt 6 Desktop** kit (e.g., `Desktop Qt 6.12.1`).
3. Click **Build & Run**. Edit `.ui` forms in **Qt Designer** under `ui/`.
4. **If you moved or copied this folder from another path**, run **Build → Clear CMake Configuration** (or delete stale files in `build/<KitName>/` and reconfigure) so `CMakeCache.txt` points to the current directory.

---

## Connecting a Real Solver Backend

1. Implement [`ISolverAdapter`](src/core/SolverAdapter.h) for your backend (`OpenFOAM`, `ElmerFEM`, or `OpenSBLI`) to generate real solver case files in `prepareInputConfiguration()`, spawn/control the solver process, and stream real residuals/outputs in `retrieveResiduals()` and `retrieveResults()`.
2. Replace the procedural mesh and field functions in [`DemoScene`](src/viewport/DemoScene.h) with a real mesh/field loader (for example, CGNS/VTK).
3. Update [`Theme`](src/ui/Theme.h) if you want to customize Light/Dark Glassmorphism color tokens, translucency, or QSS rules in one central place.
