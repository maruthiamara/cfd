#pragma once

#include "DemoScene.h"
#include "core/CfdTypes.h"
#include <QMap>
#include <QMatrix4x4>
#include <QOpenGLFunctions>
#include <QOpenGLWidget>
#include <QPoint>
#include <QWidget>

class QAction;
class QTabBar;
class QToolBar;
class QVariantAnimation;

namespace nstl::cfd {

class CfdGlCanvas final : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT
public:
    explicit CfdGlCanvas(QWidget* parent = nullptr);

    void setProject(const CfdProject& project, bool resultsMode, const QString& selectedPatchId);
    void setRenderMode(ViewportRenderMode mode);
    void setCameraPreset(CameraPreset preset);
    void fitToView();
    void setShowAxes(bool show);

signals:
    void patchClicked(const QString& patchId);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    QMatrix4x4 projectionMatrix() const;
    QMatrix4x4 viewMatrix() const;
    double fitDistance() const;
    bool surfaceVisible(const SceneSurface& s) const;
    bool surfaceTranslucent(const SceneSurface& s) const;
    QString patchIdOf(const SceneSurface& s) const;
    QString pickPatch(const QPoint& pos) const;
    double normalizedScalar(const Vec3& p) const;
    void scalarRange(double& minV, double& maxV) const;

    void drawBackground();
    void drawAxes();
    void drawSurfaces(bool translucentPass);
    void drawQuads(const QVector<SceneVertex>& quads, bool contoured);
    void drawPostProcessing();
    void updateColorTexture();

    void paintOverlay(QPainter& p, const QMatrix4x4& view, const QMatrix4x4& proj);
    void paintTriad(QPainter& p);
    void paintLegend(QPainter& p);

    CfdProject m_project;
    bool m_resultsMode = false;
    QString m_selectedPatchId;
    ViewportRenderMode m_renderMode = ViewportRenderMode::SurfaceWithEdges;
    bool m_showAxes = true;

    QVector<SceneSurface> m_surfaces;
    bool m_surfacesValid = false;
    SampleGeometryType m_surfaceType = SampleGeometryType::Pipe;
    unsigned int m_colorTex = 0;
    QString m_isoKey;                 // what the cached iso-surface was built for
    QVector<SceneVertex> m_isoQuads;

    float m_yaw = 38.0f;
    float m_pitch = 24.0f;
    float m_distance = 5.2f;
    float m_panX = 0.0f;
    float m_panY = 0.0f;
    bool m_autoFit = true;     // follow window size until the user moves the camera
    QVariantAnimation* m_cameraAnim = nullptr;
    QPoint m_lastPos;
    QPoint m_pressPos;
};

class CfdViewportContainer final : public QWidget {
    Q_OBJECT
public:
    explicit CfdViewportContainer(QWidget* parent = nullptr);

    void updateState(const CfdProject& project, const QString& selectedPatchId);
    void setShowAxes(bool show);
    void setResultsScene(bool results);
    QString saveScreenshot(); // returns the file name, empty if cancelled

signals:
    void patchSelected(const QString& patchId);

private:
    void refreshCanvas();

    QTabBar* m_sceneTabs = nullptr;
    std::array<ViewportRenderMode, 2> m_sceneModes{ViewportRenderMode::SurfaceWithEdges, ViewportRenderMode::Surface};
    QMap<int, QAction*> m_modeActions;
    CfdGlCanvas* m_canvas = nullptr;
    CfdProject m_project;
    QString m_selectedPatchId;
};

} // namespace nstl::cfd
