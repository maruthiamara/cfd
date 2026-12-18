cmake_minimum_required(VERSION 3.21)

project(nstl_cfd VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_AUTOUIC_SEARCH_PATHS ${CMAKE_CURRENT_SOURCE_DIR}/ui)

find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGLWidgets)

set(CORE_SOURCES
    src/core/CfdTypes.h
    src/core/CapabilityRegistry.h
    src/core/CapabilityRegistry.cpp
    src/core/Validation.h
    src/core/Validation.cpp
    src/core/SolverAdapter.h
    src/core/SolverAdapter.cpp
    src/core/DemoData.h
    src/core/DemoData.cpp
    src/core/RecommendedSettings.h
    src/core/RecommendedSettings.cpp
    src/core/ProjectSerializer.h
    src/core/ProjectSerializer.cpp
)

set(VIEWPORT_SOURCES
    src/viewport/ColorMaps.h
    src/viewport/DemoScene.h
    src/viewport/DemoScene.cpp
    src/viewport/CfdViewport3D.h
    src/viewport/CfdViewport3D.cpp
)

set(UI_SOURCES
    src/ui/Theme.h
    src/ui/Theme.cpp
    src/ui/IconFactory.h
    src/ui/IconFactory.cpp
    src/ui/FormBinder.h
    src/ui/HelpTexts.h
    src/ui/HelpTexts.cpp
    src/ui/UiKit.h
    src/ui/UiKit.cpp
    src/ui/SimulationTree.h
    src/ui/SimulationTree.cpp
    src/ui/ResidualPlotWidget.h
    src/ui/ResidualPlotWidget.cpp
    src/ui/BenchmarkChartWidget.h
    src/ui/BenchmarkChartWidget.cpp
    src/ui/WorkflowModules.h
    src/ui/WorkflowModules.cpp
    src/ui/NewProjectDialog.h
    src/ui/NewProjectDialog.cpp
    src/ui/LoadingPage.h
    src/ui/LoadingPage.cpp
    src/ui/SettingsDialog.h
    src/ui/SettingsDialog.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    ui/MainWindow.ui
    ui/NewProjectDialog.ui
    ui/SettingsDialog.ui
    resources/ui.qrc
)

qt_add_executable(nstl_cfd
    src/main.cpp
    ${CORE_SOURCES}
    ${VIEWPORT_SOURCES}
    ${UI_SOURCES}
)

target_include_directories(nstl_cfd PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(nstl_cfd PRIVATE
    Qt6::Widgets
    Qt6::OpenGLWidgets
)

if(WIN32)
    # Link system OpenGL on Windows (GCC/MinGW or MSVC)
    target_link_libraries(nstl_cfd PRIVATE opengl32)
    set_target_properties(nstl_cfd PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

if(MSVC)
    target_compile_options(nstl_cfd PRIVATE /W4 /permissive-)
else()
    target_compile_options(nstl_cfd PRIVATE -Wall -Wextra -Wpedantic)
endif()
