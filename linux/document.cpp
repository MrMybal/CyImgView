#include "document.h"
#include <QDataStream>
#include <QFile>
#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QSaveFile>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace cyimg {
namespace {
constexpr quint64 pixelBudget = 120000000;
void validate(QSize size, qsizetype layers = 1) {
    if (size.width() < 1 || size.height() < 1 || size.width() > 16384 || size.height() > 16384 ||
        layers < 1 || layers > 256 || quint64(size.width()) * size.height() * layers > pixelBudget)
        throw std::runtime_error("The document exceeds the image/layer memory limit.");
}
QImage blank(QSize size, QColor color = Qt::transparent) {
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        throw std::bad_alloc();
    image.fill(color);
    return image;
}
QPainter::CompositionMode mode(int i) {
    static const QPainter::CompositionMode values[] = {
        QPainter::CompositionMode_SourceOver, QPainter::CompositionMode_Multiply,
        QPainter::CompositionMode_Screen,     QPainter::CompositionMode_Overlay,
        QPainter::CompositionMode_Darken,     QPainter::CompositionMode_Lighten,
        QPainter::CompositionMode_Difference, QPainter::CompositionMode_Plus};
    return values[std::clamp(i, 0, 7)];
}
// CYE1 uses little-endian numbers, float32 and UTF-16 code units on ALL
// platforms. Never serialize Linux wchar_t (32 bits) into a Windows .cyimg
// document.
QString readText(QDataStream &in) {
    quint32 n;
    in >> n;
    if (n > 65536)
        throw std::runtime_error("Invalid project text length");
    QString s;
    s.reserve(int(n));
    for (quint32 i = 0; i < n; i++) {
        quint16 c;
        in >> c;
        s.append(QChar(c));
    }
    return s;
}
void writeText(QDataStream &out, const QString &s) {
    if (s.size() > 65536)
        throw std::runtime_error("Project text is too long");
    out << quint32(s.size());
    for (QChar c : s)
        out << quint16(c.unicode());
}
float number(QDataStream &in) {
    float f;
    in >> f;
    if (!std::isfinite(f) || std::abs(f) > 1000000)
        throw std::runtime_error("Invalid project number");
    return f;
}
QImage rawImage(QDataStream &in, QSize size) {
    auto image = blank(size);
    for (int y = 0; y < size.height(); y++)
        if (in.readRawData(reinterpret_cast<char *>(image.scanLine(y)), size.width() * 4) != size.width() * 4)
            throw std::runtime_error("Truncated project pixels");
    return image;
}
void writePixels(QDataStream &out, const QImage &image) {
    auto i = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < i.height(); y++)
        if (out.writeRawData(reinterpret_cast<const char *>(i.constScanLine(y)), i.width() * 4) !=
            i.width() * 4)
            throw std::runtime_error("Cannot write project pixels");
}
} // namespace
void Document::create(QSize size, QColor background) {
    validate(size);
    state = {size, {}, 0};
    Layer l;
    l.name = "Background";
    l.pixels = blank(size, background);
    state.layers.append(l);
    path.clear();
    source.clear();
    dirty = true;
    m_undo.clear();
    m_redo.clear();
}
void Document::fromImage(const QImage &image, const QString &filename) {
    validate(image.size());
    create(image.size(), Qt::transparent);
    state.layers[0].pixels = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    source = filename;
    dirty = false;
}
void Document::trimHistory() {
    quint64 bytes = 0;
    for (int i = m_undo.size() - 1; i >= 0; i--) {
        bytes += quint64(m_undo[i].size.width()) * m_undo[i].size.height() * m_undo[i].layers.size() * 4;
        if (bytes > 256 * 1024 * 1024 && i > 0) {
            m_undo.remove(0, i);
            break;
        }
    }
    while (m_undo.size() > 40)
        m_undo.removeFirst();
}
void Document::checkpoint() {
    if (empty())
        return;
    m_undo.append(state);
    m_redo.clear();
    trimHistory();
    dirty = true;
}
bool Document::undo() {
    if (m_undo.isEmpty())
        return false;
    m_redo.append(state);
    state = m_undo.takeLast();
    dirty = true;
    return true;
}
bool Document::redo() {
    if (m_redo.isEmpty())
        return false;
    m_undo.append(state);
    state = m_redo.takeLast();
    dirty = true;
    return true;
}
QImage Document::rendered(const Layer &l) const {
    QImage image = l.pixels;
    if (l.object) {
        image = blank(state.size);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.setTransform(l.transform);
        p.setOpacity(l.objectOpacity);
        QPen pen(l.color, l.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(pen);
        p.setBrush(l.filled ? QBrush(l.color) : Qt::NoBrush);
        QRectF r(l.a, l.b);
        r = r.normalized();
        if (l.tool == Tool::Rect)
            p.drawRect(r);
        else if (l.tool == Tool::Ellipse)
            p.drawEllipse(r);
        else if (l.tool == Tool::Text) {
            QFont f("Selawik");
            f.setWeight(QFont::DemiBold);
            f.setPixelSize(std::max(1, int(l.width)));
            p.setFont(f);
            p.setPen(l.color);
            p.drawText(r.isEmpty() ? QRectF(l.a, QSizeF(800, 300)) : r,
                       Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, l.text);
        } else {
            p.drawLine(l.a, l.b);
            if (l.tool == Tool::Arrow) {
                QLineF line(l.a, l.b);
                double angle = std::atan2(line.dy(), line.dx()), len = std::max(12.0, double(l.width) * 4);
                QPointF left = l.b - QPointF(std::cos(angle - .5) * len, std::sin(angle - .5) * len),
                        right = l.b - QPointF(std::cos(angle + .5) * len, std::sin(angle + .5) * len);
                p.drawLine(l.b, left);
                p.drawLine(l.b, right);
            }
        }
    }
    if (!l.mask.isNull() && l.maskEnabled) {
        image = image.copy();
        for (int y = 0; y < image.height(); y++) {
            auto *row = reinterpret_cast<QRgb *>(image.scanLine(y));
            auto *mask = l.mask.constScanLine(y);
            for (int x = 0; x < image.width(); x++) {
                int a = mask[x];
                QRgb c = row[x];
                row[x] =
                    qRgba(qRed(c) * a / 255, qGreen(c) * a / 255, qBlue(c) * a / 255, qAlpha(c) * a / 255);
            }
        }
    }
    return image;
}
QImage Document::composite() const {
    if (empty())
        return {};
    QImage result = blank(state.size);
    QPainter p(&result);
    for (const auto &l : state.layers)
        if (l.visible) {
            p.setCompositionMode(mode(l.blend));
            p.setOpacity(l.opacity);
            p.drawImage(0, 0, rendered(l));
        }
    return result;
}
void Document::addLayer(const QString &name, bool mask) {
    if (empty())
        return;
    validate(state.size, state.layers.size() + (mask ? 0 : 1));
    checkpoint();
    if (mask) {
        auto &l = state.layers[state.active];
        l.mask = QImage(state.size, QImage::Format_Grayscale8);
        l.mask.fill(255);
        l.maskEnabled = true;
    } else {
        Layer l;
        l.name = name;
        l.pixels = blank(state.size);
        state.layers.insert(++state.active, l);
    }
}
void Document::duplicateLayer() {
    if (empty())
        return;
    validate(state.size, state.layers.size() + 1);
    checkpoint();
    auto l = state.layers[state.active];
    l.name += " copy";
    state.layers.insert(++state.active, l);
}
void Document::removeLayer() {
    if (empty() || state.layers.size() == 1)
        return;
    checkpoint();
    state.layers.removeAt(state.active);
    state.active = std::min(state.active, int(state.layers.size()) - 1);
}
void Document::rasterize(int i) {
    if (i < 0 || i >= state.layers.size())
        return;
    auto &l = state.layers[i];
    bool maskEnabled = l.maskEnabled;
    l.maskEnabled = false;
    l.pixels = rendered(l);
    l.maskEnabled = maskEnabled;
    l.object = false;
}
void Document::mergeDown() {
    if (state.active < 1)
        return;
    checkpoint();
    int n = state.active;
    Layer merged = state.layers[n - 1];
    QImage image = blank(state.size);
    QPainter p(&image);
    for (int i : {n - 1, n}) {
        const auto &layer = state.layers[i];
        if (!layer.visible)
            continue;
        p.setCompositionMode(mode(layer.blend));
        p.setOpacity(layer.opacity);
        p.drawImage(0, 0, rendered(layer));
    }
    p.end();
    merged.pixels = image;
    merged.mask = {};
    merged.maskEnabled = false;
    merged.object = false;
    merged.opacity = 1;
    merged.blend = 0;
    merged.visible = true;
    merged.transform = {};
    state.layers[n - 1] = merged;
    state.layers.removeAt(n);
    state.active--;
}
void Document::flatten() {
    if (empty())
        return;
    QImage image = composite();
    Layer l;
    l.name = "Merged image";
    l.pixels = image;
    state.layers = {l};
    state.active = 0;
}
void Document::resize(QSize size) {
    validate(size, state.layers.size());
    checkpoint();
    double x = double(size.width()) / state.size.width(), y = double(size.height()) / state.size.height();
    for (auto &l : state.layers) {
        l.pixels = l.pixels.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        if (!l.mask.isNull())
            l.mask = l.mask.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                         .convertToFormat(QImage::Format_Grayscale8);
        l.transform = l.transform * QTransform::fromScale(x, y);
    }
    state.size = size;
}
void Document::crop(QRect r) {
    r = r.intersected(QRect(QPoint(), state.size));
    if (r.isEmpty())
        return;
    checkpoint();
    for (auto &l : state.layers) {
        l.pixels = l.pixels.copy(r);
        if (!l.mask.isNull())
            l.mask = l.mask.copy(r);
        l.transform = l.transform * QTransform::fromTranslate(-r.x(), -r.y());
    }
    state.size = r.size();
}
void Document::transformImage(bool h, bool v, int angle) {
    if (empty())
        return;
    checkpoint();
    QSize previous = state.size;
    QTransform mirror(h ? -1 : 1, 0, 0, v ? -1 : 1, h ? previous.width() : 0, v ? previous.height() : 0);
    QTransform rotation = QImage::trueMatrix(QTransform().rotate(angle), previous.width(), previous.height());
    QTransform world = mirror * rotation;
    QSize size = angle % 180 == 0 ? previous : QSize(previous.height(), previous.width());
    for (auto &l : state.layers) {
        if (l.object) {
            l.transform = l.transform * world;
            l.pixels = blank(size);
        } else
            l.pixels = l.pixels.mirrored(h, v).transformed(QTransform().rotate(angle));
        if (!l.mask.isNull())
            l.mask = l.mask.mirrored(h, v).transformed(QTransform().rotate(angle));
    }
    state.size = size;
}

bool Document::paint(QPointF a, QPointF b, QColor color, float width, bool erase, bool onMask,
                     QRect selection) {
    if (empty())
        return false;
    auto &l = state.layers[state.active];
    if (l.object && !onMask)
        return false;
    if (onMask) {
        if (l.mask.isNull())
            return false;
        QImage mask = l.mask.convertToFormat(QImage::Format_ARGB32);
        QPainter p(&mask);
        if (!selection.isEmpty())
            p.setClipRect(selection);
        p.setRenderHint(QPainter::Antialiasing);
        int value = erase ? 0 : qGray(color.rgb());
        p.setPen(QPen(QColor(value, value, value), width, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(a, b);
        p.end();
        l.mask = mask.convertToFormat(QImage::Format_Grayscale8);
    } else {
        QPainter p(&l.pixels);
        if (!selection.isEmpty())
            p.setClipRect(selection);
        p.setRenderHint(QPainter::Antialiasing);
        p.setCompositionMode(erase ? QPainter::CompositionMode_Clear : QPainter::CompositionMode_SourceOver);
        p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(a, b);
    }
    dirty = true;
    return true;
}
void Document::fill(QPoint start, QColor color, QRect selection) {
    if (empty())
        return;
    auto &l = state.layers[state.active];
    if (l.object || !QRect(QPoint(), state.size).contains(start))
        return;
    checkpoint();
    QImage image = l.pixels.convertToFormat(QImage::Format_ARGB32);
    QRgb before = image.pixel(start), after = color.rgba();
    if (before == after)
        return;
    QRect bounds = selection.isEmpty() ? image.rect() : selection.intersected(image.rect());
    if (!bounds.contains(start))
        return;
    QVector<QPoint> pending{start};
    image.setPixel(start, after);
    while (!pending.isEmpty()) {
        auto p = pending.takeLast();
        for (QPoint d : {QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)}) {
            auto n = p + d;
            if (bounds.contains(n) && image.pixel(n) == before) {
                image.setPixel(n, after);
                pending.append(n);
            }
        }
    }
    l.pixels = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}
void Document::gradient(QPointF a, QPointF b, QColor first, QColor second, QRect selection) {
    if (empty() || state.layers[state.active].object)
        return;
    checkpoint();
    QPainter p(&state.layers[state.active].pixels);
    if (!selection.isEmpty())
        p.setClipRect(selection);
    QLinearGradient g(a, b);
    g.setColorAt(0, first);
    g.setColorAt(1, second);
    p.fillRect(QRect(QPoint(), state.size), g);
}
QImage Document::effect(QImage input, const QString &id, double amount) {
    if (input.isNull())
        return {};
    amount = std::clamp(amount, -4., 4.);
    auto image = input.convertToFormat(QImage::Format_ARGB32);
    if (id == "pixelate") {
        int divisor = std::max(1, int(4 + std::abs(amount) * 20));
        return image
            .scaled(std::max(1, image.width() / divisor), std::max(1, image.height() / divisor),
                    Qt::IgnoreAspectRatio, Qt::FastTransformation)
            .scaled(image.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation)
            .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    if (id == "blur" || id == "sharpen") {
        int radius = std::clamp(int(std::abs(amount) * 3), 1, 12);
        QImage horizontal(image.size(), QImage::Format_ARGB32), blurred(image.size(), QImage::Format_ARGB32);
        for (int y = 0; y < image.height(); y++) {
            int sum[4]{};
            for (int x = -radius; x < image.width() + radius; x++) {
                auto plus = image.pixel(std::clamp(x + radius, 0, image.width() - 1), y);
                if (x == -radius)
                    for (int i = -radius; i <= radius; i++) {
                        auto c = image.pixel(std::clamp(i + x, 0, image.width() - 1), y);
                        sum[0] += qRed(c);
                        sum[1] += qGreen(c);
                        sum[2] += qBlue(c);
                        sum[3] += qAlpha(c);
                    }
                else {
                    auto minus = image.pixel(std::clamp(x - radius - 1, 0, image.width() - 1), y);
                    sum[0] += qRed(plus) - qRed(minus);
                    sum[1] += qGreen(plus) - qGreen(minus);
                    sum[2] += qBlue(plus) - qBlue(minus);
                    sum[3] += qAlpha(plus) - qAlpha(minus);
                }
                if (x >= 0 && x < image.width())
                    horizontal.setPixel(x, y,
                                        qRgba(sum[0] / (radius * 2 + 1), sum[1] / (radius * 2 + 1),
                                              sum[2] / (radius * 2 + 1), sum[3] / (radius * 2 + 1)));
            }
        }
        for (int x = 0; x < image.width(); x++)
            for (int y = 0; y < image.height(); y++) {
                int r = 0, g = 0, b = 0, a = 0;
                for (int i = -radius; i <= radius; i++) {
                    auto c = horizontal.pixel(x, std::clamp(y + i, 0, image.height() - 1));
                    r += qRed(c);
                    g += qGreen(c);
                    b += qBlue(c);
                    a += qAlpha(c);
                }
                int n = radius * 2 + 1;
                blurred.setPixel(x, y, qRgba(r / n, g / n, b / n, a / n));
            }
        if (id == "blur")
            return blurred.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < image.height(); y++)
            for (int x = 0; x < image.width(); x++) {
                auto c = image.pixel(x, y), b = blurred.pixel(x, y);
                auto f = [&](int a, int v) { return std::clamp(int(a + (a - v) * amount), 0, 255); };
                image.setPixel(
                    x, y,
                    qRgba(f(qRed(c), qRed(b)), f(qGreen(c), qGreen(b)), f(qBlue(c), qBlue(b)), qAlpha(c)));
            }
        return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    for (int y = 0; y < image.height(); y++) {
        auto *row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); x++) {
            QRgb c = row[x];
            double r = qRed(c), g = qGreen(c), b = qBlue(c), gray = .2126 * r + .7152 * g + .0722 * b;
            if (id == "grayscale")
                r = g = b = gray;
            else if (id == "invert") {
                r = 255 - r;
                g = 255 - g;
                b = 255 - b;
            } else if (id == "sepia") {
                r = .393 * qRed(c) + .769 * qGreen(c) + .189 * qBlue(c);
                g = .349 * qRed(c) + .686 * qGreen(c) + .168 * qBlue(c);
                b = .272 * qRed(c) + .534 * qGreen(c) + .131 * qBlue(c);
            } else if (id == "exposure") {
                double v = std::pow(2., amount);
                r *= v;
                g *= v;
                b *= v;
            } else if (id == "contrast") {
                double v = std::max(0., 1. + amount);
                r = (r - 128) * v + 128;
                g = (g - 128) * v + 128;
                b = (b - 128) * v + 128;
            } else if (id == "saturation") {
                r = gray + (r - gray) * (1 + amount);
                g = gray + (g - gray) * (1 + amount);
                b = gray + (b - gray) * (1 + amount);
            } else if (id == "warmth") {
                r += amount * 25;
                b -= amount * 25;
            } else if (id == "threshold")
                r = g = b = gray > std::clamp(128. + amount * 64, 0., 255.) ? 255 : 0;
            else if (id == "vignette") {
                double dx = (x - image.width() / 2.) / (image.width() / 2.),
                       dy = (y - image.height() / 2.) / (image.height() / 2.);
                double v = std::clamp(1. - (dx * dx + dy * dy) * std::abs(amount) * .45, 0., 1.);
                r *= v;
                g *= v;
                b *= v;
            } else if (id == "shadows" || id == "highlights") {
                double weight = id == "shadows" ? std::pow(1 - gray / 255, 2) : std::pow(gray / 255, 2);
                r += amount * 80 * weight;
                g += amount * 80 * weight;
                b += amount * 80 * weight;
            }
            if (id == "grayscale" || id == "sepia" || id == "invert") {
                double mix = std::clamp(amount, 0., 1.);
                r = qRed(c) + (r - qRed(c)) * mix;
                g = qGreen(c) + (g - qGreen(c)) * mix;
                b = qBlue(c) + (b - qBlue(c)) * mix;
            }
            row[x] = qRgba(std::clamp(int(r), 0, 255), std::clamp(int(g), 0, 255), std::clamp(int(b), 0, 255),
                           qAlpha(c));
        }
    }
    return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}
QImage Document::configuredEffect(QImage source, const QString &id, const QVector<double> &values) {
    auto val = [&](int i, double fallback = 0.) { return values.value(i, fallback); };
    if (source.isNull())
        return {};
    if (id == "grayscale" || id == "sepia" || id == "invert")
        return effect(source, id, val(0, 100) / 100.);
    if (id == "exposure")
        return effect(source, id, val(0) / 100.);
    if (id == "pixelate") {
        int block = std::max(2, int(val(0, 16)));
        return source
            .scaled(std::max(1, source.width() / block), std::max(1, source.height() / block),
                    Qt::IgnoreAspectRatio, Qt::FastTransformation)
            .scaled(source.size(), Qt::IgnoreAspectRatio, Qt::FastTransformation);
    }
    if (id == "blur" || id == "sharpen") {
        int radius = std::clamp(qRound(id == "blur" ? val(0, 8) : val(1, 2)), 0, 250);
        if (!radius)
            return source;
        auto image = source.convertToFormat(QImage::Format_ARGB32);
        QImage first(image.size(), image.format()), second(image.size(), image.format());
        for (int pass = 0; pass < 2; pass++) {
            auto &input = pass ? first : image;
            auto &output = pass ? second : first;
            int length = pass ? image.height() : image.width(), lines = pass ? image.width() : image.height();
            for (int line = 0; line < lines; line++) {
                int sums[4]{};
                auto pixel = [&](int at) {
                    return pass ? input.pixel(line, std::clamp(at, 0, length - 1))
                                : input.pixel(std::clamp(at, 0, length - 1), line);
                };
                auto add = [&](QRgb c, int sign) {
                    sums[0] += qRed(c) * sign;
                    sums[1] += qGreen(c) * sign;
                    sums[2] += qBlue(c) * sign;
                    sums[3] += qAlpha(c) * sign;
                };
                for (int x = -radius; x <= radius; x++)
                    add(pixel(x), 1);
                for (int x = 0; x < length; x++) {
                    int n = radius * 2 + 1;
                    auto c = qRgba(sums[0] / n, sums[1] / n, sums[2] / n, sums[3] / n);
                    if (pass)
                        output.setPixel(line, x, c);
                    else
                        output.setPixel(x, line, c);
                    add(pixel(x - radius), -1);
                    add(pixel(x + radius + 1), 1);
                }
            }
        }
        if (id == "blur")
            return second.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        for (int y = 0; y < image.height(); y++)
            for (int x = 0; x < image.width(); x++) {
                auto a = image.pixel(x, y), b = second.pixel(x, y);
                auto channel = [&](int a, int b) {
                    return std::clamp(qRound(a + (a - b) * val(0, 100) / 100), 0, 255);
                };
                image.setPixel(x, y,
                               qRgba(channel(qRed(a), qRed(b)), channel(qGreen(a), qGreen(b)),
                                     channel(qBlue(a), qBlue(b)), qAlpha(a)));
            }
        return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    auto image = source.convertToFormat(QImage::Format_ARGB32);
    QImage original = image;
    for (int y = 0; y < image.height(); y++) {
        auto row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); x++) {
            QRgb c = row[x];
            double r = qRed(c), g = qGreen(c), b = qBlue(c);
            if (id == "brightness_contrast") {
                double contrast = 1 + val(1) / 100.;
                r = (r - 128) * contrast + 128 + val(0) * 2.55;
                g = (g - 128) * contrast + 128 + val(0) * 2.55;
                b = (b - 128) * contrast + 128 + val(0) * 2.55;
            } else if (id == "hue_saturation") {
                auto col = QColor::fromRgb(c);
                float h, s, v;
                col.getHsvF(&h, &s, &v);
                if (h < 0)
                    h = 0;
                h = std::fmod(h + val(0) / 360. + 1., 1.);
                s = std::clamp(float(s * (1 + val(1) / 100.)), 0.f, 1.f);
                col.setHsvF(h, s, v);
                r = col.red() + val(2) * 2.55;
                g = col.green() + val(2) * 2.55;
                b = col.blue() + val(2) * 2.55;
            } else if (id == "temperature") {
                r += val(0) * .25;
                g += val(1) * .25;
                b -= val(0) * .25;
            } else if (id == "posterize") {
                double steps = std::clamp(val(0, 4), 2., 16.) - 1;
                r = std::round(r / 255 * steps) * 255 / steps;
                g = std::round(g / 255 * steps) * 255 / steps;
                b = std::round(b / 255 * steps) * 255 / steps;
            } else if (id == "vignette") {
                double dx = (x - image.width() / 2.) / (image.width() / 2.),
                       dy = (y - image.height() / 2.) / (image.height() / 2.);
                double radius = .1 + .9 * val(1, 50) / 100.,
                       edge = std::max(0., std::hypot(dx, dy) - radius) / std::max(.01, 1.414 - radius),
                       gain = std::clamp(1 - edge * edge * val(0, 60) / 100., 0., 1.);
                r *= gain;
                g *= gain;
                b *= gain;
            } else if (id == "emboss") {
                double angle = val(1, 135) * 3.141592653589793 / 180;
                int xx = std::clamp(x + qRound(std::cos(angle)), 0, image.width() - 1),
                    yy = std::clamp(y + qRound(std::sin(angle)), 0, image.height() - 1);
                auto neighbor = original.pixel(xx, yy);
                r = g = b = 128 + (qGray(c) - qGray(neighbor)) * val(0, 10) / 10.;
            }
            row[x] = qRgba(std::clamp(qRound(r), 0, 255), std::clamp(qRound(g), 0, 255),
                           std::clamp(qRound(b), 0, 255), qAlpha(c));
        }
    }
    return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}
void Document::applyEffect(const QString &id, double amount, bool whole) {
    if (empty())
        return;
    checkpoint();
    if (whole)
        flatten();
    rasterize(state.active);
    state.layers[state.active].pixels = effect(state.layers[state.active].pixels, id, amount);
}
bool Document::openProject(const QString &filename, QString &error) {
    try {
        QFile file(filename);
        if (!file.open(QIODevice::ReadOnly))
            throw std::runtime_error("Cannot open project");
        QDataStream in(&file);
        in.setByteOrder(QDataStream::LittleEndian);
        in.setFloatingPointPrecision(QDataStream::SinglePrecision);
        quint32 magic, w, h, n, active;
        in >> magic >> w >> h >> n >> active;
        if (magic != 0x31455943 || active >= n)
            throw std::runtime_error("Invalid project header");
        validate(QSize(int(w), int(h)), n);
        State fresh{QSize(int(w), int(h)), {}, int(active)};
        for (quint32 i = 0; i < n; i++) {
            Layer l;
            l.name = readText(in);
            quint32 flags, tool, fill, color;
            in >> flags;
            l.opacity = number(in);
            qint32 blend;
            in >> blend >> tool;
            float ax = number(in), ay = number(in), bx = number(in), by = number(in);
            l.a = {ax, ay};
            l.b = {bx, by};
            in >> color;
            l.color = QColor::fromRgb(color);
            l.width = number(in);
            l.objectOpacity = number(in);
            in >> fill;
            l.text = readText(in);
            float m11 = number(in), m12 = number(in), m21 = number(in), m22 = number(in), dx = number(in),
                  dy = number(in);
            l.transform = QTransform(m11, m12, m21, m22, dx, dy);
            if (flags > 15 || blend < 0 || blend > 7 || tool < 3 || tool > 7 || fill > 1 || l.opacity < 0 ||
                l.opacity > 1 || l.objectOpacity < 0 || l.objectOpacity > 1 || l.width <= 0)
                throw std::runtime_error("Invalid project layer");
            l.visible = flags & 1;
            l.object = flags & 2;
            l.maskEnabled = flags & 8;
            l.blend = blend;
            l.tool = Tool(tool);
            l.filled = fill;
            l.pixels = rawImage(in, fresh.size);
            if (flags & 4) {
                l.mask = QImage(fresh.size, QImage::Format_Grayscale8);
                for (int y = 0; y < int(h); y++)
                    if (in.readRawData(reinterpret_cast<char *>(l.mask.scanLine(y)), int(w)) != int(w))
                        throw std::runtime_error("Truncated project mask");
            }
            fresh.layers.append(l);
        }
        if (in.status() != QDataStream::Ok || !file.atEnd())
            throw std::runtime_error("Truncated or trailing project data");
        state = std::move(fresh);
        path = source = filename;
        dirty = false;
        m_undo.clear();
        m_redo.clear();
        return true;
    } catch (const std::exception &e) {
        error = QString::fromUtf8(e.what());
        return false;
    }
}
bool Document::saveProject(const QString &filename, QString &error) {
    try {
        validate(state.size, state.layers.size());
        QSaveFile file(filename);
        if (!file.open(QIODevice::WriteOnly))
            throw std::runtime_error("Cannot create project");
        QDataStream out(&file);
        out.setByteOrder(QDataStream::LittleEndian);
        out.setFloatingPointPrecision(QDataStream::SinglePrecision);
        out << quint32(0x31455943) << quint32(state.size.width()) << quint32(state.size.height())
            << quint32(state.layers.size()) << quint32(state.active);
        for (const auto &l : state.layers) {
            writeText(out, l.name);
            quint32 flags = (l.visible ? 1 : 0) | (l.object ? 2 : 0) | (!l.mask.isNull() ? 4 : 0) |
                            (l.maskEnabled ? 8 : 0);
            out << flags << l.opacity << qint32(l.blend) << quint32(l.object ? l.tool : Tool::Rect)
                << float(l.a.x()) << float(l.a.y()) << float(l.b.x()) << float(l.b.y())
                << quint32(l.color.rgb() & 0xffffff) << l.width << l.objectOpacity << quint32(l.filled);
            writeText(out, l.text);
            out << float(l.transform.m11()) << float(l.transform.m12()) << float(l.transform.m21())
                << float(l.transform.m22()) << float(l.transform.dx()) << float(l.transform.dy());
            Layer cache = l;
            cache.maskEnabled = false;
            writePixels(out, rendered(cache));
            if (!l.mask.isNull())
                for (int y = 0; y < state.size.height(); y++)
                    if (out.writeRawData(reinterpret_cast<const char *>(l.mask.constScanLine(y)),
                                         state.size.width()) != state.size.width())
                        throw std::runtime_error("Cannot write project mask");
        }
        if (out.status() != QDataStream::Ok || !file.commit())
            throw std::runtime_error("Cannot commit project atomically");
        path = filename;
        dirty = false;
        return true;
    } catch (const std::exception &e) {
        error = QString::fromUtf8(e.what());
        return false;
    }
}
QImage demoImage(QSize size) {
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&image);
    QLinearGradient sky(0, 0, 0, size.height());
    sky.setColorAt(0, QColor("#112d46"));
    sky.setColorAt(.6, QColor("#41b9b1"));
    sky.setColorAt(1, QColor("#e5c88d"));
    p.fillRect(image.rect(), sky);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#f3d9a7"));
    p.drawEllipse(QPointF(size.width() * .74, size.height() * .26), size.height() * .08, size.height() * .08);
    for (int band = 0; band < 4; band++) {
        QPainterPath mountain;
        mountain.moveTo(0, size.height());
        mountain.lineTo(0, size.height() * (.62 + band * .08));
        for (int i = 0; i <= 12; i++)
            mountain.lineTo(i * size.width() / 12.,
                            size.height() * (.42 + band * .11 + .08 * std::sin(i * 1.7 + band)));
        mountain.lineTo(size.width(), size.height());
        mountain.closeSubpath();
        p.setBrush(QColor(12 + band * 3, 70 - band * 11, 88 - band * 13));
        p.drawPath(mountain);
    }
    return image;
}
} // namespace cyimg
