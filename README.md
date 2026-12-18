# NSTL CFD — Unified Engineering Simulation Desktop Prototype (C++20 / Qt 6)

**One interface. Multiple computational engines. One unified simulation workflow.**

NSTL CFD is a native desktop Computational Fluid Dynamics (CFD) frontend prototype built with **C++20**, **Qt 6**, **Qt Widgets**, **Qt Designer** (`.ui` forms), **QOpenGLWidget**, and **CMake** (compatible with **Qt Creator**, **GCC/MinGW**, and **MSVC** on **Windows** and **Linux**).

It provides a unified workflow across three numerical methods and open-source solver adapters:
- **FVM** — OpenFOAM
- **FEM** — Elmer FEM
- **FDM** — OpenSBLI

> **Prototype Disclaimer:** This application is a **frontend-only prototype**. It does **not** include a backend server, database, CGNS binary parser, mesh generator, or actual CFD solver. All meshes, solver executions, residual histories, result fields, and verification benchmarks use clearly labelled demonstration/mock data.

---

## Build & Run (CMake + Qt 6)

### Windows (Qt 6 + MinGW / Ninja)
```powershell
cmake -B build -G Ninja -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/mingw_64" -DCMAKE_C_COMPILER="C:/Qt/Tools/mingw1510_64/bin/gcc.exe" -DCMAKE_CXX_COMPILER="C:/Qt/Tools/mingw1510_64/bin/g++.exe"
cmake --build build
```

### Linux (GCC + Qt 6)
```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/nstl_cfd
```

### Qt Creator
Open `CMakeLists.txt` directly in **Qt Creator**, select your Qt 6 Desktop kit, and click **Build & Run**. Edit `.ui` forms directly in **Qt Designer** under `ui/`.

---

## Interface layout

| Area | Contents |
| --- | --- |
| Left: **Simulation** | Active project, readiness with open issues, filter, and the object tree (10 workflow modules with live patches, regions, models, displayers and benchmarks) |
| Centre | Geometry Scene and Scalar Scene tabs, display modes, camera views, screenshot |
| Right: **Properties** | Settings of the selected module, contextual help (? button), Use Recommended, Reset (undo last change), Apply (save). Turn off View > Properties on Right Side to stack it under the tree |
| Bottom: **Output** | Solver console, residual plots, progress, messages, errors and warnings |

Shortcuts: F5 run, Shift+F5 stop, F6 pause, Shift+F6 resume, F7 validate, F8 initialize.
Residual plot: drag to zoom, scroll to zoom at the pointer, double-click to reset.
Tools > Simulate Divergence on Next Run demonstrates a failed run.

## Where to change things

- `ui/*.ui` - window and dialog forms. `workflowTree` is promoted to `SimulationTree`; Designer shows it as a plain tree.
- `src/ui/Theme.*` - all colours and the style sheet, light and dark.
- `src/ui/HelpTexts.*` - every parameter tooltip, recommended value and module help text.
- `src/ui/FormBinder.h` - connects a control to one field of the project model.
- `src/ui/WorkflowModules.*` - the ten module pages.
- `src/ui/IconFactory.*`, `src/ui/UiKit.*`, `src/ui/SimulationTree.*` - icons, shared widgets, tree.
- `src/core/CapabilityRegistry.*` - what each engine and scheme supports. Options are disabled or marked from here.
- `src/core/RecommendedSettings.*` - recommended starting values.
- `src/core/SolverAdapter.*` - one mock adapter per engine. Replace an adapter class to connect a real backend.
- `src/viewport/DemoScene.*` - demonstration geometry and analytic demonstration fields.
