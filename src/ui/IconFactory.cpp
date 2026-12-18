#include "IconFactory.h"
#include "Theme.h"
#include <QHash>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QStringList>

namespace nstl::cfd {

namespace {

// Icon language, 24 x 24 grid. Layers are separated by '|' and start with a style:
//   s = stroke (text colour)  a = stroke (accent)  f = fill (accent)  t = translucent accent fill
//   g / y / r = stroke in ok / warning / error colour
// Commands: M x y, L x y, C x1 y1 x2 y2 x y, Z, O cx cy r (circle), R x y w h r (rect),
//           K cx cy r start span (arc, degrees)
const QHash<QString, QString>& iconDefs() {
    static const QHash<QString, QString> d = {
        {"new", "s M 13 3 L 6 3 L 6 21 L 18 21 L 18 8 L 13 3 L 13 8 L 18 8|a M 12 11.5 L 12 17.5 M 9 14.5 L 15 14.5"},
        {"save", "s M 4 4 L 16 4 L 20 8 L 20 20 L 4 20 Z M 8 4 L 8 9 L 15 9 L 15 4|f R 8 13 8 7 0.5"},
        {"export", "s M 10 5 L 5 5 L 5 19 L 19 19 L 19 14|a M 12 12 L 20 4 M 14 4 L 20 4 L 20 10"},
        {"import", "s M 3 19 L 3 5 L 9 5 L 11 8 L 20 8 L 20 11 M 3 19 L 6 11 L 22 11 L 19 19 Z"},
        {"undo", "s M 9 5 L 4 10 L 9 15 M 4 10 L 14 10 C 18 10 20 12.5 20 15 C 20 17.5 18 20 14 20 L 10 20"},
        {"redo", "s M 15 5 L 20 10 L 15 15 M 20 10 L 10 10 C 6 10 4 12.5 4 15 C 4 17.5 6 20 10 20 L 14 20"},
        {"settings", "s M 4 7 L 20 7 M 4 12 L 20 12 M 4 17 L 20 17|f O 9 7 2.4 O 15 12 2.4 O 8 17 2.4"},
        {"validate", "s M 8 4 L 5 4 L 5 21 L 19 21 L 19 4 L 16 4 M 9 2.5 L 15 2.5 L 15 6 L 9 6 Z|g M 8.5 13.5 L 11 16 L 15.5 10.5"},
        {"init", "s M 8 3 L 16 3 M 12 3 L 12 6 M 6 21 L 18 21|s K 12 13 7 0 360|a M 12 13 L 15.5 9.5"},
        {"run", "f M 7 4 L 20 12 L 7 20 Z"},
        {"pause", "f R 6 5 4 14 1 R 14 5 4 14 1"},
        {"resume", "s M 5 5 L 5 19|f M 9 5 L 20 12 L 9 19 Z"},
        {"stop", "r R 6 6 12 12 1.5"},
        {"restart", "s K 12 12 8 60 300|s M 16 1.5 L 16.2 5.6 L 12 6.5"},
        {"surface", "t M 12 3 L 20 7.5 L 20 16.5 L 12 21 L 4 16.5 L 4 7.5 Z|s M 12 3 L 20 7.5 L 20 16.5 L 12 21 L 4 16.5 L 4 7.5 Z"},
        {"wireframe", "s M 12 3 L 20 7.5 L 20 16.5 L 12 21 L 4 16.5 L 4 7.5 Z M 4 7.5 L 12 12 L 20 7.5 M 12 12 L 12 21 M 8 5.2 L 16 9.8 M 16 5.2 L 8 9.8 M 8 9.8 L 8 18.8 M 16 9.8 L 16 18.8 M 4 12 L 12 16.5 L 20 12"},
        {"edges", "t M 12 3 L 20 7.5 L 20 16.5 L 12 21 L 4 16.5 L 4 7.5 Z|s M 12 3 L 20 7.5 L 20 16.5 L 12 21 L 4 16.5 L 4 7.5 Z M 4 12 L 12 16.5 L 20 12 M 4 7.5 L 12 12 L 20 7.5 M 12 12 L 12 21"},
        {"iso", "s M 12 3 L 20 7.5 L 20 16.5 L 12 21 L 4 16.5 L 4 7.5 Z M 4 7.5 L 12 12 L 20 7.5 M 12 12 L 12 21"},
        {"front", "f M 4 9 L 15 9 L 15 20 L 4 20 Z|s M 4 9 L 15 9 L 15 20 L 4 20 Z M 4 9 L 9 4 L 20 4 L 15 9 M 20 4 L 20 15 L 15 20"},
        {"rear", "f M 9 4 L 20 4 L 20 15 L 9 15 Z|s M 4 9 L 15 9 L 15 20 L 4 20 Z M 4 9 L 9 4 L 20 4 L 15 9 M 20 4 L 20 15 L 15 20"},
        {"top", "f M 4 9 L 9 4 L 20 4 L 15 9 Z|s M 4 9 L 15 9 L 15 20 L 4 20 Z M 4 9 L 9 4 L 20 4 L 15 9 M 20 4 L 20 15 L 15 20"},
        {"bottom", "f M 4 20 L 9 15 L 20 15 L 15 20 Z|s M 4 9 L 15 9 L 15 20 L 4 20 Z M 4 9 L 9 4 L 20 4 L 15 9 M 20 4 L 20 15 L 15 20"},
        {"fit", "s M 4 9 L 4 4 L 9 4 M 15 4 L 20 4 L 20 9 M 20 15 L 20 20 L 15 20 M 9 20 L 4 20 L 4 15|f R 8.5 8.5 7 7 1"},
        {"home", "s M 4 11 L 12 4 L 20 11 M 6 10 L 6 20 L 18 20 L 18 10|a M 10 20 L 10 14 L 14 14 L 14 20"},
        {"camera", "s M 3 7 L 8 7 L 9.5 4.5 L 14.5 4.5 L 16 7 L 21 7 L 21 19 L 3 19 Z|a O 12 12.8 3.6"},
        {"project", "s M 3 6 L 10 6 L 12 8.5 L 21 8.5 L 21 19 L 3 19 Z|a M 3 11.5 L 21 11.5"},
        {"mesh", "s M 3 5 L 21 5 L 21 19 L 3 19 Z|a M 3 5 L 9 12 L 3 19 M 9 12 L 15 5 M 9 12 L 15 19 M 21 12 L 15 5 M 21 12 L 15 19 M 9 12 L 21 12"},
        {"physics", "s M 3 8 C 7 3 10 13 14 8 C 16.5 5 19 5.5 21 8|a M 3 13 C 7 8 10 18 14 13 C 16.5 10 19 10.5 21 13|s M 3 18 C 7 13 10 23 14 18 C 16.5 15 19 15.5 21 18"},
        {"materials", "s O 8.5 15 5.5 O 15.5 15 5.5|t O 12 8.5 5.5|a O 12 8.5 5.5"},
        {"boundary", "s M 8 4 L 20 4 L 20 20 L 8 20|a M 8 4 L 8 20|a M 1.5 8 L 6 8 M 1.5 12 L 6 12 M 1.5 16 L 6 16"},
        {"initial", "s M 4 3 L 4 20 L 21 20|a M 4 14 L 10 14|s M 10 14 C 14 14 14 6 20 6|f O 4 14 2"},
        {"numerics", "s M 17 5 L 7 5 L 13 12 L 7 19 L 17 19|a M 17 5 L 17 7.5 M 17 19 L 17 16.5"},
        {"solver", "s R 6 6 12 12 1.5 M 9 6 L 9 3 M 15 6 L 15 3 M 9 21 L 9 18 M 15 21 L 15 18 M 6 9 L 3 9 M 6 15 L 3 15 M 21 9 L 18 9 M 21 15 L 18 15|f R 9.5 9.5 5 5 1"},
        {"results", "s R 3 4 18 16 1.5|t O 12 12 5.5|a O 12 12 5.5 O 12 12 2.3"},
        {"verify", "s M 12 3 L 19.5 6 L 19.5 12 C 19.5 16.5 16 19.5 12 21 C 8 19.5 4.5 16.5 4.5 12 L 4.5 6 Z|g M 8.5 12 L 11 14.5 L 15.5 9.5"},
        {"region", "t M 5 8 L 12 4.5 L 19 8 L 19 16 L 12 19.5 L 5 16 Z|s M 5 8 L 12 4.5 L 19 8 L 19 16 L 12 19.5 L 5 16 Z"},
        {"patch", "t M 4 16 L 9 7 L 20 7 L 15 16 Z|a M 4 16 L 9 7 L 20 7 L 15 16 Z"},
        {"item", "a M 9 12 L 15 12"},
        {"benchmark", "s M 4 4 L 4 20 L 20 20|a M 7 16 L 11 11 L 14 13.5 L 19 6"},
        {"ok", "g O 12 12 8 M 8.3 12.3 L 11 15 L 15.8 9.5"},
        {"warning", "y M 12 4 L 21 19.5 L 3 19.5 Z M 12 10 L 12 14 M 12 16.6 L 12 16.8"},
        {"error", "r O 12 12 8 M 9 9 L 15 15 M 15 9 L 9 15"},
        {"pending", "m K 12 12 8 0 300"},
        {"busy", "a K 12 12 8 90 270"},
        {"info", "a O 12 12 8 M 12 11 L 12 16 M 12 8 L 12 8.2"},
        {"theme", "s O 12 12 8|f M 12 4 C 16.4 4 20 7.6 20 12 C 20 16.4 16.4 20 12 20 Z"},
        {"csv", "s R 4 4 16 16 1.5 M 4 9.3 L 20 9.3 M 4 14.6 L 20 14.6 M 10 4 L 10 20"},
        {"zoom", "s O 10.5 10.5 6 M 15 15 L 20.5 20.5|a M 8 10.5 L 13 10.5 M 10.5 8 L 10.5 13"},
        {"search", "m O 10.5 10.5 6 M 15 15 L 20.5 20.5"},
        {"console", "s R 3 4 18 16 1.5|a M 7 9 L 10 12 L 7 15 M 12.5 15.5 L 17 15.5"},
        {"plot", "s M 4 3 L 4 20 L 21 20|a M 6 5 C 8 14 12 16.5 20 17"},
        {"progress", "s R 3 9 18 6 2|f R 3 9 11 6 2"},
        {"message", "s M 4 5 L 20 5 L 20 16 L 11 16 L 7 20 L 7 16 L 4 16 Z|a M 8 10.5 L 16 10.5"},
        {"add", "a M 12 5 L 12 19 M 5 12 L 19 12"},
        {"copy", "s R 8 8 12 12 1.5 M 5 16 L 4 16 L 4 4 L 16 4 L 16 5"},
        {"rename", "s M 4 20 L 4 16 L 15.5 4.5 L 19.5 8.5 L 8 20 Z|a M 13 7 L 17 11"},
        {"delete", "r M 4 7 L 20 7 M 9 7 L 9 4 L 15 4 L 15 7 M 6.5 7 L 7.5 20 L 16.5 20 L 17.5 7"},
        {"chevron-right", "m M 9.5 6 L 15.5 12 L 9.5 18"},
        {"chevron-down", "m M 6 9.5 L 12 15.5 L 18 9.5"},
        {"help", "a O 12 12 8 M 9.6 10 C 9.6 6.8 14.4 6.8 14.4 9.8 C 14.4 11.8 12 11.8 12 13.8 M 12 16.3 L 12 16.5"},
        {"star", "a M 12 3.5 L 14.6 9 L 20.5 9.8 L 16.2 13.9 L 17.3 19.8 L 12 16.9 L 6.7 19.8 L 7.8 13.9 L 3.5 9.8 L 9.4 9 Z"},
        {"panel-left", "s R 3 4 18 16 1.5|f R 5 6 4 12 0.5"},
        {"panel-right", "s R 3 4 18 16 1.5|f R 15 6 4 12 0.5"},
        {"panel-bottom", "s R 3 4 18 16 1.5|f R 5 14 14 4 0.5"},
        {"layout", "s R 3 4 18 16 1.5 M 10 4 L 10 20|t R 3 4 7 16 1"},
    };
    return d;
}

QPainterPath parsePath(const QStringList& tok, int start) {
    QPainterPath p;
    int i = start;
    auto num = [&]() { return i < tok.size() ? tok[i++].toDouble() : 0.0; };
    while (i < tok.size()) {
        const QString cmd = tok[i++];
        if (cmd == "M") { const double x = num(), y = num(); p.moveTo(x, y); }
        else if (cmd == "L") { const double x = num(), y = num(); p.lineTo(x, y); }
        else if (cmd == "C") {
            const double a = num(), b = num(), c = num(), d = num(), x = num(), y = num();
            p.cubicTo(a, b, c, d, x, y);
        }
        else if (cmd == "Z") p.closeSubpath();
        else if (cmd == "O") { const double x = num(), y = num(), r = num(); p.addEllipse(QPointF(x, y), r, r); }
        else if (cmd == "R") {
            const double x = num(), y = num(), w = num(), h = num(), r = num();
            p.addRoundedRect(QRectF(x, y, w, h), r, r);
        }
        else if (cmd == "K") {
            const double x = num(), y = num(), r = num(), s = num(), sp = num();
            const QRectF b(x - r, y - r, 2 * r, 2 * r);
            p.arcMoveTo(b, s);
            p.arcTo(b, s, sp);
        }
    }
    return p;
}

class VectorIconEngine final : public QIconEngine {
public:
    VectorIconEngine(QString name, bool onAccent) : m_name(std::move(name)), m_onAccent(onAccent) {}

    void paint(QPainter* p, const QRect& rect, QIcon::Mode mode, QIcon::State) override {
        const auto& c = Theme::colors();
        const double side = std::min(rect.width(), rect.height());
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(rect.x() + (rect.width() - side) / 2.0, rect.y() + (rect.height() - side) / 2.0);
        p->scale(side / 24.0, side / 24.0);
        const double penW = std::max(1.5, 24.0 / std::max(1.0, side) * 1.15);
        for (const QString& layer : iconDefs().value(m_name).split('|', Qt::SkipEmptyParts)) {
            const QStringList tok = layer.split(' ', Qt::SkipEmptyParts);
            if (tok.isEmpty()) continue;
            const QChar style = tok.first().at(0);
            QColor col = c.text;
            if (style == 'a' || style == 'f' || style == 't') col = c.accent;
            else if (style == 'g') col = c.ok;
            else if (style == 'y') col = c.warn;
            else if (style == 'r') col = c.error;
            else if (style == 'm') col = c.muted;
            if (m_onAccent) col = c.onAccent;
            if (mode == QIcon::Disabled) col = c.borderStrong;
            const QPainterPath path = parsePath(tok, 1);
            if (style == 'f' || style == 't') {
                if (style == 't') col.setAlpha(70);
                p->fillPath(path, col);
            } else {
                p->strokePath(path, QPen(col, penW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            }
        }
        p->restore();
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override {
        QPixmap pm(size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(&p, QRect(QPoint(0, 0), size), mode, state);
        return pm;
    }

    QIconEngine* clone() const override { return new VectorIconEngine(m_name, m_onAccent); }

private:
    QString m_name;
    bool m_onAccent;
};

} // namespace

QIcon IconFactory::icon(const QString& name) { return QIcon(new VectorIconEngine(name, false)); }
QIcon IconFactory::onAccent(const QString& name) { return QIcon(new VectorIconEngine(name, true)); }

} // namespace nstl::cfd
