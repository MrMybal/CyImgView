#include "dialogs.h"
#include "language.h"
#include "presentation.h"
#include <QtWidgets>
namespace cyimg {
namespace {
QString docLabel(const char *key) { return QString::fromWCharArray(translated(key, L"")); }
class PresetButton final : public QAbstractButton {
public:
    presentation::Template preset{};
    using QAbstractButton::QAbstractButton;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        bool active = isChecked();
        p.setBrush(QColor(active ? "#263d53" : "#25282e"));
        p.setPen(QPen(QColor(active ? "#4da1eb" : "#25282e"), 1));
        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 5, 5);
        QSizeF shape = QSizeF(preset.w, preset.h).scaled(33, 28, Qt::KeepAspectRatio);
        p.setBrush(QColor(active ? "#315776" : "#343941"));
        p.setPen(QColor(active ? "#4aa8ff" : "#9ca6b4"));
        p.drawRect(QRectF(QPointF(12, 12), shape));
        QFont f = font();
        f.setPixelSize(13);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor("#eef1f6"));
        p.drawText(rect().adjusted(12, height() - 50, -12, -24), Qt::AlignLeft | Qt::AlignVCenter,
                   docLabel(preset.key));
        f.setBold(false);
        f.setPixelSize(12);
        p.setFont(f);
        p.setPen(QColor("#9ca6b4"));
        p.drawText(rect().adjusted(12, height() - 28, -12, -5), Qt::AlignLeft | Qt::AlignVCenter,
                   QString("%1 × %2 px").arg(preset.w).arg(preset.h));
        if (active) {
            p.setPen(QColor("#4aa8ff"));
            p.drawText(rect().adjusted(width() - 28, 10, -10, -height() + 32), Qt::AlignCenter, "✓");
        }
        if (hasFocus()) {
            p.setPen(QPen(QColor("#ccd4df"), 1, Qt::DotLine));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(rect().adjusted(4, 4, -4, -4), 3, 3);
        }
    }
};
class PaperPreview final : public QWidget {
public:
    QSize canvas{1920, 1080};
    int background = 0;
    using QWidget::QWidget;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#1e2025"));
        if (canvas.isEmpty())
            return;
        QSize size = canvas.scaled(width() - 48, height() - 12, Qt::KeepAspectRatio);
        QRect paper(QPoint((width() - size.width()) / 2, (height() - size.height()) / 2), size);
        p.fillRect(paper.translated(3, 3), QColor("#101114"));
        p.fillRect(paper, background == 2 ? QColor("#0c0c0e") : QColor("#fafafa"));
        if (background == 0) {
            p.save();
            p.setClipRect(paper);
            for (int y = 0; y < paper.height(); y += 8)
                for (int x = 0; x < paper.width(); x += 8)
                    if ((x / 8 + y / 8) % 2)
                        p.fillRect(QRect(paper.topLeft() + QPoint(x, y), QSize(8, 8)), QColor("#c5cad2"));
            p.restore();
        }
    }
};
} // namespace
NewDocumentDialog::NewDocumentDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle(docLabel("newdoc.title"));
    setObjectName("newDocument");
    resize(977, 709);
    setStyleSheet("#newDocument{background:#18191d} QLabel{color:#9ca6b4} "
                  "QPushButton{background:#25282e;border:0;border-radius:5px;padding:8px} "
                  "QPushButton:checked{background:#263d53;border:1px solid #4da1eb} "
                  "QSpinBox{background:#25282e;border:0;border-radius:5px;padding:12px} "
                  "QPushButton#primary{background:#4da1eb;color:#eef1f6}");
    auto outer = new QVBoxLayout(this);
    outer->setContentsMargins(32, 24, 32, 24);
    outer->setSpacing(14);
    auto heading = new QLabel(docLabel("newdoc.title"));
    heading->setStyleSheet("color:#eef1f6;font-size:28px;font-weight:600");
    outer->addWidget(heading);
    outer->addWidget(new QLabel(docLabel("newdoc.subtitle")));
    auto middle = new QHBoxLayout;
    middle->setSpacing(34);
    auto left = new QVBoxLayout;
    left->setSpacing(20);
    auto categories = new QHBoxLayout;
    categories->setSpacing(10);
    auto categoryGroup = new QButtonGroup(this);
    const char *keys[] = {"newdoc.screen", "newdoc.photo", "newdoc.print"};
    for (int i = 0; i < 3; i++) {
        auto button = new QPushButton(docLabel(keys[i]));
        button->setObjectName(QString("category%1").arg(i));
        button->setCheckable(true);
        button->setAutoDefault(false);
        button->setMinimumHeight(46);
        categoryGroup->addButton(button, i);
        categories->addWidget(button);
    }
    categoryGroup->button(0)->setChecked(true);
    left->addLayout(categories);
    auto grid = new QGridLayout;
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(15);
    auto cardGroup = new QButtonGroup(this);
    QVector<PresetButton *> cards;
    for (int i = 0; i < 6; i++) {
        auto card = new PresetButton;
        card->setObjectName(QString("template%1").arg(i));
        card->setCheckable(true);
        card->setFocusPolicy(Qt::StrongFocus);
        card->setMinimumSize(220, 112);
        card->preset = presentation::templates[0][i];
        cardGroup->addButton(card, i);
        cards << card;
        grid->addWidget(card, i / 2, i % 2);
    }
    left->addLayout(grid, 1);
    left->addStretch();
    middle->addLayout(left, 3);
    auto detail = new QFrame;
    detail->setStyleSheet("QFrame{background:#1e2025}");
    detail->setMinimumWidth(330);
    auto details = new QVBoxLayout(detail);
    details->setContentsMargins(24, 32, 24, 24);
    details->setSpacing(18);
    auto strong = new QLabel(docLabel("newdoc.details"));
    strong->setStyleSheet("font-weight:600;color:#eef1f6");
    details->addWidget(strong);
    details->addSpacing(4);
    auto dims = new QGridLayout;
    dims->setHorizontalSpacing(4);
    dims->addWidget(new QLabel(docLabel("newdoc.width")), 0, 0);
    dims->addWidget(new QLabel(docLabel("newdoc.height")), 0, 2);
    m_width = new QSpinBox;
    m_height = new QSpinBox;
    m_width->setObjectName("documentWidth");
    m_height->setObjectName("documentHeight");
    for (auto s : {m_width, m_height}) {
        s->setRange(0, 16384);
        s->setButtonSymbols(QAbstractSpinBox::NoButtons);
        s->setMinimumHeight(50);
    }
    m_width->setValue(1920);
    m_height->setValue(1080);
    dims->addWidget(m_width, 1, 0);
    dims->addWidget(m_height, 1, 2);
    auto swap = new QPushButton("⇄");
    swap->setFixedWidth(36);
    dims->addWidget(swap, 1, 1);
    details->addLayout(dims);
    details->addWidget(new QLabel(docLabel("newdoc.background")));
    auto backgrounds = new QHBoxLayout;
    auto bgGroup = new QButtonGroup(this);
    m_background = new QComboBox(this);
    m_background->hide();
    m_background->addItems({"Transparent", "White", "Black"});
    const char *bgKeys[] = {"newdoc.transparent", "newdoc.white", "newdoc.black"};
    for (int i = 0; i < 3; i++) {
        auto button = new QPushButton(docLabel(bgKeys[i]));
        button->setCheckable(true);
        button->setAutoDefault(false);
        button->setMinimumHeight(44);
        bgGroup->addButton(button, i);
        backgrounds->addWidget(button);
    }
    bgGroup->button(0)->setChecked(true);
    details->addLayout(backgrounds);
    details->addSpacing(14);
    auto preview = new PaperPreview;
    preview->setMinimumHeight(116);
    details->addWidget(preview);
    auto summary = new QLabel("1920 × 1080 px");
    summary->setAlignment(Qt::AlignCenter);
    details->addWidget(summary);
    details->addStretch();
    middle->addWidget(detail, 2);
    outer->addLayout(middle, 1);
    auto error = new QLabel;
    error->setStyleSheet("color:#ff9f8f");
    outer->addWidget(error);
    auto divider = new QFrame;
    divider->setFixedHeight(1);
    divider->setStyleSheet("background:#30333a");
    outer->addWidget(divider);
    auto footer = new QHBoxLayout;
    footer->addStretch();
    auto cancel = new QPushButton(L("Cancel", "Annuler"));
    cancel->setMinimumSize(148, 50);
    auto create = new QPushButton(docLabel("newdoc.create"));
    create->setObjectName("primary");
    create->setMinimumSize(154, 50);
    create->setDefault(true);
    footer->addWidget(cancel);
    footer->addWidget(create);
    outer->addLayout(footer);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(create, &QPushButton::clicked, this, &QDialog::accept);
    auto refresh = [=, this] {
        QSize size(m_width->value(), m_height->value());
        bool valid =
            size.width() > 0 && size.height() > 0 && quint64(size.width()) * size.height() <= 64000000;
        create->setEnabled(valid);
        error->setText(valid ? QString()
                             : L("The canvas exceeds the document size limit.",
                                 "Le document dépasse la taille autorisée."));
        preview->canvas = valid ? size : QSize();
        preview->background = m_background->currentIndex();
        preview->update();
        summary->setText(QString("%1 × %2 px").arg(size.width()).arg(size.height()));
        for (auto card : cards) {
            card->setChecked(card->preset.w == unsigned(size.width()) &&
                             card->preset.h == unsigned(size.height()));
            card->update();
        }
    };
    connect(m_width, qOverload<int>(&QSpinBox::valueChanged), this, refresh);
    connect(m_height, qOverload<int>(&QSpinBox::valueChanged), this, refresh);
    connect(m_background, qOverload<int>(&QComboBox::currentIndexChanged), this, refresh);
    connect(cardGroup, &QButtonGroup::idClicked, this, [=, this](int i) {
        m_width->setValue(cards[i]->preset.w);
        m_height->setValue(cards[i]->preset.h);
        refresh();
    });
    connect(categoryGroup, &QButtonGroup::idClicked, this, [=, this](int category) {
        for (int i = 0; i < 6; i++) {
            cards[i]->preset = presentation::templates[category][i];
            cards[i]->update();
        }
        m_width->setValue(cards[0]->preset.w);
        m_height->setValue(cards[0]->preset.h);
        refresh();
    });
    connect(bgGroup, &QButtonGroup::idClicked, this, [this](int i) { m_background->setCurrentIndex(i); });
    connect(swap, &QPushButton::clicked, this, [this] {
        int w = m_width->value();
        m_width->setValue(m_height->value());
        m_height->setValue(w);
    });
    refresh();
}
QSize NewDocumentDialog::documentSize() const { return {m_width->value(), m_height->value()}; }
QColor NewDocumentDialog::background() const {
    return m_background->currentIndex() == 0   ? QColor(Qt::transparent)
           : m_background->currentIndex() == 1 ? QColor(Qt::white)
                                               : QColor("#0c0c0e");
}
} // namespace cyimg
