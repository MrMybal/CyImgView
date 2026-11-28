#include "photo_panel.h"
#include "develop_schema.h"
#include "document.h"
#include "io.h"
#include "language.h"
#include <cmath>
namespace cyimg {
namespace {
QString trKey(const char *key) { return QString::fromWCharArray(translated(key, L"")); }
void heading(QWidget *parent, const QString &title) {
    auto label = new QLabel(title);
    label->setFixedHeight(26);
    label->setStyleSheet("color:#a8adb5;font-size:12px");
    qobject_cast<QVBoxLayout *>(parent->layout())->addWidget(label);
}
} // namespace
PhotoPanel::PhotoPanel(int mode, const QImage &source, const QJsonArray &extensions, QWidget *parent)
    : QWidget(parent), m_mode(mode) {
    setObjectName("photoParameters");
    setStyleSheet(
        "#photoParameters{background:#1c1d21;border-radius:8px} QScrollArea{border:0;background:transparent} "
        "QScrollArea>QWidget>QWidget{background:#1c1d21} "
        "QToolButton{border:0;background:transparent;text-align:left;padding:0;font-weight:600} "
        "QDoubleSpinBox{border:0;background:transparent;padding:0;font-size:12px} "
        "QSlider::handle:horizontal{width:8px;margin:-3px 0;border-radius:4px}");
    auto outer = new QVBoxLayout(this);
    outer->setContentsMargins(10, 8, 10, 8);
    outer->setSpacing(4);
    if (mode == 1) {
        QImage plot(280, 100, QImage::Format_ARGB32_Premultiplied);
        plot.fill(QColor("#151619"));
        QPainter p(&plot);
        auto sample = source.scaled(280, 100, Qt::KeepAspectRatio);
        int bins[3][256]{};
        int peak = 1;
        for (int y = 0; y < sample.height(); y++)
            for (int x = 0; x < sample.width(); x++) {
                auto c = sample.pixel(x, y);
                int values[] = {qRed(c), qGreen(c), qBlue(c)};
                for (int i = 0; i < 3; i++)
                    peak = std::max(peak, ++bins[i][values[i]]);
            }
        const QColor colors[] = {QColor(230, 75, 75, 150), QColor(75, 210, 115, 150),
                                 QColor(75, 135, 240, 150)};
        for (int c = 0; c < 3; c++) {
            p.setPen(colors[c]);
            for (int x = 0; x < 256; x++)
                p.drawLine(12 + x, 98, 12 + x, 98 - bins[c][x] * 92 / peak);
        }
        p.end();
        auto histogram = new QLabel;
        histogram->setPixmap(QPixmap::fromImage(plot));
        histogram->setFixedHeight(100);
        outer->addWidget(histogram);
    } else {
        auto title = new QLabel(L("Black & white", "Noir & blanc"));
        title->setFixedHeight(26);
        title->setStyleSheet("font-size:15px;font-weight:600");
        outer->addWidget(title);
    }
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll, 1);
    m_body = new QWidget;
    m_content = new QVBoxLayout(m_body);
    m_content->setContentsMargins(0, 0, 0, 0);
    m_content->setSpacing(0);
    scroll->setWidget(m_body);
    if (mode == 2) {
        for (auto ext : extensions) {
            auto e = ext.toObject();
            if (e["id"].toString().endsWith(":mode:bw")) {
                m_native = e["id"].toString();
                m_fields = e["params"].toArray();
                break;
            }
        }
        for (auto f : m_fields)
            m_values << f.toObject()["default"].toDouble();
        m_rows.resize(m_values.size());
        m_inputs.resize(m_values.size());
        QWidget *group = nullptr;
        for (int i = 0; i < m_fields.size(); i++) {
            auto f = m_fields[i].toObject();
            int type = f["type"].toInt();
            if (type == 10) {
                group = section(f["name"].toString(), f["default"].toDouble() != 0);
                continue;
            }
            if (!group)
                group = section(L("Adjustments", "Réglages"), true);
            auto layout = qobject_cast<QVBoxLayout *>(group->layout());
            if (type == 11) {
                auto row = new QWidget;
                auto grid = new QGridLayout(row);
                grid->setContentsMargins(0, 2, 0, 2);
                grid->setSpacing(4);
                int first = i, n = 0;
                while (i < m_fields.size() && m_fields[i].toObject()["type"].toInt() == 11) {
                    auto input = new QPushButton(m_fields[i].toObject()["name"].toString());
                    input->setFixedHeight(30);
                    input->setObjectName(QString("modePreset%1").arg(i));
                    grid->addWidget(input, n / 2, n % 2);
                    int control = i;
                    connect(input, &QPushButton::clicked, this, [this, control] {
                        QString error;
                        auto values = nativeModeButton(m_native, control, m_values, error);
                        if (values.size() == m_values.size()) {
                            m_values = values;
                            refresh();
                            if (changed)
                                changed();
                        }
                    });
                    i++;
                    n++;
                }
                i--;
                layout->addWidget(row);
                Q_UNUSED(first);
                continue;
            }
            if (type == 2) {
                auto row = new QWidget;
                auto line = new QHBoxLayout(row);
                line->setContentsMargins(0, 1, 0, 1);
                line->setSpacing(4);
                line->addWidget(new QLabel(f["name"].toString()));
                auto combo = new QComboBox;
                combo->addItems(f["choices"].toString().split('|'));
                combo->setCurrentIndex(m_values[i]);
                line->addWidget(combo, 1);
                m_rows[i] = row;
                layout->addWidget(row);
                connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this, i](int value) {
                    m_values[i] = value;
                    refresh();
                    if (changed)
                        changed();
                });
                continue;
            }
            if (type == 0)
                slider(group, i, f["name"].toString(), f["min"].toDouble(), f["max"].toDouble(),
                       f["step"].toDouble());
        }
        if (m_native.isEmpty())
            m_content->addWidget(new QLabel(
                L("The Black & white plugin is unavailable.", "Le plugin Noir & blanc est indisponible.")));
    } else {
        for (auto &d : dev::definitions)
            m_values << d.def;
        m_rows.resize(m_values.size());
        m_inputs.resize(m_values.size());
        auto basic = section(trKey("develop.sec.basic"), true);
        heading(basic, trKey("develop.sub.wb"));
        auto add = [&](QWidget *group, int id) {
            auto &d = dev::definitions[id];
            slider(group, id, trKey(d.label), d.min, d.max, d.step);
        };
        add(basic, dev::kTemp);
        add(basic, dev::kTint);
        heading(basic, trKey("develop.sub.tone"));
        for (int i = dev::kExposure; i <= dev::kBlacks; i++)
            add(basic, i);
        heading(basic, trKey("develop.sub.presence"));
        for (int i = dev::kTexture; i <= dev::kSaturation; i++)
            add(basic, i);
        // Keep unported advanced controls explicit rather than exposing inert sliders.
        const char *keys[] = {"develop.sec.curve",  "develop.sec.hsl",     "develop.sec.grading",
                              "develop.sec.detail", "develop.sec.effects", "develop.sec.geometry"};
        for (auto key : keys) {
            auto group = section(trKey(key), false);
            auto note =
                new QLabel(L("This advanced panel is not yet available in the native Linux preview.",
                             "Ce panneau avancé n’est pas encore disponible dans l’aperçu Linux natif."));
            note->setWordWrap(true);
            qobject_cast<QVBoxLayout *>(group->layout())->addWidget(note);
        }
    }
    m_content->addStretch();
    auto resetButton = new QPushButton(L("Reset", "Réinitialiser"));
    resetButton->setFixedHeight(28);
    outer->addWidget(resetButton);
    connect(resetButton, &QPushButton::clicked, this, [this] { reset(); });
    refresh();
}
QWidget *PhotoPanel::section(const QString &title, bool open) {
    auto button = new QToolButton;
    button->setText(title);
    button->setCheckable(true);
    button->setChecked(open);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    button->setFixedHeight(32);
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_content->addWidget(button);
    auto body = new QWidget;
    auto layout = new QVBoxLayout(body);
    layout->setContentsMargins(2, 0, 2, 5);
    layout->setSpacing(0);
    m_content->addWidget(body);
    body->setVisible(open);
    connect(button, &QToolButton::toggled, this, [=](bool on) {
        body->setVisible(on);
        button->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
    });
    return body;
}
void PhotoPanel::slider(QWidget *group, int index, const QString &name, double low, double high,
                        double step) {
    auto row = new QWidget;
    row->setFixedHeight(26);
    auto line = new QHBoxLayout(row);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(4);
    auto title = new QLabel(name);
    title->setFixedWidth(106);
    title->setToolTip(name);
    line->addWidget(title);
    auto slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, 1000);
    slider->setValue(qRound((m_values[index] - low) / (high - low) * 1000));
    line->addWidget(slider, 1);
    auto input = new QDoubleSpinBox;
    input->setButtonSymbols(QAbstractSpinBox::NoButtons);
    input->setDecimals(step < 1 ? 2 : 0);
    input->setRange(low, high);
    input->setSingleStep(step);
    input->setValue(m_values[index]);
    input->setFixedWidth(44);
    input->setAlignment(Qt::AlignRight);
    input->setAccessibleName(name);
    input->setObjectName(QString("photoParam%1").arg(index));
    line->addWidget(input);
    m_inputs[index] = input;
    m_rows[index] = row;
    connect(slider, &QSlider::valueChanged, this, [=, this](int value) {
        if (!m_updating)
            input->setValue(low + (high - low) * value / 1000.);
    });
    connect(input, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [=, this](double value) {
        if (m_updating)
            return;
        m_values[index] = value;
        {
            QSignalBlocker blocker(slider);
            slider->setValue(qRound((value - low) / (high - low) * 1000));
        }
        refresh();
        if (changed)
            changed();
    });
    qobject_cast<QVBoxLayout *>(group->layout())->addWidget(row);
}
void PhotoPanel::refresh() {
    m_updating = true;
    for (int i = 0; i < m_rows.size(); i++) {
        if (auto input = qobject_cast<QDoubleSpinBox *>(m_inputs.value(i)))
            input->setValue(m_values[i]);
        if (m_rows[i]) {
            double low = m_mode == 2 ? m_fields[i].toObject()["min"].toDouble() : dev::definitions[i].min;
            double high = m_mode == 2 ? m_fields[i].toObject()["max"].toDouble() : dev::definitions[i].max;
            if (auto slider = m_rows[i]->findChild<QSlider *>()) {
                QSignalBlocker guard(slider);
                slider->setValue(qRound((m_values[i] - low) / std::max(.001, high - low) * 1000));
            }
            if (auto combo = m_rows[i]->findChild<QComboBox *>()) {
                QSignalBlocker guard(combo);
                combo->setCurrentIndex(int(m_values[i]));
            }
        }
        if (m_mode == 2 && m_rows[i]) {
            auto f = m_fields[i].toObject();
            int dep = f["visible_if"].toInt();
            m_rows[i]->setVisible(!dep || m_values.value(dep - 1) == f["visible_value"].toDouble());
        }
    }
    m_updating = false;
}
void PhotoPanel::reset() {
    for (int i = 0; i < m_values.size(); i++)
        m_values[i] = m_mode == 2 ? m_fields[i].toObject()["default"].toDouble() : dev::definitions[i].def;
    refresh();
    if (changed)
        changed();
}
void PhotoPanel::original(bool on) {
    showOriginal = on;
    if (changed)
        changed();
}
bool PhotoPanel::identity() const {
    if (m_mode != 1)
        return false;
    for (int i = 0; i < m_values.size(); i++)
        if (m_values[i] != dev::definitions[i].def)
            return false;
    return true;
}
QImage PhotoPanel::result(QImage source) const {
    if (identity())
        return source;
    if (m_mode == 2) {
        QString error;
        auto output = nativeEffect(source, m_native, m_values, error, 10000);
        return output.isNull() ? QImage() : output;
    }
    using namespace dev;
    // CPU fallback for the existing Base controls; spatial detail uses the same bands as the Windows shader.
    auto values = m_values;
    auto blurred = [&](double radius) {
        return Document::configuredEffect(source, "blur", {radius}).convertToFormat(QImage::Format_ARGB32);
    };
    QImage fine, medium, large;
    if (values[kTexture] != 0)
        fine = blurred(2);
    if (values[kClarity] != 0)
        medium = blurred(std::max(2., source.width() / 150.));
    if (values[kDehaze] != 0 || values[kHighlights] != 0 || values[kShadows] != 0)
        large = blurred(std::max(3., source.width() / 30.));
    auto image = source.convertToFormat(QImage::Format_ARGB32);
    auto clamp = [](double x) { return std::clamp(x, 0., 1.); };
    auto dec = [](double x) { return x <= .04045 ? x / 12.92 : std::pow((x + .055) / 1.055, 2.4); };
    auto enc = [](double x) {
        return x <= .0031308 ? x * 12.92 : 1.055 * std::pow(std::max(0., x), 1 / 2.4) - .055;
    };
    double gain[3] = {std::exp2(.8 * values[kTemp] / 100.), std::exp2(-.45 * values[kTint] / 100.),
                      std::exp2(-.8 * values[kTemp] / 100.)};
    double norm = .2126 * gain[0] + .7152 * gain[1] + .0722 * gain[2];
    for (double &g : gain)
        g = g / norm * std::exp2(values[kExposure]);
    for (int y = 0; y < image.height(); y++) {
        auto row = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); x++) {
            auto pixel = row[x];
            double c[] = {qRed(pixel) / 255., qGreen(pixel) / 255., qBlue(pixel) / 255.};
            double l = .2126 * c[0] + .7152 * c[1] + .0722 * c[2];
            double dl = 0;
            if (!fine.isNull()) {
                double dt = l - qGray(fine.pixel(x, y)) / 255.;
                dl += values[kTexture] / 100. * dt / (1 + std::abs(dt) * 6);
            }
            if (!medium.isNull()) {
                double dt = l - qGray(medium.pixel(x, y)) / 255.;
                dl += values[kClarity] / 100. * dt / (1 + std::abs(dt) * 5) *
                      clamp(1 - (2 * l - 1) * (2 * l - 1));
            }
            double ambient = !large.isNull() ? qGray(large.pixel(x, y)) / 255. : l;
            double pm = .5 * (l + ambient), shadow = std::pow(clamp(1 - pm / .55), 2),
                   highlight = std::pow(clamp((pm - .3) / .7), 1.5);
            for (int i = 0; i < 3; i++) {
                double linear = dec(clamp(c[i] + dl));
                double haze = values[kDehaze] / 100.;
                if (haze > 0) {
                    double transmission = std::max(.15, 1 - .9 * haze * std::min(linear, dec(ambient)));
                    linear = std::max(0., 1 - (1 - linear) / transmission) * (1 + .25 * haze);
                }
                if (haze < 0) {
                    double t = 1 + .7 * haze;
                    linear = linear * t + (1 - t) * .8;
                }
                c[i] = enc(linear * gain[i] *
                           std::exp2(values[kShadows] / 100. * 1.6 * shadow +
                                     values[kHighlights] / 100. * 1.5 * highlight));
                double tone = clamp(c[i]);
                double contrast = values[kContrast] / 100.;
                tone = contrast >= 0 ? tone + (tone * tone * (3 - 2 * tone) - tone) * contrast
                                     : .5 + (tone - .5) * (1 + contrast);
                tone += values[kWhites] / 100. * tone * tone * .35 +
                        values[kBlacks] / 100. * (1 - tone) * (1 - tone) * .25;
                c[i] = clamp(tone);
            }
            double max = *std::max_element(c, c + 3), min = *std::min_element(c, c + 3),
                   sat = max ? 1 - min / max : 0;
            double lum = .2126 * c[0] + .7152 * c[1] + .0722 * c[2];
            double factor = (1 + values[kSaturation] / 100.) * (1 + values[kVibrance] / 100. * (1 - sat));
            row[x] = qRgba(qRound(clamp(lum + (c[0] - lum) * factor) * 255),
                           qRound(clamp(lum + (c[1] - lum) * factor) * 255),
                           qRound(clamp(lum + (c[2] - lum) * factor) * 255), qAlpha(pixel));
        }
    }
    return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}
} // namespace cyimg
