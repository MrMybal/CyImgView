#pragma once
#include <QColor>
#include <QImage>
#include <QPointF>
#include <QString>
#include <QTransform>
#include <QVector>
#include <functional>

namespace cyimg {
enum class Tool : quint32 {
    Hand,
    Brush,
    Eraser,
    Line,
    Arrow,
    Rect,
    Ellipse,
    Text,
    Fill,
    Picker,
    Crop,
    Select,
    Move,
    Gradient
};
struct Layer {
    QString name, text;
    QImage pixels, mask;
    bool visible = true, object = false, maskEnabled = true, filled = false;
    float opacity = 1, objectOpacity = 1, width = 4;
    int blend = 0;
    Tool tool = Tool::Rect;
    QPointF a, b;
    QColor color = Qt::white;
    QTransform transform;
};
struct State {
    QSize size;
    QVector<Layer> layers;
    int active = 0;
};
class Document {
public:
    State state;
    QString path, source;
    bool dirty = false;
    bool empty() const { return state.layers.isEmpty(); }
    void create(QSize size, QColor background);
    void fromImage(const QImage &image, const QString &filename = {});
    bool openProject(const QString &filename, QString &error);
    bool saveProject(const QString &filename, QString &error);
    QImage composite() const;
    QImage rendered(const Layer &layer) const;
    void checkpoint();
    bool undo();
    bool redo();
    int undoCount() const { return m_undo.size(); }
    void addLayer(const QString &name, bool mask = false);
    void duplicateLayer();
    void removeLayer();
    void rasterize(int index);
    void mergeDown();
    void flatten();
    void resize(QSize size);
    void crop(QRect rectangle);
    void transformImage(bool horizontal, bool vertical, int angle = 0);
    bool paint(QPointF from, QPointF to, QColor color, float width, bool erase, bool onMask,
               QRect selection = {});
    void fill(QPoint start, QColor color, QRect selection = {});
    void gradient(QPointF from, QPointF to, QColor first, QColor second, QRect selection = {});
    static QImage effect(QImage image, const QString &id, double amount = 1);
    static QImage configuredEffect(QImage image, const QString &id, const QVector<double> &values);
    void applyEffect(const QString &id, double amount, bool wholeImage);

private:
    QVector<State> m_undo, m_redo;
    void trimHistory();
};
QImage demoImage(QSize size = QSize(1280, 800));
} // namespace cyimg
