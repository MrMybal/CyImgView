#include "canvas.h"
#include "language.h"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QWheelEvent>
#include <algorithm>
namespace cyimg {
Canvas::Canvas(Document *doc, QWidget *parent) : QWidget(parent), m_doc(doc) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setMinimumSize(240, 180);
    setObjectName("imageCanvas");
}
QRectF Canvas::imageRectangle() const {
    QSizeF s = m_doc->state.size * m_scale;
    return QRectF(QPointF(width() / 2., height() / 2.) + m_pan - QPointF(s.width() / 2, s.height() / 2), s);
}
QPointF Canvas::imagePoint(QPointF point) const { return (point - imageRectangle().topLeft()) / m_scale; }
void Canvas::fit() {
    m_fit = true;
    m_pan = {};
    if (!m_doc->empty())
        m_scale = std::clamp(std::min(double(width()) / m_doc->state.size.width(),
                                      double(height()) / m_doc->state.size.height()),
                             .005, 1.);
    emit zoomChanged(m_scale);
    update();
}
void Canvas::zoom(double factor, QPointF anchor) {
    if (m_doc->empty())
        return;
    if (anchor.isNull())
        anchor = QPointF(width() / 2., height() / 2.);
    auto at = imagePoint(anchor);
    m_scale = std::clamp(m_scale * factor, .005, 64.);
    m_pan = anchor - QPointF(width() / 2., height() / 2.) +
            (QPointF(m_doc->state.size.width() / 2., m_doc->state.size.height() / 2.) - at) * m_scale;
    m_fit = false;
    emit zoomChanged(m_scale);
    update();
}
void Canvas::actualSize() {
    if (m_doc->empty())
        return;
    zoom(1 / m_scale);
}
void Canvas::resizeEvent(QResizeEvent *) {
    if (m_fit)
        fit();
}
bool Canvas::event(QEvent *event) {
    if (event->type() == QEvent::ShortcutOverride) {
        auto key = static_cast<QKeyEvent *>(event);
        if ((editing && key->key() == Qt::Key_Space) ||
            (key->key() == Qt::Key_Escape && (m_drawing || !selection.isEmpty()))) {
            event->accept();
            return true;
        }
    }
    return QWidget::event(event);
}
void Canvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor("#111214"));
    if (m_doc->empty()) {
        p.setPen(QColor("#849296"));
        p.drawText(rect(), Qt::AlignCenter,
                   L("Drop an image here\nor create a new document (Ctrl+N)",
                     "Déposez une image ici\nou créez un document (Ctrl+N)"));
        return;
    }
    auto target = imageRectangle();
    p.save();
    p.translate(target.topLeft());
    p.scale(m_scale, m_scale);
    p.setClipRect(QRect(QPoint(), m_doc->state.size));
    QPixmap tile(20, 20);
    tile.fill(QColor("#c6cace"));
    {
        QPainter c(&tile);
        c.fillRect(0, 0, 10, 10, QColor("#929a9f"));
        c.fillRect(10, 10, 10, 10, QColor("#929a9f"));
    }
    p.fillRect(QRect(QPoint(), m_doc->state.size), QBrush(tile));
    p.setRenderHint(QPainter::SmoothPixmapTransform, m_scale < 4);
    p.drawImage(0, 0, preview.isNull() ? m_doc->composite() : preview);
    p.restore();

    if (!selection.isEmpty()) {
        p.save();
        p.setClipRect(target);
        QRectF selected(target.topLeft() + QPointF(selection.x(), selection.y()) * m_scale,
                        QSizeF(selection.size()) * m_scale);
        p.fillRect(selected, QColor(40, 190, 180, 24));
        p.setPen(QPen(Qt::white, 1, Qt::DashLine));
        p.drawRect(selected);
        p.restore();
    }
    if (tool == Tool::Move && !m_doc->empty()) {
        const auto &l = m_doc->state.layers[m_doc->state.active];
        if (l.object) {
            QRectF bounds = l.transform.mapRect(QRectF(l.a, l.b).normalized());
            QRectF r(target.topLeft() + bounds.topLeft() * m_scale, bounds.size() * m_scale);
            p.setPen(QPen(QColor("#39d4cb"), 1));
            p.setBrush(Qt::NoBrush);
            p.drawRect(r);
            p.setBrush(QColor("#39d4cb"));
            for (auto point : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()})
                p.drawRect(QRectF(point - QPointF(3, 3), QSizeF(6, 6)));
        }
    }
    if ((tool == Tool::Crop || tool == Tool::Select || tool == Tool::Gradient) && m_drawing) {
        p.setPen(QPen(QColor("#39d4cb"), 1, Qt::DashLine));
        p.drawLine(target.topLeft() + m_start * m_scale, target.topLeft() + m_pointer * m_scale);
    }
}
void Canvas::refresh() {
    preview = {};
    update();
}
void Canvas::mousePressEvent(QMouseEvent *event) {
    setFocus();
    m_last = event->position();
    if (event->button() == Qt::RightButton || event->button() == Qt::MiddleButton ||
        (event->button() == Qt::LeftButton && (tool == Tool::Hand || m_space))) {
        m_panning = true;
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (event->button() != Qt::LeftButton || m_doc->empty() || readOnly)
        return;
    m_start = m_previous = m_pointer = imagePoint(event->position());
    auto bounds = QRect(QPoint(), m_doc->state.size);
    if (!bounds.contains(m_start.toPoint()) && tool != Tool::Move)
        return;
    if (tool == Tool::Picker) {
        emit colourPicked(m_doc->composite().pixelColor(m_start.toPoint()));
        return;
    }
    if (tool == Tool::Text) {
        emit textRequested(m_start);
        return;
    }
    if (tool == Tool::Fill) {
        m_doc->fill(m_start.toPoint(), primary, selection);
        refresh();
        emit changed();
        return;
    }
    if (tool == Tool::Brush || tool == Tool::Eraser) {
        if (m_doc->state.layers[m_doc->state.active].object && !editMask) {
            emit message(L("Rasterize this object before painting pixels.",
                           "Pixellisez cet objet avant de peindre ses pixels."));
            return;
        }
        m_doc->checkpoint();
        auto &layer = m_doc->state.layers[m_doc->state.active];
        m_before = layer.pixels;
        m_beforeMask = layer.mask;
        m_coverage = QImage(m_doc->state.size, QImage::Format_Grayscale8);
        m_coverage.fill(0);
        m_drawing = true;
        paintStroke(m_start, m_start);
        refresh();
        return;
    }
    if (tool == Tool::Move) {
        for (int i = m_doc->state.layers.size() - 1; i >= 0; i--) {
            const auto &l = m_doc->state.layers[i];
            if (l.visible && l.object &&
                l.transform.mapRect(QRectF(l.a, l.b).normalized()).adjusted(-5, -5, 5, 5).contains(m_start)) {
                m_doc->state.active = i;
                emit layerSelected(i);
                break;
            }
        }
        m_doc->checkpoint();
        const auto &l = m_doc->state.layers[m_doc->state.active];
        m_before = l.pixels;
        m_beforeMask = l.mask;
        m_transform = l.transform;
        m_resizing = l.object && QLineF(m_transform.map(l.b), m_start).length() < 10 / m_scale;
        m_drawing = true;
        return;
    }
    if (tool == Tool::Line || tool == Tool::Arrow || tool == Tool::Rect || tool == Tool::Ellipse) {
        m_doc->addLayer(L("Shape", "Forme"));
        auto &l = m_doc->state.layers[m_doc->state.active];
        l.object = true;
        l.tool = tool;
        l.a = l.b = m_start;
        l.width = brushWidth;
        l.objectOpacity = brushOpacity;
        l.color = primary;
        l.filled = filled;
        m_drawing = true;
        emit layerSelected(m_doc->state.active);
        refresh();
        return;
    }
    if (tool == Tool::Select || tool == Tool::Crop || tool == Tool::Gradient) {
        m_drawing = true;
        selection = {};
    }
}
void Canvas::mouseMoveEvent(QMouseEvent *event) {
    if (m_panning) {
        m_pan += event->position() - m_last;
        m_last = event->position();
        m_fit = false;
        update();
        return;
    }
    m_pointer = imagePoint(event->position());
    if (!m_drawing || m_doc->empty())
        return;
    auto &l = m_doc->state.layers[m_doc->state.active];
    if (tool == Tool::Brush || tool == Tool::Eraser)
        paintStroke(m_previous, m_pointer);
    else if (tool == Tool::Move) {
        auto delta = m_pointer - m_start;
        if (l.object) {
            if (m_resizing)
                l.b = m_transform.inverted().map(m_pointer);
            else
                l.transform =
                    QTransform(m_transform.m11(), m_transform.m12(), m_transform.m21(), m_transform.m22(),
                               m_transform.dx() + delta.x(), m_transform.dy() + delta.y());
        } else {
            l.pixels = QImage(m_doc->state.size, QImage::Format_ARGB32_Premultiplied);
            l.pixels.fill(Qt::transparent);
            QPainter p(&l.pixels);
            p.drawImage(delta, m_before);
            if (!m_beforeMask.isNull()) {
                l.mask = QImage(m_doc->state.size, QImage::Format_Grayscale8);
                l.mask.fill(0);
                QPainter mask(&l.mask);
                mask.drawImage(delta, m_beforeMask);
            }
        }
    } else if (l.object &&
               (tool == Tool::Line || tool == Tool::Arrow || tool == Tool::Rect || tool == Tool::Ellipse))
        l.b = m_pointer;
    else if (tool == Tool::Select || tool == Tool::Crop)
        selection = QRect(m_start.toPoint(), m_pointer.toPoint())
                        .normalized()
                        .intersected(QRect(QPoint(), m_doc->state.size));
    m_previous = m_pointer;
    refresh();
}
void Canvas::mouseReleaseEvent(QMouseEvent *event) {
    if (m_panning) {
        m_panning = false;
        unsetCursor();
        return;
    }
    if (event->button() != Qt::LeftButton || !m_drawing)
        return;
    m_drawing = false;
    if (tool == Tool::Gradient)
        m_doc->gradient(m_start, imagePoint(event->position()), primary, secondary, selection);
    refresh();
    emit changed();
}
void Canvas::wheelEvent(QWheelEvent *event) {
    zoom(std::pow(1.0015, event->angleDelta().y()), event->position());
    event->accept();
}
void Canvas::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Space) {
        m_space = true;
        setCursor(Qt::OpenHandCursor);
        event->accept();
    } else if (event->key() == Qt::Key_Escape) {
        selection = {};
        if (m_drawing && (tool == Tool::Move || tool == Tool::Line || tool == Tool::Arrow ||
                          tool == Tool::Rect || tool == Tool::Ellipse)) {
            m_doc->undo();
            m_drawing = false;
            emit changed();
        }
        refresh();
    } else if ((event->key() == Qt::Key_Enter || event->key() == Qt::Key_Return) && tool == Tool::Crop &&
               !selection.isEmpty()) {
        m_doc->crop(selection);
        selection = {};
        fit();
        emit changed();
    } else
        QWidget::keyPressEvent(event);
}
void Canvas::keyReleaseEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Space) {
        m_space = false;
        unsetCursor();
    } else
        QWidget::keyReleaseEvent(event);
}
void Canvas::paintStroke(QPointF from, QPointF to) {
    auto &layer = m_doc->state.layers[m_doc->state.active];
    if (editMask && m_beforeMask.isNull())
        return;
    const float radius = std::max(.5f, brushWidth / 2);
    const double softness = std::max(.7, double(radius * (1 - std::clamp(brushHardness, 0.f, 1.f))));
    QRect bounds = QRectF(from, to)
                       .normalized()
                       .adjusted(-radius - 1, -radius - 1, radius + 1, radius + 1)
                       .toAlignedRect()
                       .intersected(QRect(QPoint(), m_doc->state.size));
    if (!selection.isEmpty())
        bounds = bounds.intersected(selection);
    const QPointF delta = to - from;
    const double square = QPointF::dotProduct(delta, delta);
    for (int y = bounds.top(); y <= bounds.bottom(); ++y) {
        auto coverage = m_coverage.scanLine(y);
        auto pixels = reinterpret_cast<QRgb *>(layer.pixels.scanLine(y));
        auto original = reinterpret_cast<const QRgb *>(m_before.constScanLine(y));
        uchar *mask = editMask ? layer.mask.scanLine(y) : nullptr;
        const uchar *beforeMask = editMask ? m_beforeMask.constScanLine(y) : nullptr;
        for (int x = bounds.left(); x <= bounds.right(); ++x) {
            QPointF point(x + .5, y + .5);
            double u = square ? std::clamp(QPointF::dotProduct(point - from, delta) / square, 0., 1.) : 0;
            double distance = QLineF(point, from + delta * u).length();
            int opacity = std::clamp(int((radius + .5 - distance) / softness * 255), 0, 255);
            if (opacity <= coverage[x])
                continue;
            coverage[x] = opacity;
            double alpha = opacity / 255. * brushOpacity * primary.alphaF();
            if (editMask) {
                int value = tool == Tool::Eraser ? 0 : qGray(primary.rgb());
                mask[x] = std::clamp(int(beforeMask[x] * (1 - alpha) + value * alpha), 0, 255);
                continue;
            }
            auto c = original[x];
            if (tool == Tool::Eraser)
                pixels[x] = qRgba(qRound(qRed(c) * (1 - alpha)), qRound(qGreen(c) * (1 - alpha)),
                                  qRound(qBlue(c) * (1 - alpha)), qRound(qAlpha(c) * (1 - alpha)));
            else
                pixels[x] = qRgba(qRound(primary.red() * alpha + qRed(c) * (1 - alpha)),
                                  qRound(primary.green() * alpha + qGreen(c) * (1 - alpha)),
                                  qRound(primary.blue() * alpha + qBlue(c) * (1 - alpha)),
                                  qRound(255 * alpha + qAlpha(c) * (1 - alpha)));
        }
    }
}
} // namespace cyimg
