#include "CfdViewport3D.h"
#include "ColorMaps.h"
#include "ui/IconFactory.h"
#include "ui/Theme.h"
#include <QActionGroup>
#include <QtMath>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QTabBar>
#include <QToolBar>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWheelEvent>
#include <cmath>
#include <limits>

namespace nstl::cfd {

namespace {
constexpr double kFovY = 34.0;
constexpr int kTexWidth = 256;

void setGlColor(const QColor& c, float alpha = 1.0f) {
    glColor4f(c.redF(), c.greenF(), c.blueF(), alpha);
}
} // namespace

CfdGlCanvas::CfdGlCanvas(QWidget* parent) : QOpenGLWidget(parent), m_cameraAnim(new QVariantAnimation(this)) {
    setMinimumSize(320, 240);
    m_cameraAnim->setDuration(260);
    m_cameraAnim->setEasingCurve(QEasingCurve::InOutCubic);
    connect(m_cameraAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        const QPointF a = v.toPointF();
        m_yaw = static_cast<float>(a.x());
        m_pitch = static_cast<float>(a.y());
        update();
    });
}

void CfdGlCanvas::setProject(const CfdProject& project, bool resultsMode, const QString& selectedPatchId) {
    m_project = project;
    m_resultsMode = resultsMode;
    m_selectedPatchId = selectedPatchId;
    if (!m_surfacesValid || m_surfaceType != project.mesh.sampleGeometryType) {
        m_surfaceType = project.mesh.sampleGeometryType;
        m_surfaces = DemoScene::buildSurfaces(m_surfaceType);
        m_surfacesValid = true;
    }
    update();
}

void CfdGlCanvas::setRenderMode(ViewportRenderMode mode) {
    m_renderMode = mode;
    update();
}

void CfdGlCanvas::setCameraPreset(CameraPreset preset) {
    float yaw = 38.0f, pitch = 24.0f;
    switch (preset) {
        case CameraPreset::Isometric: break;
        case CameraPreset::Front:  yaw = 0.0f;   pitch = 0.0f;   break;
        case CameraPreset::Rear:   yaw = 180.0f; pitch = 0.0f;   break;
        case CameraPreset::Top:    yaw = 0.0f;   pitch = 89.0f;  break;
        case CameraPreset::Bottom: yaw = 0.0f;   pitch = -89.0f; break;
    }
    m_panX = m_panY = 0.0f;
    m_autoFit = true;
    // turn the short way round
    m_yaw = static_cast<float>(yaw + std::remainder(m_yaw - yaw, 360.0f));
    m_cameraAnim->stop();
    m_cameraAnim->setStartValue(QPointF(m_yaw, m_pitch));
    m_cameraAnim->setEndValue(QPointF(yaw, pitch));
    m_cameraAnim->start();
}

void CfdGlCanvas::fitToView() {
    m_panX = m_panY = 0.0f;
    m_autoFit = true;
    update();
}

void CfdGlCanvas::setShowAxes(bool show) {
    m_showAxes = show;
    update();
}

// ---------------------------------------------------------------------------
// Camera
// ---------------------------------------------------------------------------
double CfdGlCanvas::fitDistance() const {
    const Vec3 h = DemoScene::halfExtents(m_project.mesh.sampleGeometryType);
    QMatrix4x4 rot;
    rot.rotate(m_pitch, 1, 0, 0);
    rot.rotate(m_yaw, 0, 1, 0);
    const double tanY = std::tan(kFovY * M_PI / 360.0);
    const double tanX = tanY * width() / std::max(1, height());
    double d = 1.5;
    for (int i = 0; i < 8; ++i) {
        const QVector3D c = rot.map(QVector3D(i & 1 ? h[0] : -h[0], i & 2 ? h[1] : -h[1], i & 4 ? h[2] : -h[2]));
        d = std::max({d, c.z() + std::abs(c.x()) / (tanX * 0.86), c.z() + std::abs(c.y()) / (tanY * 0.66)});
    }
    return d;
}

QMatrix4x4 CfdGlCanvas::projectionMatrix() const {
    QMatrix4x4 m;
    m.perspective(static_cast<float>(kFovY), static_cast<float>(width()) / std::max(1, height()), 0.05f, 100.0f);
    return m;
}

QMatrix4x4 CfdGlCanvas::viewMatrix() const {
    QMatrix4x4 m;
    m.translate(m_panX, m_panY, -m_distance);
    m.rotate(m_pitch, 1, 0, 0);
    m.rotate(m_yaw, 0, 1, 0);
    return m;
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------
void CfdGlCanvas::initializeGL() {
    initializeOpenGLFunctions();
    GLuint tex = 0;
    glGenTextures(1, &tex);
    m_colorTex = tex;
}

void CfdGlCanvas::resizeGL(int, int) {}

void CfdGlCanvas::paintGL() {
    if (m_autoFit) m_distance = static_cast<float>(fitDistance());
    const QMatrix4x4 proj = projectionMatrix();
    const QMatrix4x4 view = viewMatrix();

    // QPainter (used for the overlay) leaves its own GL state behind, so every
    // frame starts from a known state.
    glUseProgram(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    drawBackground();
    glEnable(GL_DEPTH_TEST);

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proj.constData());
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // Soft head light plus a fill from below, fixed to the camera.
    const GLfloat key[4] = {-0.35f, 0.75f, 0.85f, 0.0f};
    const GLfloat fill[4] = {0.6f, -0.5f, 0.4f, 0.0f};
    const GLfloat keyCol[4] = {0.52f, 0.52f, 0.52f, 1.0f};
    const GLfloat fillCol[4] = {0.16f, 0.17f, 0.19f, 1.0f};
    const GLfloat ambient[4] = {0.62f, 0.62f, 0.63f, 1.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, key);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, keyCol);
    glLightfv(GL_LIGHT1, GL_POSITION, fill);
    glLightfv(GL_LIGHT1, GL_DIFFUSE, fillCol);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambient);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_COLOR_MATERIAL);

    glLoadMatrixf(view.constData());

    if (m_showAxes && m_project.mesh.loaded) drawAxes();
    if (m_project.mesh.loaded) {
        if (m_resultsMode) updateColorTexture();
        drawSurfaces(false);
        if (m_resultsMode) drawPostProcessing();
        glDepthMask(GL_FALSE);
        drawSurfaces(true);
        glDepthMask(GL_TRUE);
    }
    glDisable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    paintOverlay(p, view, proj);
}

void CfdGlCanvas::drawBackground() {
    const auto& c = Theme::colors();
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glBegin(GL_QUADS);
    setGlColor(c.sceneBottom); glVertex2f(-1, -1); glVertex2f(1, -1);
    setGlColor(c.sceneTop);    glVertex2f(1, 1);   glVertex2f(-1, 1);
    glEnd();
}

void CfdGlCanvas::drawAxes() {
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glColor3f(0.85f, 0.22f, 0.20f); glVertex3f(0, 0, 0); glVertex3f(1.2f, 0, 0);
    glColor3f(0.18f, 0.66f, 0.30f); glVertex3f(0, 0, 0); glVertex3f(0, 1.0f, 0);
    glColor3f(0.20f, 0.42f, 0.92f); glVertex3f(0, 0, 0); glVertex3f(0, 0, 1.0f);
    glEnd();
    glLineWidth(1.0f);
}

void CfdGlCanvas::scalarRange(double& minV, double& maxV) const {
    const auto& rc = m_project.resultsConfig;
    const auto meta = metaForVariable(rc.selectedVariable);
    minV = rc.autoScale ? meta.defaultMin : rc.minValue;
    maxV = rc.autoScale ? meta.defaultMax : rc.maxValue;
}

double CfdGlCanvas::normalizedScalar(const Vec3& p) const {
    double minV = 0.0, maxV = 1.0;
    scalarRange(minV, maxV);
    const double val = DemoScene::scalar(p, m_project.resultsConfig.selectedVariable,
                                         m_project.mesh.sampleGeometryType, m_project.resultsConfig.timeStepIndex);
    // keep half a texel from the edge so that wrapping never bleeds max into min
    return std::clamp((val - minV) / std::max(1e-9, maxV - minV), 0.003, 0.997);
}

void CfdGlCanvas::updateColorTexture() {
    std::array<unsigned char, kTexWidth * 3> px{};
    for (int i = 0; i < kTexWidth; ++i) {
        const auto rgb = sampleColorMap(m_project.resultsConfig.colorMap, (i + 0.5) / kTexWidth,
                                        m_project.resultsConfig.contourLevels);
        for (int k = 0; k < 3; ++k) px[i * 3 + k] = static_cast<unsigned char>(rgb[k] * 255.0f);
    }
    glBindTexture(GL_TEXTURE_2D, m_colorTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, kTexWidth, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4); // QPainter's glyph cache relies on the default
    glBindTexture(GL_TEXTURE_2D, 0);
}

QString CfdGlCanvas::patchIdOf(const SceneSurface& s) const {
    const auto& patches = m_project.mesh.patches;
    return s.patchIndex >= 0 && s.patchIndex < patches.size() ? patches[s.patchIndex].id : QString();
}

bool CfdGlCanvas::surfaceVisible(const SceneSurface& s) const {
    const auto& mesh = m_project.mesh;
    if (m_resultsMode && !m_project.resultsConfig.showSurface) return false;
    if (s.regionIndex < mesh.regions.size() && !mesh.regions[s.regionIndex].visible) return false;
    if (s.patchIndex < mesh.patches.size() && !mesh.patches[s.patchIndex].visible) return false;
    if (s.onlyWhenSelected && (m_resultsMode || patchIdOf(s) != m_selectedPatchId)) return false;
    return true;
}

bool CfdGlCanvas::surfaceTranslucent(const SceneSurface& s) const {
    if (m_resultsMode && m_project.resultsConfig.opacity < 0.85) return true;
    if (!s.enclosure) return false;
    if (m_project.mesh.sampleGeometryType != SampleGeometryType::Pipe) return true;
    // The pipe wall hides everything inside it: ghost it only when there is something to see.
    const auto& rc = m_project.resultsConfig;
    return s.onlyWhenSelected || (m_resultsMode && (rc.showSlicePlane || rc.showStreamlines || rc.showVectorPlot || rc.probeEnabled || rc.showIsoSurface));
}

void CfdGlCanvas::drawQuads(const QVector<SceneVertex>& quads, bool contoured) {
    glBegin(GL_QUADS);
    for (const auto& v : quads) {
        if (contoured) glTexCoord2f(static_cast<float>(normalizedScalar(v.pos)), 0.5f);
        glNormal3f(v.normal[0], v.normal[1], v.normal[2]);
        glVertex3f(v.pos[0], v.pos[1], v.pos[2]);
    }
    glEnd();
}

void CfdGlCanvas::drawSurfaces(bool translucentPass) {
    const auto& rc = m_project.resultsConfig;
    const bool wire = m_renderMode == ViewportRenderMode::Wireframe;
    const bool edges = !wire && (m_renderMode == ViewportRenderMode::SurfaceWithEdges || (m_resultsMode && rc.showMeshOverlay));
    const bool contoured = m_resultsMode && rc.showScalarContours;

    for (const auto& s : m_surfaces) {
        if (!surfaceVisible(s) || surfaceTranslucent(s) != translucentPass) continue;
        const bool selected = !m_resultsMode && !m_selectedPatchId.isEmpty() && patchIdOf(s) == m_selectedPatchId;
        QColor base = s.patchIndex < m_project.mesh.patches.size() ? QColor(m_project.mesh.patches[s.patchIndex].color)
                                                                   : QColor("#64748b");
        if (s.patchIndex < m_project.mesh.patches.size() && m_project.mesh.patches[s.patchIndex].category == "wall" &&
            s.regionIndex == 0) {
            base = QColor("#a9bac4");
        }
        if (selected) base = Theme::colors().highlight;

        const float opacity = static_cast<float>(rc.opacity);
        float alpha = m_resultsMode ? opacity : 1.0f;
        if (translucentPass) {
            if (m_resultsMode) alpha = s.enclosure ? std::min(opacity, 0.14f) : opacity;
            else alpha = selected ? 0.55f : 0.20f;
        }

        const bool tex = contoured && !selected;
        if (tex) {
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, m_colorTex);
            glColor4f(1.0f, 1.0f, 1.0f, alpha);
        } else {
            setGlColor(base, wire ? std::min(1.0f, alpha + 0.3f) : alpha);
        }
        if (wire) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        else glEnable(GL_LIGHTING);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0f, 1.0f);
        drawQuads(s.quads, tex);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDisable(GL_LIGHTING);
        glDisable(GL_TEXTURE_2D);

        if (edges) {
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glColor4f(0.07f, 0.13f, 0.17f, translucentPass ? 0.16f : 0.34f);
            drawQuads(s.quads, false);
        }
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
}

void CfdGlCanvas::drawPostProcessing() {
    const auto& rc = m_project.resultsConfig;
    const auto type = m_project.mesh.sampleGeometryType;
    glBindTexture(GL_TEXTURE_2D, m_colorTex);
    glColor4f(1, 1, 1, 1);

    if (rc.showSlicePlane) {
        glEnable(GL_TEXTURE_2D);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0f, 1.0f);
        drawQuads(DemoScene::buildSlice(type, rc.slicePlaneAxis, rc.slicePlanePosition), true);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDisable(GL_TEXTURE_2D);
    }

    if (rc.showIsoSurface) {
        double lo = 0.0, hi = 1.0;
        scalarRange(lo, hi);
        const double value = lo + (hi - lo) * rc.isoValueNormalized;
        const QString key = QString("%1|%2|%3|%4").arg(static_cast<int>(type)).arg(rc.selectedVariable).arg(value, 0, 'g', 12).arg(rc.timeStepIndex);
        if (key != m_isoKey) {
            m_isoKey = key;
            m_isoQuads = DemoScene::isoSurface(type, rc.selectedVariable, value, rc.timeStepIndex);
        }
        const auto rgb = sampleColorMap(rc.colorMap, rc.isoValueNormalized, rc.contourLevels);
        glColor4f(rgb[0], rgb[1], rgb[2], 1.0f);
        glEnable(GL_LIGHTING);
        drawQuads(m_isoQuads, false);
        glDisable(GL_LIGHTING);
        glColor4f(1, 1, 1, 1);
    }

    if (rc.showStreamlines) {
        glEnable(GL_TEXTURE_2D);
        glLineWidth(2.4f);
        for (const auto& line : DemoScene::streamlines(type)) {
            glBegin(GL_LINE_STRIP);
            for (const auto& p : line) {
                glTexCoord2f(static_cast<float>(normalizedScalar(p)), 0.5f);
                glVertex3f(p[0], p[1], p[2]);
            }
            glEnd();
        }
        glLineWidth(1.0f);
        glDisable(GL_TEXTURE_2D);
    }

    if (rc.showVectorPlot) {
        // Arrow glyphs on the mid plane, length proportional to velocity
        const Vec3 h = DemoScene::halfExtents(type);
        // On top of a contoured slice the arrows would vanish in their own colour
        if (rc.showSlicePlane) glColor4f(0.05f, 0.09f, 0.12f, 0.9f);
        else glEnable(GL_TEXTURE_2D);
        glLineWidth(1.7f);
        glBegin(GL_LINES);
        for (int i = 0; i < 22; ++i) {
            for (int j = 0; j < 9; ++j) {
                const Vec3 p = {h[0] * (-0.96f + 1.86f * i / 21.0f), h[1] * (-0.9f + 1.8f * j / 8.0f), 0.0f};
                if (!DemoScene::insideFluid(p, type)) continue;
                const Vec3 v = DemoScene::velocity(p, type, rc.timeStepIndex);
                const float mag = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                if (mag < 1e-4f) continue;
                const float len = 0.17f * std::min(1.2f, mag / (type == SampleGeometryType::ChannelBump ? 1.25f : 2.4f));
                const float dx = v[0] / mag, dy = v[1] / mag;
                const Vec3 tip = {p[0] + dx * len, p[1] + dy * len, 0.0f};
                const float hd = len * 0.34f;
                glTexCoord2f(static_cast<float>(normalizedScalar(p)), 0.5f);
                glVertex3f(p[0], p[1], p[2]);
                glVertex3f(tip[0], tip[1], tip[2]);
                for (float side : {-1.0f, 1.0f}) {
                    glVertex3f(tip[0], tip[1], tip[2]);
                    glVertex3f(tip[0] - hd * (dx - side * dy * 0.5f), tip[1] - hd * (dy + side * dx * 0.5f), 0.0f);
                }
            }
        }
        glEnd();
        glColor4f(1, 1, 1, 1);
        glLineWidth(1.0f);
        glDisable(GL_TEXTURE_2D);
    }
}

// ---------------------------------------------------------------------------
// 2D overlay
// ---------------------------------------------------------------------------
void CfdGlCanvas::paintOverlay(QPainter& p, const QMatrix4x4& view, const QMatrix4x4& proj) {
    const auto& c = Theme::colors();
    const bool loaded = m_project.mesh.loaded;
    QColor plate = c.panel;
    plate.setAlpha(225);

    // Data-origin badge
    const QString badge = !loaded ? "No CGNS mesh loaded"
                                  : (m_resultsMode ? "Demo result field (not solver-calculated)" : "Demonstration mesh geometry");
    p.setFont(Theme::uiFont(8.5, true));
    const QRect badgeRect(12, 12, p.fontMetrics().horizontalAdvance(badge) + 20, 24);
    p.setPen(c.warnBorder);
    p.setBrush(c.warnBg);
    p.drawRoundedRect(badgeRect, 4, 4);
    p.setPen(c.warnText);
    p.drawText(badgeRect, Qt::AlignCenter, badge);

    // Mouse hint
    p.setFont(Theme::uiFont(8.0));
    const QString hint = "Left: orbit   Right: pan   Wheel: zoom   Click: select patch";
    const QRect hintRect(width() - p.fontMetrics().horizontalAdvance(hint) - 26, 12, p.fontMetrics().horizontalAdvance(hint) + 14, 22);
    if (hintRect.left() > badgeRect.right() + 12) {
        p.setPen(Qt::NoPen);
        p.setBrush(plate);
        p.drawRoundedRect(hintRect, 4, 4);
        p.setPen(c.muted);
        p.drawText(hintRect, Qt::AlignCenter, hint);
    }

    if (!loaded) {
        p.setPen(c.text);
        p.setFont(Theme::uiFont(13.0, true));
        p.drawText(rect().adjusted(0, -16, 0, -16), Qt::AlignCenter, "No mesh in this simulation");
        p.setFont(Theme::uiFont(9.5));
        p.drawText(rect().adjusted(0, 16, 0, 16), Qt::AlignCenter, "Open Mesh in the tree, then load a .cgns file or a demo mesh.");
    } else if (!m_resultsMode) {
        for (const auto& pt : m_project.mesh.patches) {
            if (pt.id != m_selectedPatchId) continue;
            p.setFont(Theme::uiFont(8.5, true));
            const QString t = pt.name + "  ·  " + pt.category;
            const QRect r(12, 42, p.fontMetrics().horizontalAdvance(t) + 34, 24);
            p.setPen(Qt::NoPen);
            p.setBrush(plate);
            p.drawRoundedRect(r, 4, 4);
            p.setBrush(c.highlight);
            p.drawRoundedRect(QRect(r.left() + 8, r.top() + 7, 10, 10), 2, 2);
            p.setPen(c.text);
            p.drawText(r.adjusted(25, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, t);
        }
    }

    const auto& rc = m_project.resultsConfig;
    if (loaded && m_resultsMode && rc.probeEnabled) {
        const QVector3D world(rc.probePoint[0], rc.probePoint[1], rc.probePoint[2]);
        const QVector3D ndc = (proj * view).map(world);
        const QPointF at((ndc.x() * 0.5 + 0.5) * width(), (0.5 - ndc.y() * 0.5) * height());
        const auto meta = metaForVariable(rc.selectedVariable);
        const double val = DemoScene::scalar({float(world.x()), float(world.y()), float(world.z())}, rc.selectedVariable,
                                             m_project.mesh.sampleGeometryType, rc.timeStepIndex);
        const QString t = QString("Probe (%1, %2, %3):  %4 %5").arg(world.x()).arg(world.y()).arg(world.z())
                              .arg(val, 0, 'g', 5).arg(meta.unit == "-" ? QString() : meta.unit);
        p.setFont(Theme::uiFont(8.5, true));
        const QRectF box(at.x() + 26, at.y() - 58, p.fontMetrics().horizontalAdvance(t) + 18, 24);
        p.setPen(QPen(c.text, 1.2));
        p.drawLine(at, QPointF(box.left() + 10, box.bottom()));
        p.setPen(QPen(Qt::white, 1.5));
        p.setBrush(c.error);
        p.drawEllipse(at, 5, 5);
        p.setPen(c.borderStrong);
        p.setBrush(plate);
        p.drawRoundedRect(box, 4, 4);
        p.setPen(c.text);
        p.drawText(box, Qt::AlignCenter, t);
    }

    if (loaded && m_resultsMode && rc.showIsoSurface) {
        double lo = 0.0, hi = 1.0;
        scalarRange(lo, hi);
        const auto meta = metaForVariable(rc.selectedVariable);
        const QString t = QString("Iso-surface: %1 = %2 %3").arg(meta.label).arg(lo + (hi - lo) * rc.isoValueNormalized, 0, 'g', 5)
                              .arg(meta.unit == "-" ? QString() : meta.unit) + (m_isoQuads.isEmpty() ? "  (value not present in the field)" : "");
        p.setFont(Theme::uiFont(8.5, true));
        const QRect r(12, 42, p.fontMetrics().horizontalAdvance(t) + 18, 24);
        p.setPen(Qt::NoPen);
        p.setBrush(plate);
        p.drawRoundedRect(r, 4, 4);
        p.setPen(c.text);
        p.drawText(r, Qt::AlignCenter, t);
    }

    if (m_showAxes) paintTriad(p);
    if (loaded && m_resultsMode && rc.showLegend) paintLegend(p);
}

void CfdGlCanvas::paintTriad(QPainter& p) {
    QMatrix4x4 rot;
    rot.rotate(m_pitch, 1, 0, 0);
    rot.rotate(m_yaw, 0, 1, 0);
    struct Axis { QVector3D dir; QColor col; QString name; };
    QVector<Axis> axes = {{rot.map(QVector3D(1, 0, 0)), QColor("#d9382f"), "X"},
                          {rot.map(QVector3D(0, 1, 0)), QColor("#2c9c4b"), "Y"},
                          {rot.map(QVector3D(0, 0, 1)), QColor("#3a6fe0"), "Z"}};
    std::sort(axes.begin(), axes.end(), [](const Axis& a, const Axis& b) { return a.dir.z() < b.dir.z(); });
    const QPointF o(54, height() - 54);
    p.setFont(Theme::uiFont(8.5, true));
    for (const auto& a : axes) {
        const QPointF tip = o + QPointF(a.dir.x(), -a.dir.y()) * 32.0;
        p.setPen(QPen(a.col, 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(o, tip);
        p.setPen(Qt::NoPen);
        p.setBrush(a.col);
        p.drawEllipse(tip, 8, 8);
        p.setPen(Qt::white);
        p.drawText(QRectF(tip.x() - 8, tip.y() - 8, 16, 16), Qt::AlignCenter, a.name);
    }
}

void CfdGlCanvas::paintLegend(QPainter& p) {
    const auto& c = Theme::colors();
    const auto& rc = m_project.resultsConfig;
    const auto meta = metaForVariable(rc.selectedVariable);
    double minV = 0.0, maxV = 1.0;
    scalarRange(minV, maxV);

    const int barW = std::clamp(std::min(width() / 2, width() - 180), 160, 440);
    const QRect box(std::max(104, (width() - barW) / 2 - 32), height() - 80, barW + 64, 68);
    QColor plate = c.panel;
    plate.setAlpha(225);
    p.setPen(Qt::NoPen);
    p.setBrush(plate);
    p.drawRoundedRect(box, 6, 6);

    p.setPen(c.text);
    p.setFont(Theme::uiFont(8.5, true));
    const QString unit = meta.unit == "-" ? QString() : QString("  (%1)").arg(meta.unit);
    p.drawText(QRect(box.left(), box.top() + 5, box.width(), 18), Qt::AlignCenter, meta.label + unit);

    const QRect bar(box.left() + 32, box.top() + 26, barW, 14);
    p.setRenderHint(QPainter::Antialiasing, false);
    for (int x = 0; x < barW; ++x) {
        const auto rgb = sampleColorMap(rc.colorMap, (x + 0.5) / barW, rc.contourLevels);
        p.fillRect(bar.left() + x, bar.top(), 1, bar.height(), QColor::fromRgbF(rgb[0], rgb[1], rgb[2]));
    }
    p.setRenderHint(QPainter::Antialiasing);

    p.setPen(c.text);
    p.setFont(Theme::monoFont(8.0));
    for (int i = 0; i <= 4; ++i) {
        const double v = minV + (maxV - minV) * i / 4.0;
        const int x = bar.left() + barW * i / 4;
        p.drawLine(x, bar.bottom() + 1, x, bar.bottom() + 4);
        const QString t = std::abs(maxV) >= 1e4 && std::abs(maxV) < 1e7 ? QString::number(v, 'f', 0) : QString::number(v, 'g', 4);
        p.drawText(QRect(x - 45, bar.bottom() + 4, 90, 16), Qt::AlignCenter, t);
    }
}

// ---------------------------------------------------------------------------
// Interaction
// ---------------------------------------------------------------------------
QString CfdGlCanvas::pickPatch(const QPoint& pos) const {
    if (!m_project.mesh.loaded) return {};
    const QMatrix4x4 inv = (projectionMatrix() * viewMatrix()).inverted();
    const float nx = 2.0f * pos.x() / std::max(1, width()) - 1.0f;
    const float ny = 1.0f - 2.0f * pos.y() / std::max(1, height());
    const QVector3D a = inv.map(QVector3D(nx, ny, -1.0f));
    const QVector3D dir = (inv.map(QVector3D(nx, ny, 1.0f)) - a).normalized();

    auto hitTriangle = [&](const Vec3& p0, const Vec3& p1, const Vec3& p2) -> float {
        const QVector3D v0(p0[0], p0[1], p0[2]), e1 = QVector3D(p1[0], p1[1], p1[2]) - v0, e2 = QVector3D(p2[0], p2[1], p2[2]) - v0;
        const QVector3D h = QVector3D::crossProduct(dir, e2);
        const float det = QVector3D::dotProduct(e1, h);
        if (std::abs(det) < 1e-9f) return -1.0f;
        const QVector3D s = a - v0;
        const float u = QVector3D::dotProduct(s, h) / det;
        if (u < 0.0f || u > 1.0f) return -1.0f;
        const QVector3D q = QVector3D::crossProduct(s, e1);
        const float v = QVector3D::dotProduct(dir, q) / det;
        if (v < 0.0f || u + v > 1.0f) return -1.0f;
        return QVector3D::dotProduct(e2, q) / det;
    };

    // Solid surfaces win over see-through enclosures, so objects inside stay selectable.
    QString best[2];
    float bestT[2] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    for (const auto& s : m_surfaces) {
        if (!surfaceVisible(s)) continue;
        const int cls = surfaceTranslucent(s) ? 1 : 0;
        for (int i = 0; i + 3 < s.quads.size(); i += 4) {
            for (const auto& t : {hitTriangle(s.quads[i].pos, s.quads[i + 1].pos, s.quads[i + 2].pos),
                                  hitTriangle(s.quads[i].pos, s.quads[i + 2].pos, s.quads[i + 3].pos)}) {
                if (t > 0.0f && t < bestT[cls]) {
                    bestT[cls] = t;
                    best[cls] = patchIdOf(s);
                }
            }
        }
    }
    return best[0].isEmpty() ? best[1] : best[0];
}

void CfdGlCanvas::mousePressEvent(QMouseEvent* event) {
    m_lastPos = event->pos();
    m_pressPos = event->pos();
}

void CfdGlCanvas::mouseMoveEvent(QMouseEvent* event) {
    const QPoint delta = event->pos() - m_lastPos;
    m_lastPos = event->pos();
    if (!event->buttons()) return;
    if ((event->pos() - m_pressPos).manhattanLength() >= 3) {
        m_cameraAnim->stop();
        m_autoFit = false;
    }
    if (event->buttons() & Qt::LeftButton) {
        m_yaw += delta.x() * 0.45f;
        m_pitch = std::clamp(m_pitch + delta.y() * 0.45f, -89.5f, 89.5f);
        update();
    } else if (event->buttons() & (Qt::RightButton | Qt::MiddleButton)) {
        // pan one scene unit per unit under the cursor at any zoom level
        const float perPixel = static_cast<float>(2.0 * m_distance * std::tan(kFovY * M_PI / 360.0) / std::max(1, height()));
        m_panX += delta.x() * perPixel;
        m_panY -= delta.y() * perPixel;
        update();
    }
}

void CfdGlCanvas::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton || (event->pos() - m_pressPos).manhattanLength() >= 5) return;
    const QString id = pickPatch(event->pos());
    if (!id.isEmpty()) emit patchClicked(id);
}

void CfdGlCanvas::wheelEvent(QWheelEvent* event) {
    if (event->angleDelta().y() == 0) return;
    m_autoFit = false;
    const float factor = (event->angleDelta().y() > 0) ? 0.9f : 1.1f;
    m_distance = std::clamp(m_distance * factor, 1.0f, 24.0f);
    update();
}

// ---------------------------------------------------------------------------
// Container: scene tabs + view toolbar + canvas
// ---------------------------------------------------------------------------
CfdViewportContainer::CfdViewportContainer(QWidget* parent) : QWidget(parent) {
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    auto* header = new QWidget(this);
    header->setObjectName("sceneHeader");
    header->setAttribute(Qt::WA_StyledBackground);
    auto* hLay = new QHBoxLayout(header);
    hLay->setContentsMargins(4, 0, 4, 0);
    hLay->setSpacing(0);

    m_sceneTabs = new QTabBar(header);
    m_sceneTabs->setObjectName("sceneTabs");
    m_sceneTabs->setDrawBase(false);
    m_sceneTabs->setExpanding(false);
    m_sceneTabs->addTab(IconFactory::icon("mesh"), "Geometry Scene");
    m_sceneTabs->addTab(IconFactory::icon("results"), "Scalar Scene");
    hLay->addWidget(m_sceneTabs);
    hLay->addStretch();

    auto* bar = new QToolBar(header);
    bar->setObjectName("viewToolbar");
    bar->setStyleSheet("QToolBar { border: none; padding: 1px; } QToolButton { padding: 3px; }");
    bar->setIconSize(QSize(18, 18));
    hLay->addWidget(bar);

    m_canvas = new CfdGlCanvas(this);
    m_canvas->setObjectName("glCanvas");
    lay->addWidget(header);
    lay->addWidget(m_canvas, 1);

    auto add = [&](const QString& icon, const QString& text, auto slot) {
        auto* a = bar->addAction(IconFactory::icon(icon), text);
        a->setToolTip(text);
        connect(a, &QAction::triggered, this, slot);
        return a;
    };
    auto* renderGroup = new QActionGroup(this);
    auto addMode = [&](const QString& icon, const QString& text, ViewportRenderMode mode) {
        auto* a = add(icon, text, [this, mode]() {
            m_sceneModes[m_sceneTabs->currentIndex()] = mode;
            m_canvas->setRenderMode(mode);
        });
        a->setCheckable(true);
        m_modeActions.insert(static_cast<int>(mode), a);
        renderGroup->addAction(a);
        return a;
    };
    addMode("surface", "Surface", ViewportRenderMode::Surface);
    addMode("wireframe", "Wireframe", ViewportRenderMode::Wireframe);
    addMode("edges", "Surface + Edges", ViewportRenderMode::SurfaceWithEdges)->setChecked(true);
    bar->addSeparator();
    add("iso", "Isometric View", [this]() { m_canvas->setCameraPreset(CameraPreset::Isometric); });
    add("front", "Front View", [this]() { m_canvas->setCameraPreset(CameraPreset::Front); });
    add("rear", "Rear View", [this]() { m_canvas->setCameraPreset(CameraPreset::Rear); });
    add("top", "Top View", [this]() { m_canvas->setCameraPreset(CameraPreset::Top); });
    add("bottom", "Bottom View", [this]() { m_canvas->setCameraPreset(CameraPreset::Bottom); });
    bar->addSeparator();
    add("fit", "Fit View", [this]() { m_canvas->fitToView(); });
    add("home", "Reset View", [this]() { m_canvas->setCameraPreset(CameraPreset::Isometric); });
    add("camera", "Save Screenshot...", [this]() { saveScreenshot(); });

    connect(m_sceneTabs, &QTabBar::currentChanged, this, &CfdViewportContainer::refreshCanvas);
    connect(m_canvas, &CfdGlCanvas::patchClicked, this, &CfdViewportContainer::patchSelected);
}

void CfdViewportContainer::refreshCanvas() {
    // Each scene remembers its own display mode, as geometry and scalar scenes need different ones.
    const auto mode = m_sceneModes[m_sceneTabs->currentIndex()];
    m_modeActions[static_cast<int>(mode)]->setChecked(true);
    m_canvas->setRenderMode(mode);
    m_canvas->setProject(m_project, m_sceneTabs->currentIndex() == 1, m_selectedPatchId);
}

void CfdViewportContainer::updateState(const CfdProject& project, const QString& selectedPatchId) {
    m_project = project;
    m_selectedPatchId = selectedPatchId;
    refreshCanvas();
}

void CfdViewportContainer::setResultsScene(bool results) { m_sceneTabs->setCurrentIndex(results ? 1 : 0); }

QString CfdViewportContainer::saveScreenshot() {
    const QString file = QFileDialog::getSaveFileName(this, "Save Viewport Screenshot", "nstl_cfd_viewport.png", "PNG Images (*.png)");
    return !file.isEmpty() && m_canvas->grabFramebuffer().save(file) ? file : QString();
}

void CfdViewportContainer::setShowAxes(bool show) { m_canvas->setShowAxes(show); }

} // namespace nstl::cfd
