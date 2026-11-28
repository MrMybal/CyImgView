#pragma once
#include "document.h"
#include <QMainWindow>
class QListWidget;
class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
class QLabel;
class QAction;
class QSettings;
class QToolBar;
class QCloseEvent;
class QTimer;
namespace cyimg {
class Canvas;
class Workspace;
class Updater;
class Window : public QMainWindow {
    Q_OBJECT
    friend class Workspace;

public:
    Window(QSettings *settings, Updater *updater, QWidget *parent = nullptr);
    void workspaceCommand(const QString &command);
    void setWorkspaceMode(int mode, bool apply = true);
    bool editing() const { return m_editing; }
    Workspace *workspace() const { return m_workspace; }
    Document document;
    Canvas *canvas;
    bool openFile(const QString &path, bool prompt = true);
    void example();
    void refresh();
    void qaCapture(const QString &directory);

protected:
    void closeEvent(QCloseEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;

private:
    Workspace *m_workspace = nullptr;
    bool m_editing = false;
    QSettings *m_settings;
    Updater *m_updater;
    QListWidget *m_strip;
    QComboBox *m_blend, *m_channel;
    QLabel *m_info, *m_zoom;
    QAction *m_auto, *m_update;
    bool m_loading = false, m_refreshing = false;
    QString m_folder, m_format;
    QStringList m_files;
    QVector<QImage> m_frames;
    QVector<int> m_delays;
    int m_frame = 0, m_mode = 0;
    QTimer *m_animation;
    void buildMenus();
    void buildLayers();
    void buildTools();
    void newDocument();
    void chooseOpen();
    bool saveProject(bool choose = false);
    bool saveAs(bool exportImage = false);
    bool mayDiscard();
    void rebuildStrip();
    void navigate(int delta);
    void layerMenu(QPoint point);
    void resizeDocument();
    void textObject(QPointF position);
    void effects();
    void adjustments(bool mono);
    void metadata();
    void help(const QString &page);
    void preferences();
    void change(const std::function<void()> &action, bool fit = false);
};
} // namespace cyimg
