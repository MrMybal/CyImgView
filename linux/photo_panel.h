#pragma once
#include <QtWidgets>
#include <functional>
namespace cyimg {
// Platform widgets render the same parameter definitions used by the Windows editor.
class PhotoPanel final : public QWidget {
public:
    PhotoPanel(int mode, const QImage &source, const QJsonArray &extensions, QWidget *parent);
    QImage result(QImage source) const;
    bool identity() const;
    void reset();
    void original(bool on);
    std::function<void()> changed;
    std::function<void()> cancelled;
    std::function<void()> applied;
    bool showOriginal = false;

private:
    int m_mode;
    QString m_native;
    QJsonArray m_fields;
    QVector<double> m_values;
    QVector<QWidget *> m_rows;
    QVector<QAbstractSpinBox *> m_inputs;
    QVBoxLayout *m_content;
    QWidget *m_body;
    bool m_updating = false;
    QWidget *section(const QString &title, bool open);
    void slider(QWidget *section, int index, const QString &name, double low, double high, double step);
    void refresh();
};
} // namespace cyimg
