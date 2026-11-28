#pragma once
#include "document.h"
#include <QWidget>
namespace cyimg {
class Canvas : public QWidget {
    Q_OBJECT
public:
    explicit Canvas(Document *document, QWidget *parent = nullptr);
    bool editing = false, readOnly = false;
    Tool tool = Tool::Hand;
    QColor primary = QColor(Qt::white), secondary = Qt::white;
    float brushWidth = 16, brushOpacity = 1, brushHardness = 1;
    bool filled = false, editMask = false;
    QRect selection;
    QImage preview;
    void fit();
    void zoom(double factor, QPointF anchor = {});
    void actualSize();
    bool fitting() const { return m_fit; }
    double scale() const { return m_scale; }
    QPointF pan() const { return m_pan; }
    QPointF imagePoint(QPointF widgetPoint) const;
    QRectF imageRectangle() const;
signals:
    void changed();
    void layerSelected(int index);
    void colourPicked(QColor color);
    void textRequested(QPointF point);
    void message(QString text);
    void zoomChanged(double scale);

protected:
    bool event(QEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void keyReleaseEvent(QKeyEvent *) override;

private:
    Document *m_doc;
    double m_scale = 1;
    QPointF m_pan, m_last, m_start, m_previous, m_pointer;
    QImage m_before, m_beforeMask, m_coverage;
    QTransform m_transform;
    bool m_fit = true, m_panning = false, m_drawing = false, m_space = false, m_resizing = false;
    void refresh();
    void paintStroke(QPointF from, QPointF to);
};
} // namespace cyimg
