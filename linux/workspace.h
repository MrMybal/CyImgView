#pragma once
#include <QJsonArray>
#include <QtWidgets>
#include <functional>
namespace cyimg {
class Window;
class PhotoPanel;
class Workspace final : public QWidget {
public:
    explicit Workspace(Window *window);
    void sync();
    void showGallery();
    void toggleStrip() {
        m_strip = !m_strip;
        sync();
    }
    bool closeTransient();
    bool galleryVisible() const;
    void enterAdjustment(int mode);
    QImage adjustmentResult() const;
    void clearAdjustment();
    void cancelAdjustment();
    void setChannel(int channel);
    void showSettings();
    QRect imageArea() const;

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;

private:
    Window *v;
    QWidget *m_toolOptions = nullptr;
    int m_optionsTool = -1;
    void updateToolOptions();
    QWidget *m_gallery = nullptr, *m_settings = nullptr, *m_effectPanel = nullptr, *m_photoOptions = nullptr;
    PhotoPanel *m_adjust = nullptr;
    QComboBox *m_blend = nullptr;
    QSlider *m_opacity = nullptr;
    QLabel *m_opacityLabel = nullptr;
    QImage m_adjustSource, m_sample;
    QString m_effect;
    QVector<double> m_effectValues;
    double m_effectAmount = 1;
    QImage m_effectSource;
    bool m_whole = false, m_strip = true;
    int m_page = 0, m_layerScroll = 0;
    quint64 m_previewGeneration = 0;
    struct Hit {
        QRect rect;
        QString command, tip;
    };
    QVector<Hit> m_hits;
    QPoint m_hover{-1, -1};
    void drawButton(QPainter &, QRect, const QString &, const QString &, const QString &, bool = false,
                    bool = true, const QString &caption = QString());
    void drawLayers(QPainter &);
    void drawStrip(QPainter &);
    void rebuildGallery();
    void openEffect(const QString &, const QString &, const QJsonObject &native = QJsonObject());
    void effectPreview();
    void applyEffect();
    void adjustPreview();
    void dispatch(const QString &);
};
} // namespace cyimg
