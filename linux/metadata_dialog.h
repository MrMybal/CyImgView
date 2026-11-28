#pragma once
#include <QDialog>
#include <QJsonArray>
#include <QJsonObject>
class QTableWidget;
class QLineEdit;
class QPlainTextEdit;
class QComboBox;
class QLabel;
class QPushButton;
namespace cyimg {
class MetadataDialog : public QDialog {
    Q_OBJECT
public:
    explicit MetadataDialog(const QString &filename, QWidget *parent = nullptr);

protected:
    void reject() override;

private:
    QString m_path;
    QByteArray m_hash;
    QJsonObject m_data, m_current;
    QJsonArray m_pending;
    QTableWidget *m_table;
    QLineEdit *m_search;
    QComboBox *m_group;
    QPlainTextEdit *m_value;
    QLabel *m_detail;
    QPushButton *m_apply;
    bool m_busy = false;
    void rememberDraft();
    void reload();
    void rebuild();
    void selected();
    void stage(int operation);
    void add();
    void save(bool copy);
    void exportJson();
};
} // namespace cyimg
