#pragma once
#include "document.h"
#include <QDialog>
#include <QJsonArray>
class QLabel;
class QComboBox;
class QSlider;
class QListWidget;
class QSpinBox;
class QFormLayout;
class QScrollArea;
namespace cyimg {
class NewDocumentDialog : public QDialog {
public:
    explicit NewDocumentDialog(QWidget *parent = nullptr);
    QSize documentSize() const;
    QColor background() const;

private:
    QSpinBox *m_width;
    QSpinBox *m_height;
    QComboBox *m_background;
};
} // namespace cyimg
