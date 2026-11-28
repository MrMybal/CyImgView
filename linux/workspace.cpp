#include "workspace.h"
#include "canvas.h"
#include "cyimg_edit_plugin.h"
#include "io.h"
#include "language.h"
#include "photo_panel.h"
#include "presentation.h"
#include "updater.h"
#include "window.h"
#include <QtConcurrent>
namespace cyimg {
namespace {
namespace spec = presentation;
QColor color(uint32_t value, int alpha = 255) {
    auto c = QColor::fromRgb(value);
    c.setAlpha(alpha);
    return c;
}
QRect boxRect(spec::Rect r) {
    return QRectF(QPointF(r.left, r.top), QPointF(r.right, r.bottom)).toAlignedRect();
}
QString text(const char *key, const char *fallback = "") {
    return QString::fromWCharArray(translated(key, QString::fromUtf8(fallback).toStdWString().c_str()));
}
void label(QPainter &p, QRect r, QString value, int size = 13, QColor c = color(spec::white),
           bool bold = false, int align = Qt::AlignLeft | Qt::AlignVCenter) {
    QFont f = p.font();
    f.setPixelSize(size);
    f.setWeight(bold ? QFont::DemiBold : QFont::Normal);
    p.setFont(f);
    p.setPen(c);
    p.drawText(r, align, QFontMetrics(f).elidedText(value, Qt::ElideRight, std::max(0, r.width())));
}
void icon(QPainter &p, QRect r, QString name, QColor c) {
    p.save();
    p.translate(r.center());
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(c, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    auto line = [&](double a, double b, double x, double y) { p.drawLine(QPointF(a, b), QPointF(x, y)); };
    if (name == "New" || name == "plus") {
        line(-7, 0, 7, 0);
        line(0, -7, 0, 7);
    } else if (name == "Open") {
        p.drawRect(QRectF(-6, -8, 9, 15));
        line(0, -4, 7, -4);
        line(4, -7, 7, -4);
        line(4, -1, 7, -4);
    } else if (name == "SaveAs" || name == "save") {
        p.drawRect(QRectF(-6, -7, 12, 14));
        p.drawRect(QRectF(-3, -7, 6, 5));
        p.drawRect(QRectF(-3, 1, 6, 6));
    } else if (name == "Edit" || name == "tool1") {
        p.rotate(40);
        p.drawRect(QRectF(-2, -8, 4, 13));
        p.drawPolyline(QPolygonF{{-2, 5}, {0, 8}, {2, 5}});
        line(-2, -5, 2, -5);
    } else if (name == "tool12") {
        p.setBrush(c);
        p.drawPolygon(QPolygonF{{-5, -9}, {-5, 4}, {-2, 1}, {.5, 6}, {2.5, 5}, {.3, .2}, {4.5, .2}});
        p.setBrush(Qt::NoBrush);
        line(1, 5, 9, 5);
        line(5, 1, 5, 9);
    } else if (name == "tool11") {
        p.setPen(QPen(c, 1.5, Qt::DashLine));
        p.drawRect(QRectF(-8, -6, 16, 12));
    } else if (name == "tool10") {
        line(-8, -4, 6, -4);
        line(-4, -8, -4, 6);
        line(-4, 6, 9, 6);
        line(6, -4, 6, 9);
        line(-9, 9, 9, -9);
    } else if (name == "tool9") {
        p.setPen(QPen(c, 2.4, Qt::SolidLine, Qt::RoundCap));
        line(-8, 8, 3, -3);
        p.setBrush(c);
        p.drawEllipse(QPointF(5, -5), 4, 4);
    } else if (name == "tool2") {
        p.rotate(40);
        p.drawRect(QRectF(-4, -7, 8, 14));
        line(-4, 1, 4, 1);
    } else if (name == "tool8") {
        p.save();
        p.rotate(-30);
        p.drawRect(QRectF(-8, -5, 12, 12));
        p.restore();
        p.setBrush(c);
        p.drawEllipse(QPointF(8, 6), 2.5, 3.2);
    } else if (name == "tool13") {
        QLinearGradient g(-8, 0, 8, 0);
        g.setColorAt(0, c);
        g.setColorAt(1, QColor(c.red(), c.green(), c.blue(), 0));
        p.fillRect(QRectF(-8, -5.6, 16, 11.2), g);
        p.drawRect(QRectF(-8, -5.6, 16, 11.2));
    } else if (name == "tool3" || name == "tool4") {
        line(-8, 8, 8, -8);
        if (name == "tool4") {
            line(2, -8, 8, -8);
            line(8, -8, 8, -2);
        }
    } else if (name == "tool5")
        p.drawRect(QRectF(-8, -5.6, 16, 11.2));
    else if (name == "tool6")
        p.drawEllipse(QRectF(-8, -5.6, 16, 11.2));
    else if (name == "tool7") {
        QFont f = p.font();
        f.setPixelSize(22);
        f.setBold(true);
        p.setFont(f);
        p.drawText(QRect(-12, -14, 24, 28), Qt::AlignCenter, "A");
    } else if (name == "tool0") {
        line(-8, 0, 8, 0);
        line(0, -8, 0, 8);
        for (int d = 0; d < 4; d++) {
            p.save();
            p.rotate(d * 90);
            line(8, 0, 5, -3);
            line(8, 0, 5, 3);
            p.restore();
        }
    } else if (name == "ZoomOut" || name == "ZoomIn") {
        p.drawEllipse(QPointF(-2, -2), 5, 5);
        line(2, 2, 7, 7);
        line(-4, -2, 0, -2);
        if (name == "ZoomIn")
            line(-2, -4, -2, 0);
    } else if (name == "Fit" || name == "Resize") {
        p.drawRect(QRectF(-7, -5, 14, 10));
        line(-4, 0, 4, 0);
        line(-4, 0, -1, -3);
        line(-4, 0, -1, 3);
        line(4, 0, 1, -3);
        line(4, 0, 1, 3);
    } else if (name == "Strip") {
        p.drawRect(QRectF(-8, -5, 16, 10));
        line(-3, -5, -3, 5);
        line(3, -5, 3, 5);
        line(-8, -1, 8, -1);
    } else if (name == "Info") {
        p.drawEllipse(QPointF(), 7, 7);
        line(0, -1, 0, 4);
        p.drawPoint(QPointF(0, -4));
    } else if (name == "Help") {
        label(p, QRect(-10, -12, 20, 24), "?", 18, c, false, Qt::AlignCenter);
    } else if (name == "Full") {
        line(-7, 7, 7, -7);
        line(1, -7, 7, -7);
        line(7, -7, 7, -1);
        line(-7, 1, -7, 7);
        line(-7, 7, -1, 7);
    } else if (name == "Settings") {
        p.drawEllipse(QPointF(), 3, 3);
        for (int i = 0; i < 8; i++) {
            p.save();
            p.rotate(i * 45);
            line(0, -6, 0, -8);
            p.restore();
        }
        p.drawEllipse(QPointF(), 6, 6);
    } else if (name == "Rotate" || name == "RotR" || name == "RotL") {
        if (name == "RotL")
            p.scale(-1, 1);
        p.drawArc(QRectF(-7, -7, 14, 14), -45 * 16, 270 * 16);
        line(6, 4, 7, 8);
        line(7, 8, 3, 7);
    } else if (name == "Undo" || name == "Redo") {
        if (name == "Redo")
            p.scale(-1, 1);
        p.drawArc(QRectF(-7, -3, 14, 12), 0, 170 * 16);
        line(-7, -7, -7, 2);
        line(-7, 2, 0, 2);
    } else if (name == "Effects") {
        p.drawEllipse(QPointF(), 7, 7);
        for (auto pt : QVector<QPointF>{{-3, -2}, {1, -4}, {4, 0}, {-3, 3}}) {
            p.setBrush(c);
            p.drawEllipse(pt, 1, 1);
        }
    } else if (name == "Slideshow") {
        p.drawRect(QRectF(-8, -5, 16, 10));
        p.drawPolygon(QPolygonF{{-2, -3}, {3, 0}, {-2, 3}});
    } else if (name == "eye") {
        p.drawArc(QRectF(-7, -1, 14, 10), 0, 180 * 16);
        p.drawEllipse(QPointF(0, 3), 2, 2);
    } else if (name == "trash") {
        p.drawRect(QRectF(-4, -4, 8, 11));
        line(-6, -7, 6, -7);
        line(-2, -9, 2, -9);
        line(-1, -2, -1, 4);
        line(2, -2, 2, 4);
    } else if (name == "copy") {
        p.drawRect(QRectF(-6, -7, 9, 12));
        p.drawRect(QRectF(-2, -3, 9, 11));
    } else if (name == "merge" || name == "down") {
        line(0, -7, 0, 4);
        line(-4, 0, 0, 4);
        line(4, 0, 0, 4);
        if (name == "merge")
            line(-7, 7, 7, 7);
    } else if (name == "up") {
        line(0, 7, 0, -4);
        line(-4, 0, 0, -4);
        line(4, 0, 0, -4);
    } else if (name == "layers") {
        p.drawPolygon(QPolygonF{{-7, -3}, {0, -7}, {7, -3}, {0, 1}});
        p.drawPolyline(QPolygonF{{-7, 1}, {0, 5}, {7, 1}});
        p.drawPolyline(QPolygonF{{-7, 5}, {0, 9}, {7, 5}});
    } else if (name == "Done") {
        line(-7, 0, -2, 5);
        line(-2, 5, 8, -6);
    } else if (name == "OpenWith") {
        for (int y : {-5, 0, 5}) {
            line(-7, y, -5, y);
            line(-2, y, 6, y);
        }
        line(7, -5, 7, 4);
        line(3, 0, 7, 4);
        line(7, 4, 10, 0);
    } else if (name == "Develop") {
        for (int y : {-5, 0, 5})
            line(-7, y, 7, y);
        p.setBrush(color(spec::panel));
        p.drawEllipse(QPointF(-2, -5), 1.5, 1.5);
        p.drawEllipse(QPointF(3, 0), 1.5, 1.5);
        p.drawEllipse(QPointF(-3, 5), 1.5, 1.5);
    } else if (name == "Mono") {
        p.drawEllipse(QPointF(), 4, 4);
        for (int d = 0; d < 8; d++) {
            p.save();
            p.rotate(d * 45);
            line(0, -6, 0, -8);
            p.restore();
        }
    } else if (name == "FlipH" || name == "FlipV") {
        if (name == "FlipV")
            p.rotate(90);
        line(-7, -3, 7, -3);
        line(7, -3, 3, -7);
        line(-7, 3, 7, 3);
        line(-7, 3, -3, 7);
    } else
        label(p, QRect(-12, -12, 24, 24), name, 12, c, true, Qt::AlignCenter);
    p.restore();
}
const char *toolFallbacks[][2] = {
    {"Hand", "Main"},     {"Brush", "Pinceau"},       {"Eraser", "Gomme"},    {"Line", "Ligne"},
    {"Arrow", "Flèche"},  {"Rectangle", "Rectangle"}, {"Ellipse", "Ellipse"}, {"Text", "Texte"},
    {"Fill", "Remplir"},  {"Pick colour", "Pipette"}, {"Crop", "Recadrer"},   {"Selection", "Sélection"},
    {"Move", "Déplacer"}, {"Gradient", "Dégradé"}};
} // namespace
Workspace::Workspace(Window *window) : QWidget(window), v(window) {
    setObjectName("validatedWorkspace");
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    v->canvas->setParent(this);
    auto sample = spec::gallerySample();
    m_sample = QImage(sample.data(), 240, 160, 240 * 4, QImage::Format_ARGB32_Premultiplied).copy();
    m_blend = v->m_blend;
    m_blend->setParent(this);
    m_blend->setFixedHeight(28);
    m_opacity = new QSlider(Qt::Horizontal, this);
    m_opacity->setRange(0, 100);
    m_opacity->setAccessibleName(L("Layer opacity", "Opacité du calque"));
    m_opacityLabel = new QLabel(this);
    connect(m_opacity, &QSlider::sliderPressed, this, [this] {
        if (!v->document.empty())
            v->document.checkpoint();
    });
    connect(m_opacity, &QSlider::valueChanged, this, [this](int value) {
        if (!v->m_refreshing && !v->document.empty()) {
            v->document.state.layers[v->document.state.active].opacity = value / 100.f;
            v->canvas->update();
            m_opacityLabel->setText(QString::number(value) + " %");
            update();
        }
    });
    connect(m_opacity, &QSlider::sliderReleased, this, [this] { v->refresh(); });
}
QRect Workspace::imageArea() const {
    if (!v->m_editing)
        return boxRect(spec::viewer(width(), height(), m_strip && !v->m_files.isEmpty()));
    return boxRect(v->m_mode == 0 ? spec::retouch(width(), height()) : spec::develop(width(), height()));
}
void Workspace::sync() {
    v->canvas->editing = v->m_editing;
    v->canvas->readOnly = v->m_mode != 0 || m_effectPanel || m_gallery;
    auto area = imageArea();
    v->canvas->setGeometry(area);
    v->canvas->setVisible(!v->document.empty());
    auto side = boxRect(spec::layers(width(), height()));
    if (m_toolOptions)
        m_toolOptions->setGeometry(74, 52, std::max(100, width() - 340), 40);
    bool layers = v->m_editing && v->m_mode == 0 && !m_effectPanel;
    m_blend->setVisible(layers);
    m_opacity->setVisible(layers);
    m_opacityLabel->setVisible(layers);
    m_blend->setGeometry(side.left() + 10, side.top() + 36, side.width() - 20, 28);
    m_opacity->setGeometry(side.left() + 82, side.top() + 74, side.width() - 150, 20);
    m_opacityLabel->setGeometry(side.right() - 54, side.top() + 70, 44, 24);
    if (!v->document.empty()) {
        QSignalBlocker b(m_opacity);
        m_opacity->setValue(qRound(v->document.state.layers[v->document.state.active].opacity * 100));
        m_opacityLabel->setText(QString::number(m_opacity->value()) + " %");
    }
    if (m_gallery) {
        auto g = boxRect(spec::gallery(width(), height()));
        m_gallery->setGeometry(g);
        m_gallery->raise();
    }
    if (m_effectPanel)
        m_effectPanel->setGeometry(side);
    if (m_adjust)
        m_adjust->setGeometry(width() - 314, 100, 304, std::max(100, height() - 112));
    if (m_photoOptions)
        m_photoOptions->setGeometry(width() - 520, 54, 510, 36);
    if (m_settings)
        m_settings->setGeometry(width() - 420, 60, 410, std::max(180, height() - 72));
    if (!m_adjustSource.isNull())
        adjustPreview();
    updateToolOptions();
    update();
}
void Workspace::updateToolOptions() {
    int tool = v->m_editing && v->m_mode == 0 ? int(v->canvas->tool) : -1;
    bool editable = tool == 1 || tool == 2 || tool == 3 || tool == 4 || tool == 5 || tool == 6 || tool == 7 ||
                    tool == 8 || tool == 13;
    if (!editable) {
        if (m_toolOptions)
            m_toolOptions->hide();
        return;
    }
    if (tool == m_optionsTool && m_toolOptions) {
        m_toolOptions->show();
        return;
    }
    if (m_toolOptions) {
        m_toolOptions->hide();
        m_toolOptions->deleteLater();
    }
    m_optionsTool = tool;
    m_toolOptions = new QWidget(this);
    m_toolOptions->setObjectName("toolOptions");
    m_toolOptions->setGeometry(74, 52, width() - 340, 40);
    m_toolOptions->setStyleSheet("#toolOptions{background:#18191b}");
    auto row = new QHBoxLayout(m_toolOptions);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(10);
    auto add = [&](QString title, int value, int maximum, std::function<void(int)> changed, QString unit) {
        row->addWidget(new QLabel(title));
        auto slider = new QSlider(Qt::Horizontal);
        slider->setRange(unit == " px" ? 1 : 0, maximum);
        slider->setValue(value);
        slider->setFixedWidth(110);
        row->addWidget(slider);
        auto number = new QLabel(QString::number(value) + unit);
        number->setFixedWidth(52);
        row->addWidget(number);
        connect(slider, &QSlider::valueChanged, this, [=](int val) {
            number->setText(QString::number(val) + unit);
            changed(val);
        });
    };
    if (tool != 8 && tool != 13)
        add(
            tool == 7 ? L("Font", "Police") : L("Size", "Taille"), v->canvas->brushWidth, 600,
            [this](int value) { v->canvas->brushWidth = value; }, " px");
    add(
        L("Opacity", "Opacité"), qRound(v->canvas->brushOpacity * 100), 100,
        [this](int value) { v->canvas->brushOpacity = value / 100.f; }, " %");
    if (tool == 1 || tool == 2)
        add(
            L("Hardness", "Dureté"), qRound(v->canvas->brushHardness * 100), 100,
            [this](int value) { v->canvas->brushHardness = value / 100.f; }, " %");
    if (tool == 5 || tool == 6) {
        auto filled = new QCheckBox(L("Filled", "Plein"));
        filled->setChecked(v->canvas->filled);
        row->addWidget(filled);
        connect(filled, &QCheckBox::toggled, this, [this](bool b) { v->canvas->filled = b; });
    }
    row->addStretch();
    m_toolOptions->show();
}
void Workspace::resizeEvent(QResizeEvent *) { sync(); }
void Workspace::drawButton(QPainter &p, QRect r, const QString &command, const QString &symbol,
                           const QString &tip, bool active, bool enabled, const QString &caption) {
    bool hover = r.contains(m_hover);
    p.setPen(Qt::NoPen);
    if (active || hover) {
        p.setPen(Qt::NoPen);
        p.setBrush(active ? color(spec::accent, 60) : color(spec::white, 35));
        p.drawRoundedRect(r, 5, 5);
    }
    QColor ink = command == "Done" ? QColor("#0b1a2a")
                                   : color(active ? spec::accent : spec::white, enabled ? 235 : 75);
    if (!caption.isEmpty()) {
        auto f = p.font();
        f.setPixelSize(13);
        f.setBold(true);
        int tw = QFontMetrics(f).horizontalAdvance(caption);
        int start = r.center().x() - (tw + 26) / 2;
        icon(p, QRect(start, r.top(), 18, r.height()), symbol, ink);
        label(p, QRect(start + 26, r.top(), tw + 4, r.height()), caption, 13, ink, true);
    } else
        icon(p, r, symbol, ink);
    if (active && command.startsWith("mode:"))
        p.fillRect(QRect(r.left() + 8, r.bottom() - 2, r.width() - 16, 3), color(spec::accent));
    if (enabled)
        m_hits.append({r, command, tip});
}
void Workspace::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), color(spec::background));
    m_hits.clear();
    const int w = width(), h = height();
    auto path = v->document.path.isEmpty() ? v->document.source : v->document.path;
    auto title = path.isEmpty() ? L("Untitled", "Sans titre") : QFileInfo(path).fileName();
    if (!v->m_editing) {
        p.fillRect(QRect(0, 0, w, 52), color(0x08090A));
        struct Def {
            QString id, tip;
            bool sep = false;
        };
        QVector<Def> defs;
#define UI_BUTTON(id, g, key) defs.append({#id, text(key, #id), false});
#define UI_SEPARATOR defs.append({{}, {}, true});
        CYIMG_VIEWER_CONTROLS(UI_BUTTON, UI_SEPARATOR)
#undef UI_BUTTON
#undef UI_SEPARATOR
        int x = w - 10;
        for (int i = defs.size() - 1; i >= 0; --i) {
            auto d = defs[i];
            if (d.sep) {
                x -= 10;
                continue;
            }
            x -= 36;
            drawButton(p, {x, 8, 36, 36}, d.id,
                       d.id == "Channel"  ? L("RGB", "RVB")
                       : d.id == "Actual" ? QString("1:1")
                                          : d.id,
                       d.tip, (d.id == "Strip" && m_strip) || (d.id == "Fit" && v->canvas->fitting()));
            x -= 2;
        }
        label(p, {16, 7, std::max(0, x - 28), 21}, title, 15, color(spec::white), true);
        int index = std::max(0, int(v->m_files.indexOf(path)));
        QString sub = QString("%1 / %2   ·   %3 × %4   ·   %5   ·   %6 %")
                          .arg(index + 1)
                          .arg(std::max(1, int(v->m_files.size())))
                          .arg(v->document.state.size.width())
                          .arg(v->document.state.size.height())
                          .arg(v->m_format)
                          .arg(qRound(v->canvas->scale() * 100));
        label(p, {16, 28, std::max(0, x - 28), 18}, v->document.empty() ? QString() : sub, 12,
              color(spec::grey));
        if (m_strip)
            drawStrip(p);
    } else {
        p.fillRect(QRect(0, 0, w, 52), color(spec::panel));
        p.fillRect(QRect(0, 51, w, 1), color(spec::white, 15));
        int x = 10;
        QStringList modes = {L("Retouch", "Retouche"), L("Develop", "Développement"),
                             L("Black & white", "Noir & blanc")};
        for (int i = 0; i < 3; i++) {
            QFont f = p.font();
            f.setPixelSize(13);
            f.setBold(true);
            int tw = QFontMetrics(f).horizontalAdvance(modes[i]) + 52;
            drawButton(p, {x, 8, tw, 36}, "mode:" + QString::number(i),
                       i == 0   ? "Edit"
                       : i == 1 ? "Develop"
                                : "Mono",
                       modes[i], v->m_mode == i, true, modes[i]);
            x += tw + 4;
        }
        p.fillRect(QRect(x + 6, 14, 1, 24), color(spec::white, 25));
        int right = w - 10;
        QRect done(right - 110, 8, 110, 36);
        p.setBrush(color(spec::accent, 220));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(done, 6, 6);
        drawButton(p, done, "Done", "Done", L("Finish editing", "Terminer l’édition"), false, true,
                   L("Done", "Terminer"));
        right = done.left() - 8;
        QRect save(right - 150, 8, 150, 36);
        p.setPen(QPen(color(spec::white, 65), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(save, 6, 6);
        drawButton(p, save, "SaveAs", "save", L("Save as", "Enregistrer sous"), false, true,
                   L("Save as", "Enregistrer sous"));
        right = save.left() - 6;
        for (auto key : {"OpenWith", "Help", "Resize", "FlipV", "FlipH", "RotR", "RotL"}) {
            drawButton(p, {right - 36, 8, 36, 36}, key, key, key);
            right -= 38;
        }
        right -= 12;
        QRect fx(right - 100, 8, 100, 36);
        p.setPen(QPen(color(spec::white, 45), 1));
        p.drawRoundedRect(fx, 6, 6);
        drawButton(p, fx, "Effects", "Effects", L("Effects gallery", "Galerie d’effets"),
                   m_gallery != nullptr, true, L("Effects", "Effets"));
        right = fx.left() - 14;
        drawButton(p, {right - 36, 8, 36, 36}, "Redo", "Redo", L("Redo", "Rétablir"));
        right -= 38;
        drawButton(p, {right - 36, 8, 36, 36}, "Undo", "Undo", L("Undo", "Annuler"));
        right -= 36;
        label(p, {x + 18, 7, std::max(0, right - x - 34), 21}, title, 15, color(spec::white), true);
        label(p, {x + 18, 28, std::max(0, right - x - 34), 18},
              QString("%1 × %2%3")
                  .arg(v->document.state.size.width())
                  .arg(v->document.state.size.height())
                  .arg(v->document.dirty ? L("   ·   Modified", "   ·   Modifié") : QString()),
              12, color(spec::grey));
        p.fillRect(QRect(0, 52, w, 40), color(0x18191B));
        p.fillRect(QRect(0, 91, w, 1), color(spec::white, 20));
        icon(p, {12, 54, 36, 36}, "tool" + QString::number(int(v->canvas->tool)), color(spec::accent));
        if (v->m_mode == 0) {
            int t = int(v->canvas->tool);
            auto hint = L(toolFallbacks[t][0], toolFallbacks[t][1]);
            if (t == 12)
                hint = L("Drag to move the active layer (or selection) · Esc: cancel",
                         "Glisser pour déplacer le contenu du calque actif (ou de la sélection) · Échap : "
                         "annuler");
            else
                hint += QString("   ·   %1 %2 px").arg(L("Size", "Taille")).arg(v->canvas->brushWidth);
            label(p, {74, 52, w - 90, 40}, hint, 13, color(spec::grey));
            int y = 102;
            float size = std::clamp((h - y - 80.f) / 14.f, 22.f, 40.f);
            QRect toolPanel(6, 98, int(size) + 8, int(size * 14) + 8);
            p.setPen(Qt::NoPen);
            p.setBrush(color(spec::panel, 237));
            p.drawRoundedRect(toolPanel, 8, 8);
            for (auto tool : spec::tools) {
                drawButton(p, {10, y, int(size), int(size)}, "tool:" + QString::number(tool.tool),
                           "tool" + QString::number(tool.tool),
                           L(toolFallbacks[tool.tool][0], toolFallbacks[tool.tool][1]),
                           int(v->canvas->tool) == tool.tool);
                y += size;
            }
            QRect palette(6, h - 64, 302, 52);
            p.setBrush(color(spec::panel, 237));
            p.drawRoundedRect(palette, 8, 8);
            p.fillRect(QRect(28, h - 46, 26, 26), v->canvas->secondary);
            p.fillRect(QRect(14, h - 58, 26, 26), v->canvas->primary);
            m_hits.append({QRect(10, h - 60, 46, 46), "swap", L("Swap colours", "Inverser les couleurs")});
            for (int i = 0; i < 16; i++) {
                QRect swatch(64 + (i / 2) * 26, h - 60 + (i % 2) * 26, 22, 22);
                p.fillRect(swatch, color(spec::palette[i]));
                m_hits.append(
                    {swatch, "color:" + QString::number(i), L("Foreground colour", "Couleur principale")});
            }
            drawButton(p, {276, h - 58, 28, 36}, "customColor", "plus",
                       L("Custom colour", "Couleur personnalisée"));
            if (!m_effectPanel)
                drawLayers(p);
        } else
            label(p, {74, 52, w - 90, 40},
                  L("Preview · Original colours are preserved until applied · Esc: cancel",
                    "Aperçu · Les couleurs d’origine sont conservées jusqu’à validation · Échap : annuler"),
                  13, color(spec::grey));
    }
    if (v->document.empty())
        label(p, QRect(0, h / 2 - 30, w, 60),
              L("Drop an image here or create a document (Ctrl+N)",
                "Déposez une image ici ou créez un document (Ctrl+N)"),
              18, color(spec::grey), false, Qt::AlignCenter);
}
void Workspace::drawLayers(QPainter &p) {
    auto side = boxRect(spec::layers(width(), height()));
    p.setPen(Qt::NoPen);
    p.setBrush(color(spec::panel, 242));
    p.drawRoundedRect(side, 8, 8);
    label(p, side.adjusted(10, 6, -10, -side.height() + 30), L("Layers", "Calques"), 15, color(spec::white),
          true);
    label(p, {side.left() + 10, side.top() + 70, 70, 24}, L("Opacity", "Opacité"), 13, color(spec::grey));
    p.fillRect(QRect(side.left() + 10, side.top() + 100, side.width() - 20, 1), color(spec::white, 20));
    int y = side.top() + 105;
    int n = v->document.state.layers.size();
    int rows = std::max(1, (side.height() - 155) / 46);
    m_layerScroll = std::clamp(m_layerScroll, 0, std::max(0, n - rows));
    for (int k = 0; k < rows && k + m_layerScroll < n; k++) {
        int i = n - 1 - k - m_layerScroll;
        auto &layer = v->document.state.layers[i];
        QRect row(side.left() + 4, y, side.width() - 8, 44);
        bool active = i == v->document.state.active;
        p.setBrush(active                  ? color(spec::accent, 60)
                   : row.contains(m_hover) ? color(spec::white, 25)
                                           : QColor(0, 0, 0, 0));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(row, 5, 5);
        m_hits.append({row, "layer:" + QString::number(i), L("Select layer", "Sélectionner le calque")});
        QRect eye(row.left() + 2, y, 28, 44);
        icon(p, eye, "eye", color(spec::white, layer.visible ? 230 : 50));
        m_hits.append({eye, "eye:" + QString::number(i), L("Layer visibility", "Visibilité du calque")});
        auto image = v->document.rendered(layer);
        QSize size = image.size().scaled(54, 36, Qt::KeepAspectRatio);
        QRect thumb(row.left() + 32, y + 4, size.width(), size.height());
        p.save();
        p.setClipRect(thumb);
        p.fillRect(thumb, QColor("#24262b"));
        for (int ty = thumb.top(); ty <= thumb.bottom(); ty += 8)
            for (int tx = thumb.left(); tx <= thumb.right(); tx += 8)
                if (((tx - thumb.left()) / 8 + (ty - thumb.top()) / 8) % 2)
                    p.fillRect(QRect(tx, ty, 8, 8), QColor("#2a2c31"));
        p.drawImage(thumb, image);
        p.restore();
        p.setPen(QPen(color(active ? spec::accent : spec::white, active ? 230 : 50), 1));
        p.drawRect(thumb);
        p.setPen(Qt::NoPen);
        label(p, {row.left() + 94, y + 4, row.width() - 98, 20}, layer.name, 13,
              color(active ? spec::accent : spec::white));
        QString sub = v->m_blend->itemText(layer.blend) +
                      (layer.object ? L(" · Object", " · Objet") : QString()) +
                      (!layer.mask.isNull() ? L(" · Mask", " · Masque") : QString());
        label(p, {row.left() + 94, y + 24, row.width() - 98, 18}, sub, 13, color(spec::grey, 205));
        y += 46;
    }
    const char *ids[] = {"LayerNew",   "LayerDup",     "LayerUp",    "LayerDown",
                         "LayerMerge", "LayerFlatten", "LayerDelete"};
    const char *icons[] = {"plus", "copy", "up", "down", "merge", "layers", "trash"};
    int x = side.center().x() - 112;
    for (int i = 0; i < 7; i++) {
        drawButton(p, {x, side.bottom() - 40, 32, 34}, ids[i], icons[i], ids[i]);
        x += 32;
    }
}
void Workspace::drawStrip(QPainter &p) {
    int current = std::max(0, int(v->m_files.indexOf(v->document.source)));
    int count = v->m_strip->count();
    for (int i = std::max(0, current - width() / 196 - 2); i < std::min(count, current + width() / 196 + 3);
         ++i) {
        QRect r(width() / 2 + (i - current) * 98 - 46, height() - 80, 92, 66);
        auto item = v->m_strip->item(i);
        QPixmap image = item->icon().pixmap(184, 132);
        if (!image.isNull()) {
            p.save();
            p.setClipRect(r);
            p.drawPixmap(
                QRect(r.center() -
                          QPoint(image.size().scaled(r.size(), Qt::KeepAspectRatioByExpanding).width() / 2,
                                 image.size().scaled(r.size(), Qt::KeepAspectRatioByExpanding).height() / 2),
                      image.size().scaled(r.size(), Qt::KeepAspectRatioByExpanding)),
                image);
            p.restore();
        }
        if (i == current) {
            p.setPen(QPen(color(spec::accent), 2.5));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r.adjusted(-2, -2, 2, 2), 5, 5);
        }
        m_hits.append({r, "file:" + QString::number(i), item->text()});
    }
}
void Workspace::mouseMoveEvent(QMouseEvent *event) {
    m_hover = event->pos();
    update();
    for (auto it = m_hits.rbegin(); it != m_hits.rend(); ++it)
        if (it->rect.contains(m_hover)) {
            setToolTip(it->tip);
            return;
        }
    setToolTip({});
}
void Workspace::mousePressEvent(QMouseEvent *event) {
    for (auto it = m_hits.rbegin(); it != m_hits.rend(); ++it)
        if (it->rect.contains(event->pos())) {
            if (event->button() == Qt::RightButton && it->command.startsWith("layer:")) {
                int i = it->command.mid(6).toInt();
                v->document.state.active = i;
                v->refresh();
                v->layerMenu(QPoint(4, (v->document.state.layers.size() - 1 - i) * 58 + 4));
                return;
            }
            if (event->button() == Qt::LeftButton) {
                dispatch(it->command);
                return;
            }
        }
    if (event->button() == Qt::RightButton && boxRect(spec::layers(width(), height())).contains(event->pos()))
        v->layerMenu({-1, -1});
}
void Workspace::mouseDoubleClickEvent(QMouseEvent *event) {
    for (auto hit : m_hits)
        if (hit.command.startsWith("layer:") && hit.rect.contains(event->pos())) {
            int i = hit.command.mid(6).toInt();
            auto &l = v->document.state.layers[i];
            bool ok = false;
            auto value = QInputDialog::getText(this, L("Rename layer", "Renommer le calque"),
                                               L("Name", "Nom"), QLineEdit::Normal, l.name, &ok);
            if (ok)
                v->change([&, i, value] {
                    v->document.checkpoint();
                    v->document.state.layers[i].name = value;
                });
            return;
        }
}
void Workspace::wheelEvent(QWheelEvent *event) {
    if (v->m_editing && boxRect(spec::layers(width(), height())).contains(event->position().toPoint())) {
        m_layerScroll += event->angleDelta().y() < 0 ? 1 : -1;
        update();
    } else
        v->canvas->zoom(std::pow(1.0015, event->angleDelta().y()));
}
void Workspace::dispatch(const QString &command) { v->workspaceCommand(command); }
void Workspace::setChannel(int value) { v->m_channel->setCurrentIndex(value); }
bool Workspace::galleryVisible() const { return m_gallery != nullptr; }
bool Workspace::closeTransient() {
    if (m_gallery) {
        m_gallery->hide();
        m_gallery->deleteLater();
        m_gallery = nullptr;
        update();
        sync();
        return true;
    }
    if (m_settings) {
        m_settings->hide();
        m_settings->deleteLater();
        m_settings = nullptr;
        return true;
    }
    if (m_effectPanel) {
        ++m_previewGeneration;
        m_effectPanel->hide();
        m_effectPanel->deleteLater();
        m_effectPanel = nullptr;
        m_effectSource = {};
        v->canvas->preview = {};
        v->canvas->update();
        sync();
        return true;
    }
    return false;
}
void Workspace::showGallery() {
    if (v->document.empty())
        return;
    if (m_gallery) {
        closeTransient();
        return;
    }
    if (m_effectPanel)
        closeTransient();
    if (v->m_mode)
        v->setWorkspaceMode(0);
    m_page = 0;
    rebuildGallery();
    sync();
}
void Workspace::rebuildGallery() {
    if (m_gallery) {
        m_gallery->hide();
        m_gallery->deleteLater();
        m_gallery = nullptr;
    }
    m_gallery = new QWidget(this);
    m_gallery->setObjectName("effectGallery");
    m_gallery->setStyleSheet("#effectGallery{background:#1c1d21;border-radius:8px}");
    auto box = boxRect(spec::gallery(width(), height()));
    m_gallery->setGeometry(box);
    int w = box.width(), h = box.height();
    auto title = new QLabel(L("Effects gallery", "Galerie d’effets"), m_gallery);
    title->setGeometry(16, 6, w - 148, 30);
    title->setStyleSheet("font-size:15px;font-weight:600");
    auto note = new QLabel(L("Original test image — previews with example settings",
                             "Image de test originale — aperçus avec réglages d’exemple"),
                           m_gallery);
    note->setGeometry(16, 38, w - 148, 38);
    note->setStyleSheet("color:#a8adb5;font-size:12px");
    auto sample = new QLabel(m_gallery);
    sample->setGeometry(w - 120, 8, 104, 69);
    sample->setPixmap(QPixmap::fromImage(m_sample).scaled(104, 69));
    for (int i = 0; i < 2; i++) {
        auto b = new QPushButton(i ? L("Whole image", "Image entière") : L("Active layer", "Calque actif"),
                                 m_gallery);
        b->setGeometry(12 + i * (w - 24) / 2, 84, (w - 24) / 2 - 4, 34);
        b->setCheckable(true);
        b->setChecked(m_whole == bool(i));
        connect(b, &QPushButton::clicked, this, [this, i] {
            m_whole = i;
            rebuildGallery();
        });
    }
    struct Entry {
        QString id, name, category;
        QJsonObject native;
    };
    QVector<Entry> entries;
    for (int i = 0; i < 13; i++)
        entries.append(
            {spec::effectIds[i], text(spec::effects[i].key), L("Built-in effect", "Effet intégré"), {}});
    for (auto value : extensionCatalog()["effects"].toArray()) {
        auto e = value.toObject();
        entries.append({e["id"].toString(), e["name"].toString(), e["plugin"].toString(), e});
    }
    int cols = w >= 500 ? 3 : 2, rows = std::max(1, (h - 172) / 190), perPage = cols * rows,
        pages = (entries.size() + perPage - 1) / perPage;
    m_page = std::clamp(m_page, 0, std::max(0, pages - 1));
    int cw = (w - 24) / cols, ch = (h - 172) / rows;
    for (int k = 0; k < perPage && m_page * perPage + k < entries.size(); k++) {
        auto e = entries[m_page * perPage + k];
        auto card = new QPushButton(m_gallery);
        card->setObjectName("effectCard");
        card->setGeometry(12 + (k % cols) * cw, 128 + (k / cols) * ch, cw - 6, ch - 6);
        card->setStyleSheet("background:#292a2e;border:0;border-radius:5px;padding:0");
        auto image = new QLabel(card);
        int pw = std::min(cw - 18, int((ch - 54) * 1.5));
        image->setGeometry((card->width() - pw) / 2, 6, pw, pw * 2 / 3);
        image->setAttribute(Qt::WA_TransparentForMouseEvents);
        if (e.native.isEmpty()) {
            int index = 0;
            while (index < 13 && e.id != spec::effectIds[index])
                index++;
            QVector<double> values;
            for (int i = 0; i < spec::effects[index].count; i++)
                values << spec::effects[index].p[i].def;
            if (index == 0) {
                values[0] = 15;
                values[1] = 35;
            }
            if (index == 1) {
                values[0] = 55;
                values[1] = 25;
            }
            if (index == 2)
                values[0] = 75;
            if (index == 6)
                values[0] = 3;
            if (index == 8)
                values[0] = 10;
            if (index == 12)
                values[0] = 65;
            image->setPixmap(
                QPixmap::fromImage(Document::configuredEffect(m_sample, e.id, values)).scaled(image->size()));
        } else {
            auto watcher = new QFutureWatcher<QImage>(card);
            QPointer<QLabel> target = image;
            auto sample = m_sample;
            connect(watcher, &QFutureWatcherBase::finished, card, [watcher, target] {
                if (target)
                    target->setPixmap(QPixmap::fromImage(watcher->result()).scaled(target->size()));
                watcher->deleteLater();
            });
            watcher->setFuture(QtConcurrent::run([sample, e] {
                QString error;
                QVector<double> values;
                for (auto p : e.native["params"].toArray())
                    values << p.toObject()["default"].toDouble();
                return nativeEffect(sample, e.id, values, error, 5000);
            }));
        }
        auto name = new QLabel(e.name, card);
        name->setGeometry(8, image->geometry().bottom() + 4, cw - 24, 24);
        name->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto category = new QLabel(e.category, card);
        category->setGeometry(8, image->geometry().bottom() + 28, cw - 24, 24);
        category->setStyleSheet("color:#a8adb5");
        category->setAttribute(Qt::WA_TransparentForMouseEvents);
        connect(card, &QPushButton::clicked, this, [this, e] { openEffect(e.id, e.name, e.native); });
    }
    for (int i = 0; i < 2; i++) {
        auto b = new QPushButton(i ? "›" : "‹", m_gallery);
        b->setGeometry(12 + i * 46, h - 38, 42, 30);
        b->setEnabled(i ? m_page + 1 < pages : m_page > 0);
        connect(b, &QPushButton::clicked, this, [this, i] {
            m_page += i ? 1 : -1;
            rebuildGallery();
        });
    }
    auto count = new QLabel(QString("%1 / %2").arg(m_page + 1).arg(pages), m_gallery);
    count->setGeometry(106, h - 38, 62, 30);
    count->setAlignment(Qt::AlignCenter);
    auto ext = new QPushButton(
        L("Add tools / effects — plugins folder", "Ajouter des outils / effets — dossier des plugins"),
        m_gallery);
    ext->setGeometry(174, h - 38, w - 186, 30);
    ext->setStyleSheet("color:#4aa8ff;background:transparent;border:0");
    connect(ext, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QCoreApplication::applicationDirPath() + "/plugins"));
    });
    m_gallery->show();
    m_gallery->raise();
    update();
}
void Workspace::openEffect(const QString &id, const QString &name, const QJsonObject &native) {
    closeTransient();
    m_effect = id;
    m_effectAmount = 1;
    m_effectValues.clear();
    auto layer = v->document.state.layers[v->document.state.active];
    layer.maskEnabled = false;
    m_effectSource = m_whole ? v->document.composite() : v->document.rendered(layer);
    m_effectPanel = new QWidget(this);
    m_effectPanel->setObjectName("effectParameters");
    m_effectPanel->setStyleSheet("#effectParameters{background:#1c1d21;border-radius:8px}");
    auto layout = new QVBoxLayout(m_effectPanel);
    layout->setContentsMargins(12, 12, 12, 12);
    auto title = new QLabel(name);
    title->setStyleSheet("font-size:15px;font-weight:600");
    layout->addWidget(title);
    auto target = new QLabel(m_whole ? L("Whole image", "Image entière") : L("Active layer", "Calque actif"));
    target->setStyleSheet("color:#a8adb5");
    layout->addWidget(target);
    if (native.isEmpty()) {
        int index = 0;
        while (index < 13 && id != spec::effectIds[index])
            index++;
        auto def = spec::effects[std::min(index, 12)];
        for (int i = 0; i < def.count; i++)
            m_effectValues << def.p[i].def;
        for (int i = 0; i < def.count; i++) {
            auto param = def.p[i];
            layout->addWidget(new QLabel(text(param.key)));
            auto input = new QDoubleSpinBox;
            input->setRange(param.min, param.max);
            input->setValue(param.def);
            input->setDecimals(param.fmt == spec::kEv ? 2 : 1);
            layout->addWidget(input);
            connect(input, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, i](double value) {
                m_effectValues[i] = value;
                effectPreview();
            });
        }
    } else {
        auto fields = native["params"].toArray();
        for (auto f : fields)
            m_effectValues << f.toObject()["default"].toDouble();
        for (int i = 0; i < fields.size(); i++) {
            auto f = fields[i].toObject();
            if (f["type"].toInt() > 3)
                continue;
            layout->addWidget(new QLabel(f["name"].toString()));
            auto input = new QDoubleSpinBox;
            input->setRange(f["min"].toDouble(), std::max(f["max"].toDouble(), f["min"].toDouble() + 1));
            input->setValue(m_effectValues[i]);
            layout->addWidget(input);
            connect(input, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, i](double val) {
                m_effectValues[i] = val;
                effectPreview();
            });
        }
    }
    auto preview = new QCheckBox(L("Preview", "Aperçu"));
    preview->setChecked(true);
    layout->addWidget(preview);
    connect(preview, &QCheckBox::toggled, this, [this](bool enabled) {
        if (enabled)
            effectPreview();
        else {
            v->canvas->preview = {};
            v->canvas->update();
        }
    });
    layout->addStretch();
    auto apply = new QPushButton(L("Apply", "Appliquer"));
    apply->setObjectName("effectApply");
    apply->setStyleSheet("background:#4295db;color:#0b1a2a;border:0");
    layout->addWidget(apply);
    connect(apply, &QPushButton::clicked, this, [this] { applyEffect(); });
    auto cancel = new QPushButton(L("Cancel", "Annuler"));
    layout->addWidget(cancel);
    connect(cancel, &QPushButton::clicked, this, [this] { closeTransient(); });
    m_effectPanel->show();
    sync();
    effectPreview();
}
void Workspace::effectPreview() {
    auto id = m_effect;
    auto values = m_effectValues;
    auto source = m_effectSource.sizeInBytes() <= 12 * 1024 * 1024
                      ? m_effectSource
                      : m_effectSource.scaled(1400, 1000, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    auto generation = ++m_previewGeneration;
    auto watcher = new QFutureWatcher<QPair<QImage, QString>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, generation] {
        auto result = watcher->result();
        watcher->deleteLater();
        if (!m_effectPanel || generation != m_previewGeneration)
            return;
        if (result.first.isNull())
            return;
        auto image =
            result.first.scaled(v->document.state.size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        if (!m_whole) {
            auto state = v->document.state;
            auto &l = v->document.state.layers[v->document.state.active];
            l.pixels = image;
            l.object = false;
            v->canvas->preview = v->document.composite();
            v->document.state = state;
        } else
            v->canvas->preview = image;
        v->canvas->update();
    });
    watcher->setFuture(QtConcurrent::run([source, id, values] {
        QString error;
        return qMakePair(id.startsWith("native:") ? nativeEffect(source, id, values, error, 5000)
                                                  : Document::configuredEffect(source, id, values),
                         error);
    }));
}
void Workspace::applyEffect() {
    auto source = m_effectSource;
    auto id = m_effect;
    auto values = m_effectValues;
    bool whole = m_whole;
    auto generation = ++m_previewGeneration;
    auto progress = new QProgressDialog(L("Applying effect…", "Application de l’effet…"),
                                        L("Cancel", "Annuler"), 0, 0, v);
    progress->setWindowTitle("CyImgView");
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    auto watcher = new QFutureWatcher<QPair<QImage, QString>>(this);
    auto cancelled = std::make_shared<bool>(false);
    connect(progress, &QProgressDialog::canceled, this, [cancelled] { *cancelled = true; });
    connect(watcher, &QFutureWatcherBase::finished, this,
            [this, watcher, progress, cancelled, whole, generation] {
                auto result = watcher->result();
                watcher->deleteLater();
                progress->reset();
                progress->hide();
                progress->deleteLater();
                if (*cancelled || !m_effectPanel || generation != m_previewGeneration)
                    return;
                if (result.first.isNull()) {
                    QMessageBox::warning(this, "CyImgView", result.second);
                    return;
                }
                closeTransient();
                v->change([this, result, whole] {
                    v->document.checkpoint();
                    if (whole)
                        v->document.flatten();
                    v->document.rasterize(v->document.state.active);
                    v->document.state.layers[v->document.state.active].pixels = result.first;
                });
            });
    watcher->setFuture(QtConcurrent::run([source, id, values] {
        QString error;
        return qMakePair(id.startsWith("native:") ? nativeEffect(source, id, values, error)
                                                  : Document::configuredEffect(source, id, values),
                         error);
    }));
    progress->show();
}
void Workspace::enterAdjustment(int mode) {
    clearAdjustment();
    closeTransient();
    auto layer = v->document.state.layers[v->document.state.active];
    layer.maskEnabled = false;
    m_adjustSource = v->document.rendered(layer);
    m_adjust = new PhotoPanel(mode, m_adjustSource, extensionCatalog()["effects"].toArray(), this);
    m_adjust->changed = [this] { adjustPreview(); };
    m_photoOptions = new QWidget(this);
    m_photoOptions->setObjectName("photoOptions");
    m_photoOptions->setStyleSheet("#photoOptions{background:#18191b}");
    auto line = new QHBoxLayout(m_photoOptions);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(6);
    line->addStretch();
    auto original = new QCheckBox(L("Original", "Original"));
    line->addWidget(original);
    connect(original, &QCheckBox::toggled, this, [this](bool on) {
        if (m_adjust)
            m_adjust->original(on);
    });
    auto reset = new QPushButton(L("Reset", "Réinitialiser"));
    line->addWidget(reset);
    connect(reset, &QPushButton::clicked, this, [this] {
        if (m_adjust)
            m_adjust->reset();
    });
    auto cancel = new QPushButton(L("Cancel mode", "Annuler le mode"));
    line->addWidget(cancel);
    connect(cancel, &QPushButton::clicked, this, [this] { cancelAdjustment(); });
    auto apply = new QPushButton(L("Apply", "Appliquer"));
    apply->setObjectName("primary");
    line->addWidget(apply);
    connect(apply, &QPushButton::clicked, this, [this] { v->setWorkspaceMode(0); });
    m_adjust->show();
    m_photoOptions->show();
    sync();
}
QImage Workspace::adjustmentResult() const { return m_adjust ? m_adjust->result(m_adjustSource) : QImage(); }
void Workspace::adjustPreview() {
    if (!m_adjust || m_adjustSource.isNull())
        return;
    auto image = (m_adjust->showOriginal || m_adjust->identity())
                     ? m_adjustSource
                     : m_adjust
                           ->result(m_adjustSource.sizeInBytes() <= 12 * 1024 * 1024
                                        ? m_adjustSource
                                        : m_adjustSource.scaled(1400, 1000, Qt::KeepAspectRatio,
                                                                Qt::SmoothTransformation))
                           .scaled(m_adjustSource.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (image.isNull())
        return;
    auto state = v->document.state;
    auto &layer = v->document.state.layers[state.active];
    layer.pixels = image;
    layer.object = false;
    layer.transform = QTransform();
    v->canvas->preview = v->document.composite();
    v->document.state = state;
    v->canvas->update();
}
void Workspace::clearAdjustment() {
    if (m_adjust) {
        m_adjust->hide();
        m_adjust->deleteLater();
    }
    if (m_photoOptions) {
        m_photoOptions->hide();
        m_photoOptions->deleteLater();
    }
    m_adjust = nullptr;
    m_photoOptions = nullptr;
    m_adjustSource = {};
    v->canvas->preview = {};
}
void Workspace::cancelAdjustment() {
    clearAdjustment();
    v->m_mode = 0;
    v->canvas->preview = {};
    v->canvas->tool = Tool::Move;
    sync();
    v->canvas->fit();
}
void Workspace::showSettings() {
    if (m_settings) {
        closeTransient();
        return;
    }
    m_settings = new QWidget(this);
    m_settings->setObjectName("preferencesPanel");
    m_settings->setStyleSheet("#preferencesPanel{background:#1c1d21;border-radius:8px}");
    auto form = new QFormLayout(m_settings);
    form->setContentsMargins(18, 18, 18, 18);
    auto title = new QLabel(L("Settings", "Paramètres"));
    title->setStyleSheet("font-size:18px;font-weight:600");
    form->addRow(title);
    auto film = new QCheckBox;
    film->setChecked(m_strip);
    form->addRow(L("Show filmstrip", "Afficher la pellicule"), film);
    connect(film, &QCheckBox::toggled, this, [this](bool b) {
        m_strip = b;
        sync();
        v->canvas->fit();
    });
    auto automatic = new QCheckBox;
    automatic->setChecked(v->m_auto->isChecked());
    automatic->setEnabled(v->m_updater && v->m_updater->installation().managed);
    form->addRow(L("Check for updates automatically", "Rechercher automatiquement les mises à jour"),
                 automatic);
    connect(automatic, &QCheckBox::toggled, this, [this](bool b) {
        if (v->m_updater)
            v->m_updater->setAutomatic(b);
    });
    auto language = new QComboBox;
    language->addItem("English", "en");
    language->addItem("Français", "fr");
    language->setCurrentIndex(french ? 1 : 0);
    form->addRow(L("Interface language", "Langue de l’interface"), language);
    connect(language, qOverload<int>(&QComboBox::activated), this, [this, language] {
        v->m_settings->setValue("settings/language", language->currentData());
        QMessageBox::information(this, "CyImgView",
                                 L("Restart to change language.", "Redémarrez pour changer de langue."));
    });
    auto update = new QPushButton(L("Check now", "Rechercher maintenant"));
    form->addRow(update);
    connect(update, &QPushButton::clicked, this, [this] {
        if (v->m_updater)
            v->m_updater->check();
    });
    auto close = new QPushButton(L("Close", "Fermer"));
    form->addRow(close);
    connect(close, &QPushButton::clicked, this, [this] { closeTransient(); });
    m_settings->show();
    sync();
}
} // namespace cyimg
