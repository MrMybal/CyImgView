#include "window.h"
#include "canvas.h"
#include "dialogs.h"
#include "io.h"
#include "language.h"
#include "metadata_dialog.h"
#include "presentation.h"
#include "updater.h"
#include "version.h"
#include "workspace.h"
#include <QtConcurrent>
#include <QtWidgets>
namespace cyimg {
namespace {
QString appStyle() {
    return "QWidget{font-family:Selawik;font-size:13px;color:#ffffff} "
           "QMainWindow,QDialog{background:#111214} "
           "QMenu{background:#1c1d21;border:1px solid #3c3d41;padding:4px} "
           "QMenu::item:selected{background:#263d53} "
           "QPushButton,QToolButton{background:#292a2e;border:1px solid "
           "#424348;border-radius:5px;padding:5px 8px} "
           "QPushButton:hover,QToolButton:hover{background:#34383e} "
           "QPushButton:checked{background:#263d53;border-color:#4aa8ff} "
           "QPushButton#primary,QPushButton:default{background:#4295db;border:0;color:#0b1a2a} "
           "QLineEdit,QSpinBox,QDoubleSpinBox,QComboBox,QPlainTextEdit{background:#24262c;border:1px solid "
           "#3c3d41;border-radius:4px;padding:4px;selection-background-color:#315b85} "
           "QListWidget,QTableWidget{background:#1c1d21;alternate-background-color:#25262a;border:0;outline:"
           "0} QListWidget::item:selected{background:#263d53} "
           "QHeaderView::section{background:#292a2e;border:0;padding:6px} "
           "QSlider::groove:horizontal{background:#46484e;height:3px;border-radius:1px} "
           "QSlider::sub-page:horizontal{background:#4aa8ff} "
           "QSlider::handle:horizontal{background:#4aa8ff;width:12px;margin:-5px 0;border-radius:6px} "
           "QCheckBox{spacing:6px} QLabel:disabled,QPushButton:disabled{color:#686d74} "
           "QScrollBar:vertical{background:#1c1d21;width:8px} "
           "QScrollBar::handle:vertical{background:#4a4c52;min-height:24px;border-radius:3px}";
}
QIcon glyph(const QString &text) {
    QPixmap image(28, 28);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#dce7e9"), 1.8));
    if (text == QString::fromUtf8("✋")) {
        QPolygonF hand;
        hand << QPointF(9, 24) << QPointF(4, 17) << QPointF(7, 15) << QPointF(11, 18) << QPointF(11, 5)
             << QPointF(14, 5) << QPointF(14, 15) << QPointF(14, 3) << QPointF(17, 3) << QPointF(17, 15)
             << QPointF(17, 5) << QPointF(20, 5) << QPointF(20, 16) << QPointF(20, 9) << QPointF(23, 9)
             << QPointF(23, 20) << QPointF(20, 25);
        p.drawPolygon(hand);
        return QIcon(image);
    }
    if (text == QString::fromUtf8("⌗")) {
        p.drawLine(8, 3, 8, 21);
        p.drawLine(8, 21, 25, 21);
        p.drawLine(3, 8, 21, 8);
        p.drawLine(21, 8, 21, 25);
        return QIcon(image);
    }
    QFont f("Sans Serif");
    f.setPixelSize(text.size() > 1 ? 16 : 21);
    f.setBold(true);
    p.setFont(f);
    p.drawText(image.rect(), Qt::AlignCenter, text);
    return QIcon(image);
}
} // namespace
Window::Window(QSettings *settings, Updater *updater, QWidget *parent)
    : QMainWindow(parent), m_settings(settings), m_updater(updater) {
    static bool fonts = [] {
        QFontDatabase::addApplicationFont(":/fonts/selawk.ttf");
        QFontDatabase::addApplicationFont(":/fonts/selawksb.ttf");
        return true;
    }();
    Q_UNUSED(fonts);
    qApp->setFont(QFont("Selawik", 10));
    setWindowTitle("CyImgView");
    setWindowIcon(QIcon(":/logo.png"));
    setAcceptDrops(true);
    resize(1440, 900);
    setMinimumSize(900, 600);
    qApp->setStyle("Fusion");
    QPalette dark;
    dark.setColor(QPalette::Window, QColor("#111214"));
    dark.setColor(QPalette::WindowText, QColor("#ffffff"));
    dark.setColor(QPalette::Base, QColor("#1c1d21"));
    dark.setColor(QPalette::AlternateBase, QColor("#1d272e"));
    dark.setColor(QPalette::Text, QColor("#ffffff"));
    dark.setColor(QPalette::Button, QColor("#292a2e"));
    dark.setColor(QPalette::ButtonText, QColor("#ffffff"));
    dark.setColor(QPalette::Highlight, QColor("#263d53"));
    dark.setColor(QPalette::HighlightedText, Qt::white);
    qApp->setPalette(dark);
    qApp->setStyleSheet(appStyle());
    canvas = new Canvas(&document);
    setCentralWidget(canvas);
    m_animation = new QTimer(this);
    connect(m_animation, &QTimer::timeout, this, [this] {
        if (m_frames.size() < 2)
            return;
        m_frame = (m_frame + 1) % m_frames.size();
        canvas->preview = m_frames[m_frame];
        canvas->update();
        m_animation->start(std::max(20, m_delays.value(m_frame, 100)));
    });
    buildMenus();
    buildTools();
    buildLayers();
    m_strip = new QListWidget(this);
    m_strip->hide();
    m_strip->setIconSize({92, 66});
    m_info = new QLabel(L("Ready · Linux native preview", "Prêt · Aperçu Linux natif"));
    m_zoom = new QLabel("100 %");
    statusBar()->addWidget(m_info, 1);
    statusBar()->addPermanentWidget(m_zoom);
    connect(canvas, &Canvas::changed, this, [this] {
        m_animation->stop();
        m_frames.clear();
        refresh();
    });
    connect(canvas, &Canvas::zoomChanged, this,
            [this](double scale) { m_zoom->setText(QString::number(scale * 100, 'f', 0) + " %"); });
    connect(canvas, &Canvas::layerSelected, this, [this](int) { refresh(); });
    connect(canvas, &Canvas::colourPicked, this, [this](QColor c) {
        canvas->primary = c;
        statusBar()->showMessage(c.name(QColor::HexArgb), 2500);
    });
    connect(canvas, &Canvas::textRequested, this, [this](QPointF point) { textObject(point); });
    connect(canvas, &Canvas::message, this, [this](QString s) { statusBar()->showMessage(s, 6000); });
    if (m_updater) {
        connect(m_updater, &Updater::message, this, [this](QString text, bool error) {
            statusBar()->showMessage(text, 10000);
            if (error)
                QMessageBox::warning(this, "CyImgView / CyInstaller", text);
        });
        connect(m_updater, &Updater::available, this, [this](QString version) {
            m_update->setText(L("Update ", "Mise à jour ") + version);
            m_update->setVisible(true);
        });
        connect(m_updater, &Updater::automaticChanged, this, [this](bool enabled) {
            QSignalBlocker block(m_auto);
            m_auto->setChecked(enabled);
        });
        connect(m_updater, &Updater::setupRequested, this, [this] {
            QMessageBox dialog(
                QMessageBox::Information, "CyInstaller",
                m_updater->installation().development
                    ? L("Updates are disabled in development builds. Test the signed distribution installed "
                        "through CyInstaller.",
                        "Les mises à jour sont désactivées en développement. Testez la distribution signée "
                        "installée par CyInstaller.")
                    : L("This copy needs the official Linux CyInstaller setup. Install into a new empty "
                        "directory and keep your configuration. A missing engine requires repair; no legacy "
                        "updater is used.",
                        "Cette copie nécessite le setup CyInstaller Linux officiel. Installez dans un "
                        "nouveau dossier vide et conservez la configuration. Un moteur manquant nécessite "
                        "une réparation ; aucun ancien updater n’est utilisé."),
                QMessageBox::Close, this);
            auto *guide = dialog.addButton(L("Migration guide", "Guide de migration"), QMessageBox::HelpRole);
            dialog.exec();
            if (dialog.clickedButton() == guide)
                help("updates");
        });
    }
    if (m_settings->contains("window/geometry"))
        restoreGeometry(m_settings->value("window/geometry").toByteArray());
    takeCentralWidget();
    m_workspace = new Workspace(this);
    setCentralWidget(m_workspace);
    menuBar()->hide();
    statusBar()->hide();
    refresh();
}
void Window::buildMenus() {
    auto *file = menuBar()->addMenu(L("&File", "&Fichier"));
    auto action = [&](QMenu *menu, QString text, QKeySequence shortcut, auto callback) {
        auto *a = menu->addAction(text);
        addAction(a);
        if (!shortcut.isEmpty())
            a->setShortcut(shortcut);
        connect(a, &QAction::triggered, this, callback);
        return a;
    };
    action(file, L("New document…", "Nouveau document…"), QKeySequence::New, [this] { newDocument(); });
    action(file, L("Open image or project…", "Ouvrir une image ou un projet…"), QKeySequence::Open,
           [this] { chooseOpen(); });
    file->addSeparator();
    action(file, L("Save project", "Enregistrer le projet"), QKeySequence::Save, [this] { saveProject(); });
    action(file, L("Save project as…", "Enregistrer le projet sous…"), QKeySequence::SaveAs,
           [this] { saveProject(true); });
    action(file, L("Export image…", "Exporter l’image…"), QKeySequence("Ctrl+E"), [this] { saveAs(true); });
    file->addSeparator();
    action(file, L("Metadata…", "Métadonnées…"), QKeySequence("Ctrl+I"), [this] { metadata(); });
    file->addSeparator();
    action(file, L("Quit", "Quitter"), QKeySequence::Quit, [this] { close(); });
    auto *edit = menuBar()->addMenu(L("&Edit", "&Édition"));
    action(edit, L("Undo", "Annuler"), QKeySequence::Undo, [this] { change([this] { document.undo(); }); });
    action(edit, L("Redo", "Rétablir"), QKeySequence::Redo, [this] { change([this] { document.redo(); }); });
    action(edit, L("Select all", "Tout sélectionner"), QKeySequence::SelectAll, [this] {
        canvas->selection = QRect(QPoint(), document.state.size);
        canvas->update();
    });
    action(edit, L("Deselect", "Désélectionner"), QKeySequence("Ctrl+D"), [this] {
        canvas->selection = {};
        canvas->update();
    });
    edit->addSeparator();
    action(edit, L("Copy flattened image", "Copier l’image fusionnée"), QKeySequence::Copy, [this] {
        if (!document.empty())
            QApplication::clipboard()->setImage(document.composite());
    });
    action(edit, L("Paste as layer", "Coller comme calque"), QKeySequence::Paste, [this] {
        auto image = QApplication::clipboard()->image();
        if (image.isNull())
            return;
        if (document.empty())
            document.fromImage(image);
        else {
            document.addLayer(L("Pasted image", "Image collée"));
            QPainter p(&document.state.layers[document.state.active].pixels);
            p.drawImage(0, 0, image);
        }
        refresh();
    });
    auto *image = menuBar()->addMenu(L("&Image", "&Image"));
    action(image, L("Resize…", "Redimensionner…"), {}, [this] { resizeDocument(); });
    action(image, L("Crop to selection", "Recadrer sur la sélection"), {}, [this] {
        if (!canvas->selection.isEmpty())
            change(
                [this] {
                    document.crop(canvas->selection);
                    canvas->selection = {};
                },
                true);
    });
    action(image, L("Rotate left", "Tourner à gauche"), {},
           [this] { change([this] { document.transformImage(false, false, -90); }, true); });
    action(image, L("Rotate right", "Tourner à droite"), {},
           [this] { change([this] { document.transformImage(false, false, 90); }, true); });
    action(image, L("Flip horizontally", "Retourner horizontalement"), {},
           [this] { change([this] { document.transformImage(true, false); }); });
    action(image, L("Flip vertically", "Retourner verticalement"), {},
           [this] { change([this] { document.transformImage(false, true); }); });
    image->addSeparator();
    action(image, L("Develop…", "Développement…"), {}, [this] { adjustments(false); });
    action(image, L("Black & white…", "Noir et blanc…"), {}, [this] { adjustments(true); });
    action(image, L("Effects gallery…", "Galerie d’effets…"), {}, [this] { effects(); });
    auto *layer = menuBar()->addMenu(L("&Layers", "&Calques"));
    action(layer, L("New layer", "Nouveau calque"), QKeySequence("Ctrl+Shift+N"),
           [this] { change([this] { document.addLayer(L("Layer", "Calque")); }); });
    action(layer, L("Duplicate layer", "Dupliquer le calque"), QKeySequence("Ctrl+J"),
           [this] { change([this] { document.duplicateLayer(); }); });
    action(layer, L("Merge down", "Fusionner avec le calque inférieur"), QKeySequence("Ctrl+M"),
           [this] { change([this] { document.mergeDown(); }); });
    action(layer, L("Flatten image", "Aplatir l’image"), {}, [this] {
        change([this] {
            document.checkpoint();
            document.flatten();
        });
    });
    auto *view = menuBar()->addMenu(L("&View", "&Affichage"));
    action(view, L("Fit available area", "Ajuster à la zone disponible"), QKeySequence("0"),
           [this] { canvas->fit(); });
    action(view, "100 %", QKeySequence("1"), [this] { canvas->actualSize(); });
    action(view, L("Zoom in", "Agrandir"), QKeySequence::ZoomIn, [this] { canvas->zoom(1.25); });
    action(view, L("Zoom out", "Réduire"), QKeySequence::ZoomOut, [this] { canvas->zoom(.8); });
    action(view, L("Previous image", "Image précédente"), QKeySequence(Qt::Key_Left),
           [this] { navigate(-1); });
    action(view, L("Next image", "Image suivante"), QKeySequence(Qt::Key_Right), [this] { navigate(1); });
    action(view, L("Play / pause animation", "Lire / arrêter l’animation"), QKeySequence("Space"), [this] {
        if (m_animation->isActive()) {
            m_animation->stop();
            canvas->preview = {};
            canvas->update();
        } else if (m_frames.size() > 1)
            m_animation->start(m_delays.value(m_frame, 100));
    });
    action(view, L("Fullscreen", "Plein écran"), QKeySequence("F11"),
           [this] { isFullScreen() ? showNormal() : showFullScreen(); });
    auto *settings = menuBar()->addMenu(L("&Settings", "&Paramètres"));
    action(settings, L("Preferences…", "Préférences…"), {}, [this] { preferences(); });
    m_auto =
        action(settings, L("Check for updates automatically", "Rechercher automatiquement les mises à jour"),
               {}, [this] {
                   if (m_updater)
                       m_updater->setAutomatic(m_auto->isChecked());
               });
    m_auto->setCheckable(true);
    action(settings, L("Check for updates…", "Rechercher des mises à jour…"), QKeySequence("Ctrl+U"), [this] {
        if (m_updater)
            m_updater->check();
    });
    auto *helpMenu = menuBar()->addMenu(L("&Help", "&Aide"));
    action(helpMenu, L("Local illustrated manual", "Manuel illustré local"), QKeySequence::HelpContents,
           [this] {
               help(!m_editing ? "viewer" : m_mode == 1 ? "develop" : m_mode == 2 ? "black-white" : "edit");
           });
    action(helpMenu, L("Linux support and limits", "Support et limites Linux"), {},
           [this] { help("linux"); });
    action(helpMenu, L("Plugins folder", "Dossier des plugins"), {}, [] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QCoreApplication::applicationDirPath() + "/plugins"));
    });
    action(helpMenu, L("About CyImgView", "À propos de CyImgView"), {}, [this] {
        QMessageBox::about(
            this, "CyImgView",
            L("Native Linux viewer and editor · ", "Visionneuse et éditeur Linux natifs · ") +
                QStringLiteral(CYIMG_VERSION_STR) + "\nQt " + qVersion() + " · GPL-3.0\n" +
                L("Linux preview — see the platform guide for format and extension availability.",
                  "Aperçu Linux — consultez le guide de plateforme pour les formats et extensions "
                  "disponibles."));
    });
}
void Window::buildTools() {
    m_channel = new QComboBox(this);
    m_channel->hide();
    m_channel->addItems({"RGB", "R", "G", "B", "Alpha"});
    connect(m_channel, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int channel) {
        if (document.empty())
            return;
        if (channel == 0)
            canvas->preview = {};
        else {
            auto image = document.composite().convertToFormat(QImage::Format_ARGB32);
            for (int y = 0; y < image.height(); y++) {
                auto row = reinterpret_cast<QRgb *>(image.scanLine(y));
                for (int x = 0; x < image.width(); x++) {
                    auto c = row[x];
                    int value = channel == 1   ? qRed(c)
                                : channel == 2 ? qGreen(c)
                                : channel == 3 ? qBlue(c)
                                               : qAlpha(c);
                    row[x] = qRgb(value, value, value);
                }
            }
            canvas->preview = image;
        }
        canvas->update();
    });
    m_update = new QAction(this);
    m_update->setVisible(false);
    for (auto tool : presentation::tools) {
        auto a = new QAction(this);
        a->setShortcut(QKeySequence(tool.shortcut));
        addAction(a);
        connect(a, &QAction::triggered, this, [this, tool] {
            if (m_editing)
                workspaceCommand("tool:" + QString::number(tool.tool));
            else if (tool.tool == 7)
                workspaceCommand("Strip");
            else if (tool.tool == 9)
                metadata();
            else if (tool.tool == 8)
                workspaceCommand("Full");
        });
    }
    auto e = new QAction(this);
    e->setShortcut(QKeySequence("E"));
    addAction(e);
    connect(e, &QAction::triggered, this, [this] { workspaceCommand("Edit"); });
    auto escape = new QAction(this);
    escape->setShortcut(QKeySequence("Escape"));
    addAction(escape);
    connect(escape, &QAction::triggered, this, [this] {
        if (m_workspace->closeTransient())
            return;
        if (m_mode) {
            m_workspace->cancelAdjustment();
            return;
        }
        if (m_editing) {
            m_editing = false;
            canvas->tool = Tool::Hand;
            refresh();
            canvas->fit();
        } else if (isFullScreen())
            showNormal();
    });
}
void Window::buildLayers() {
    m_blend = new QComboBox(this);
    m_blend->addItems({L("Normal", "Normal"), L("Multiply", "Produit"), L("Screen", "Écran"),
                       L("Overlay", "Incrustation"), L("Darken", "Obscurcir"), L("Lighten", "Éclaircir"),
                       L("Difference", "Différence"), L("Add", "Addition")});
    connect(m_blend, qOverload<int>(&QComboBox::activated), this, [this](int blend) {
        change([this, blend] {
            document.checkpoint();
            document.state.layers[document.state.active].blend = blend;
        });
    });
}
void Window::refresh() {
    m_refreshing = true;
    canvas->preview = {};
    m_channel->blockSignals(true);
    m_channel->setCurrentIndex(0);
    m_channel->blockSignals(false);
    if (!document.empty()) {
        const auto &layer = document.state.layers[document.state.active];
        m_blend->setCurrentIndex(layer.blend);
        m_info->setText(QString("%1 × %2 · %3 %4 · %5")
                            .arg(document.state.size.width())
                            .arg(document.state.size.height())
                            .arg(document.state.layers.size())
                            .arg(L("layers", "calques"), m_format));
    }
    QString filename = document.path.isEmpty() ? document.source : document.path;
    setWindowTitle((filename.isEmpty() ? L("Untitled", "Sans titre") : QFileInfo(filename).fileName()) +
                   (document.dirty ? " *" : "") + " — CyImgView " + QCoreApplication::applicationVersion() +
                   " · Linux");
    m_refreshing = false;
    canvas->update();
    if (m_workspace)
        m_workspace->sync();
}
void Window::change(const std::function<void()> &fn, bool fit) {
    if (document.empty() || m_loading)
        return;
    try {
        if (m_mode) {
            m_workspace->cancelAdjustment();
            return;
        }
        if (m_workspace->closeTransient())
            return;
        m_animation->stop();
        m_frames.clear();
        fn();
        refresh();
        if (fit)
            canvas->fit();
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "CyImgView", QString::fromUtf8(e.what()));
    }
}
bool Window::mayDiscard() {
    if (m_mode)
        setWorkspaceMode(0);
    if (!document.dirty)
        return true;
    auto choice = QMessageBox::question(this, "CyImgView",
                                        L("Save changes as an editable .cyimg project?",
                                          "Enregistrer les modifications dans un projet .cyimg modifiable ?"),
                                        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                        QMessageBox::Save);
    if (choice == QMessageBox::Cancel)
        return false;
    if (choice == QMessageBox::Save)
        return saveProject();
    return true;
}
void Window::newDocument() {
    if (!mayDiscard())
        return;
    NewDocumentDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    try {
        m_workspace->closeTransient();
        m_workspace->clearAdjustment();
        document.create(dialog.documentSize(), dialog.background());
        m_editing = true;
        m_mode = 0;
        canvas->tool = Tool::Brush;
        m_format = "CYIMG";
        m_animation->stop();
        m_frames.clear();
        refresh();
        canvas->fit();
    } catch (const std::exception &e) {
        QMessageBox::warning(this, "CyImgView", QString::fromUtf8(e.what()));
    }
}
void Window::chooseOpen() {
    QString path =
        QFileDialog::getOpenFileName(this, L("Open image or project", "Ouvrir une image ou un projet"),
                                     m_settings->value("files/last_directory", QDir::homePath()).toString(),
                                     L("Images and projects (*)", "Images et projets (*)"));
    if (!path.isEmpty())
        openFile(path);
}
bool Window::openFile(const QString &filename, bool prompt) {
    if (m_loading || (prompt && !mayDiscard()))
        return false;
    m_workspace->closeTransient();
    m_workspace->clearAdjustment();
    m_mode = 0;
    QString path = QFileInfo(filename).absoluteFilePath();
    if (QFileInfo(path).suffix().compare("cyimg", Qt::CaseInsensitive) == 0) {
        QString error;
        if (!document.openProject(path, error)) {
            QMessageBox::warning(this, "CyImgView", error);
            return false;
        }
        m_animation->stop();
        m_frames.clear();
        m_format = "CYIMG";
        m_editing = true;
        m_mode = 0;
        m_folder = QFileInfo(path).absolutePath();
        rebuildStrip();
        refresh();
        canvas->fit();
        return true;
    }
    m_loading = true;
    statusBar()->showMessage(L("Decoding image…", "Décodage de l’image…"));
    auto *watcher = new QFutureWatcher<Decoded>(this);
    connect(watcher, &QFutureWatcher<Decoded>::finished, this, [this, watcher, path] {
        auto result = watcher->result();
        watcher->deleteLater();
        m_loading = false;
        if (result.image.isNull()) {
            QMessageBox::warning(this, L("Cannot open image", "Impossible d’ouvrir l’image"), result.error);
            return;
        }
        try {
            document.fromImage(result.image, path);
        } catch (const std::exception &e) {
            QMessageBox::warning(this, "CyImgView", QString::fromUtf8(e.what()));
            return;
        }
        m_animation->stop();
        m_frames = result.frames;
        m_delays = result.delays;
        m_frame = 0;
        m_format = result.format;
        m_folder = QFileInfo(path).absolutePath();
        m_settings->setValue("files/last_directory", m_folder);
        rebuildStrip();
        refresh();
        canvas->fit();
        if (m_frames.size() > 1)
            m_animation->start(m_delays.value(0, 100));
        statusBar()->clearMessage();
    });
    watcher->setFuture(QtConcurrent::run([path] { return loadIsolated(path); }));
    return true;
}
void Window::rebuildStrip() {
    m_strip->clear();
    m_files.clear();
    if (m_folder.isEmpty())
        return;
    auto extensions = supportedExtensions();
    for (auto info : QDir(m_folder).entryInfoList(QDir::Files, QDir::Name | QDir::IgnoreCase))
        if (extensions.contains(info.suffix(), Qt::CaseInsensitive)) {
            m_files << info.absoluteFilePath();
            auto *item = new QListWidgetItem(glyph("▧"), info.fileName(), m_strip);
            item->setData(Qt::UserRole, info.absoluteFilePath());
            item->setToolTip(info.fileName());
            if (info.absoluteFilePath() == document.source || info.absoluteFilePath() == document.path) {
                item->setIcon(QIcon(QPixmap::fromImage(
                    document.composite().scaled(80, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation))));
                m_strip->setCurrentItem(item);
                m_strip->scrollToItem(item, QAbstractItemView::PositionAtCenter);
            }
        }
    int count = 0;
    for (int i = 0; i < m_strip->count() && count < 24; i++) {
        auto *item = m_strip->item(i);
        auto path = item->data(Qt::UserRole).toString();
        if (QFileInfo(path).suffix() == "cyimg")
            continue;
        count++;
        QImageReader reader(path);
        reader.setAutoTransform(true);
        if (reader.size().isValid())
            reader.setScaledSize(reader.size().scaled(80, 56, Qt::KeepAspectRatio));
        QImage thumb = reader.read();
        if (!thumb.isNull())
            item->setIcon(QIcon(QPixmap::fromImage(thumb)));
    }
}
void Window::navigate(int delta) {
    if (m_files.isEmpty())
        return;
    int i = m_files.indexOf(document.source);
    if (i < 0)
        i = m_files.indexOf(document.path);
    openFile(m_files[(std::max(0, i) + delta + m_files.size()) % m_files.size()]);
}
bool Window::saveProject(bool choose) {
    if (document.empty())
        return false;
    QString path = choose ? QString() : document.path;
    if (path.isEmpty())
        path = QFileDialog::getSaveFileName(
            this, L("Save editable project", "Enregistrer un projet modifiable"),
            m_folder + "/" + L("Untitled.cyimg", "Sans-titre.cyimg"), "CyImg (*.cyimg)");
    if (path.isEmpty())
        return false;
    if (!path.endsWith(".cyimg", Qt::CaseInsensitive))
        path += ".cyimg";
    QString error;
    if (m_mode)
        setWorkspaceMode(0);
    if (!document.saveProject(path, error)) {
        QMessageBox::warning(this, "CyImgView", error);
        return false;
    }
    refresh();
    return true;
}
bool Window::saveAs(bool) {
    if (document.empty())
        return false;
    QStringList formats;
    for (auto f : QImageWriter::supportedImageFormats())
        formats << QString::fromLatin1(f).toLower();
    QString filter = "PNG (*.png);;JPEG (*.jpg *.jpeg);;BMP (*.bmp)";
    if (formats.contains("webp"))
        filter += ";;WebP (*.webp)";
    if (formats.contains("tiff"))
        filter += ";;TIFF (*.tif *.tiff)";
    QString selected;
    QString path =
        QFileDialog::getSaveFileName(this, L("Export flattened image", "Exporter une image fusionnée"),
                                     m_folder + "/" + L("Image.png", "Image.png"), filter, &selected);
    if (path.isEmpty())
        return false;
    if (m_mode)
        setWorkspaceMode(0);
    QString format = QFileInfo(path).suffix().toLower();
    if (format.isEmpty()) {
        format = selected.section(' ', 0, 0).toLower();
        if (format == "jpeg")
            format = "jpg";
        path += "." + format;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, "CyImgView", file.errorString());
        return false;
    }
    QImage image = document.composite();
    if (format == "jpg" || format == "jpeg") {
        QImage white(image.size(), QImage::Format_RGB32);
        white.fill(Qt::white);
        QPainter p(&white);
        p.drawImage(0, 0, image);
        p.end();
        image = white;
    }
    QImageWriter writer(&file, format.toLatin1());
    writer.setQuality(95);
    if (!writer.write(image) || !file.commit()) {
        QMessageBox::warning(this, "CyImgView", writer.errorString());
        return false;
    }
    statusBar()->showMessage(L("Image exported; the editable project remains open.",
                               "Image exportée ; le projet modifiable reste ouvert."),
                             5000);
    return true;
}
void Window::layerMenu(QPoint point) {
    if (document.empty())
        return;
    Q_UNUSED(point);
    QMenu menu(this);
    auto add = [&](QString text, auto fn) {
        auto *action = menu.addAction(text);
        connect(action, &QAction::triggered, this, [this, fn] { change(fn); });
    };
    add(L("New layer", "Nouveau calque"), [this] { document.addLayer(L("Layer", "Calque")); });
    add(L("Duplicate layer", "Dupliquer le calque"), [this] { document.duplicateLayer(); });
    add(L("Delete layer", "Supprimer le calque"), [this] { document.removeLayer(); });
    menu.addSeparator();
    add(L("Move up", "Monter"), [this] {
        int n = document.state.active;
        if (n + 1 < document.state.layers.size()) {
            document.checkpoint();
            document.state.layers.swapItemsAt(n, n + 1);
            document.state.active++;
        }
    });
    add(L("Move down", "Descendre"), [this] {
        int n = document.state.active;
        if (n > 0) {
            document.checkpoint();
            document.state.layers.swapItemsAt(n, n - 1);
            document.state.active--;
        }
    });
    add(L("Rasterize object", "Pixelliser l’objet"), [this] {
        document.checkpoint();
        document.rasterize(document.state.active);
    });
    menu.addSeparator();
    add(L("Add white fusion mask", "Ajouter un masque de fusion blanc"),
        [this] { document.addLayer({}, true); });
    add(L("Invert mask", "Inverser le masque"), [this] {
        auto &l = document.state.layers[document.state.active];
        if (!l.mask.isNull()) {
            document.checkpoint();
            l.mask.invertPixels();
        }
    });
    add(L("Enable / disable mask", "Activer / désactiver le masque"), [this] {
        document.checkpoint();
        auto &l = document.state.layers[document.state.active];
        l.maskEnabled = !l.maskEnabled;
    });
    add(L("Remove mask", "Supprimer le masque"), [this] {
        document.checkpoint();
        document.state.layers[document.state.active].mask = {};
    });
    menu.addSeparator();
    add(L("Merge down", "Fusionner avec le calque inférieur"), [this] { document.mergeDown(); });
    add(L("Flatten image", "Aplatir l’image"), [this] {
        document.checkpoint();
        document.flatten();
    });
    menu.exec(QCursor::pos());
}
void Window::resizeDocument() {
    if (document.empty())
        return;
    QDialog dialog(this);
    dialog.setWindowTitle(L("Resize document", "Redimensionner le document"));
    auto *form = new QFormLayout(&dialog);
    auto *width = new QSpinBox;
    auto *height = new QSpinBox;
    for (auto *s : {width, height})
        s->setRange(1, 16384);
    width->setValue(document.state.size.width());
    height->setValue(document.state.size.height());
    auto *ratio = new QCheckBox(L("Keep aspect ratio", "Conserver les proportions"));
    ratio->setChecked(true);
    form->addRow(L("Width", "Largeur"), width);
    form->addRow(L("Height", "Hauteur"), height);
    form->addRow(ratio);
    double aspect = double(width->value()) / height->value();
    connect(width, qOverload<int>(&QSpinBox::valueChanged), this, [height, ratio, aspect](int w) {
        if (ratio->isChecked()) {
            QSignalBlocker b(height);
            height->setValue(int(w / aspect));
        }
    });
    connect(height, qOverload<int>(&QSpinBox::valueChanged), this, [width, ratio, aspect](int h) {
        if (ratio->isChecked()) {
            QSignalBlocker b(width);
            width->setValue(int(h * aspect));
        }
    });
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted)
        change([this, width, height] { document.resize({width->value(), height->value()}); }, true);
}
void Window::textObject(QPointF position) {
    if (document.empty())
        return;
    bool ok;
    QString text = QInputDialog::getMultiLineText(this, L("Editable text", "Texte modifiable"),
                                                  L("Text", "Texte"), {}, &ok);
    if (!ok || text.isEmpty())
        return;
    change([this, position, text] {
        document.addLayer(L("Text", "Texte"));
        auto &l = document.state.layers[document.state.active];
        l.object = true;
        l.tool = Tool::Text;
        l.a = position;
        l.b = position + QPointF(std::min(700, document.state.size.width() / 2), 180);
        l.width = std::max(20.f, canvas->brushWidth);
        l.text = text;
        l.color = canvas->primary;
    });
    canvas->tool = Tool::Move;
}
void Window::effects() {
    if (document.empty())
        return;
    if (!m_editing) {
        m_editing = true;
        m_mode = 0;
        refresh();
        canvas->fit();
    }
    m_animation->stop();
    m_workspace->showGallery();
}
void Window::adjustments(bool mono) { setWorkspaceMode(mono ? 2 : 1); }
void Window::metadata() {
    QString path = document.source;
    if (path.isEmpty() || QFileInfo(path).suffix().compare("cyimg", Qt::CaseInsensitive) == 0) {
        QMessageBox::information(
            this, "CyImgView",
            L("Metadata edits an image file on disk. Export the project first.",
              "Les métadonnées concernent un fichier image sur disque. Exportez d’abord le projet."));
        return;
    }
    MetadataDialog dialog(path, this);
    dialog.exec();
}
void Window::help(const QString &page) {
    auto url =
        QUrl::fromLocalFile(QCoreApplication::applicationDirPath() + "/Documentation/Documentation.html");
    if (!QFileInfo::exists(url.toLocalFile())) {
        QMessageBox::warning(this, "CyImgView",
                             L("Keep the complete Documentation folder beside the executable.",
                               "Conservez le dossier Documentation complet près de l’exécutable."));
        return;
    }
    url.setFragment(QString("/%1/%2").arg(french ? "fr" : "en", page));
    QDesktopServices::openUrl(url);
}
void Window::preferences() { m_workspace->showSettings(); }
void Window::closeEvent(QCloseEvent *event) {
    if (!mayDiscard()) {
        event->ignore();
        return;
    }
    if (m_updater && m_updater->windowRunning())
        m_settings->setValue("cyinstaller/resume_path",
                             document.path.isEmpty() ? document.source : document.path);
    m_settings->setValue("window/geometry", saveGeometry());
    m_settings->sync();
    event->accept();
}
void Window::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasUrls() && event->mimeData()->urls().first().isLocalFile())
        event->acceptProposedAction();
}
void Window::dropEvent(QDropEvent *event) {
    if (event->mimeData()->hasUrls())
        openFile(event->mimeData()->urls().first().toLocalFile());
}
void Window::example() {
    m_editing = true;
    m_mode = 0;
    auto photo = qEnvironmentVariable("CYIMG_QA_IMAGE");
    QImage sample(photo);
    document.fromImage(sample.isNull() ? demoImage() : sample);
    if (!sample.isNull())
        document.source = photo;
    m_format = "PNG / sRGB";
    document.addLayer(L("Editable frame", "Cadre modifiable"));
    auto &l = document.state.layers[document.state.active];
    l.object = true;
    l.tool = Tool::Rect;
    l.a = {50, 50};
    l.b = QPointF(document.state.size.width() - 54, document.state.size.height() - 56);
    l.width = 3;
    l.color = Qt::white;
    l.objectOpacity = .6;
    document.addLayer(L("Editable title", "Titre modifiable"));
    auto &text = document.state.layers[document.state.active];
    text.object = true;
    text.tool = Tool::Text;
    text.a = {104, 710};
    text.b = {1100, 850};
    text.width = 84;
    text.text = "ALPINE LIGHT";
    text.color = Qt::white;
    document.addLayer(L("Subtitle", "Sous-titre"));
    auto &subtitle = document.state.layers[document.state.active];
    subtitle.object = true;
    subtitle.tool = Tool::Text;
    subtitle.a = {104, 816};
    subtitle.b = {1350, 880};
    subtitle.width = 25;
    subtitle.text = L("A moment of calm in the Dolomites", "Un instant de calme dans les Dolomites");
    subtitle.color = Qt::white;
    document.state.active = 2;
    document.dirty = false;
    refresh();
    canvas->fit();
}
void Window::qaCapture(const QString &directory) {
    resize(1440, 900);
    QDir().mkpath(directory);
    example();
    if (!document.source.isEmpty()) {
        m_folder = QFileInfo(document.source).absolutePath();
        rebuildStrip();
    }
    auto editingState = document.state;
    auto photo = qEnvironmentVariable("CYIMG_QA_IMAGE");
    if (!photo.isEmpty())
        document.fromImage(QImage(photo), photo);
    m_editing = false;
    canvas->tool = Tool::Hand;
    refresh();
    canvas->fit();
    qApp->processEvents();
    grab().save(directory + "/viewer.png");
    document.state = editingState;
    document.path = directory + "/Alpine Light.cyimg";
    m_editing = true;
    canvas->tool = Tool::Move;
    refresh();
    canvas->fit();
    qApp->processEvents();
    grab().save(directory + "/editor.png");
    QString error;
    document.saveProject(directory + "/Alpine Light.cyimg", error);
    QFile::copy(directory + "/Alpine Light.cyimg", directory + "/linux-roundtrip.cyimg");
    m_workspace->showGallery();
    qApp->processEvents();
    grab().save(directory + "/effects.png");
    m_workspace->closeTransient();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    document.state.active = 0;
    setWorkspaceMode(1);
    qApp->processEvents();
    grab().save(directory + "/develop.png");
    m_workspace->cancelAdjustment();
    document.state.active = 0;
    setWorkspaceMode(2);
    qApp->processEvents();
    grab().save(directory + "/black-white.png");
    m_workspace->cancelAdjustment();
    NewDocumentDialog create(this);
    create.show();
    qApp->processEvents();
    create.grab().save(directory + "/new-document.png");
    create.hide();
    document.dirty = false;
}
void Window::setWorkspaceMode(int mode, bool apply) {
    if (document.empty() || (m_editing && mode == m_mode))
        return;
    m_workspace->closeTransient();
    if (m_mode && m_workspace) {
        auto result = m_workspace->adjustmentResult();
        if (apply && result.isNull()) {
            QMessageBox::warning(
                this, "CyImgView",
                L("The mode could not render. Original pixels are preserved.",
                  "Le mode n’a pas pu calculer le rendu. Les pixels d’origine sont conservés."));
            return;
        }
        m_workspace->clearAdjustment();
        auto layer = document.state.layers[document.state.active];
        layer.maskEnabled = false;
        if (apply && !result.isNull() && result != document.rendered(layer)) {
            document.checkpoint();
            document.rasterize(document.state.active);
            document.state.layers[document.state.active].pixels = result;
            document.state.layers[document.state.active].transform = QTransform();
        }
    }
    canvas->preview = {};
    m_editing = true;
    m_mode = mode;
    canvas->tool = mode ? Tool::Hand : Tool::Move;
    refresh();
    if (mode)
        m_workspace->enterAdjustment(mode);
    canvas->fit();
}
void Window::workspaceCommand(const QString &command) {
    if (command.startsWith("tool:")) {
        canvas->tool = Tool(command.mid(5).toInt());
        canvas->setFocus();
        m_workspace->sync();
        return;
    }
    if (command.startsWith("mode:")) {
        setWorkspaceMode(command.mid(5).toInt());
        return;
    }
    if (command == "Open") {
        chooseOpen();
        return;
    }
    if (command == "New") {
        newDocument();
        return;
    }
    if (command == "Edit") {
        if (!document.empty())
            setWorkspaceMode(0);
        return;
    }
    if (command == "Done") {
        if (m_mode)
            setWorkspaceMode(0);
        m_editing = false;
        canvas->tool = Tool::Hand;
        refresh();
        canvas->fit();
        return;
    }
    if (command == "SaveAs") {
        if (m_mode)
            setWorkspaceMode(0);
        QMenu menu(this);
        menu.addAction(L("Save editable project…", "Enregistrer le projet modifiable…"), this,
                       [this] { saveProject(true); });
        menu.addAction(L("Export image…", "Exporter l’image…"), this, [this] { saveAs(true); });
        menu.exec(QCursor::pos());
        return;
    }
    if (command == "OpenWith") {
        if (document.source.isEmpty())
            return;
        auto program = QFileDialog::getOpenFileName(
            this, L("Choose an application", "Choisir une application"), "/usr/bin");
        if (program.isEmpty())
            return;
        if (QFileInfo(program).canonicalFilePath() ==
            QFileInfo(QCoreApplication::applicationFilePath()).canonicalFilePath())
            return;
        if (!QProcess::startDetached(program, {document.source}))
            QMessageBox::warning(this, "CyImgView",
                                 L("Cannot start the selected application.",
                                   "Impossible de lancer l’application sélectionnée."));
        return;
    }
    if (command == "ZoomOut") {
        canvas->zoom(.8);
        return;
    }
    if (command == "ZoomIn") {
        canvas->zoom(1.25);
        return;
    }
    if (command == "Fit") {
        canvas->fit();
        return;
    }
    if (command == "Actual") {
        canvas->actualSize();
        return;
    }
    if (command == "Full") {
        isFullScreen() ? showNormal() : showFullScreen();
        return;
    }
    if (command == "Info") {
        metadata();
        return;
    }
    if (command == "Help") {
        help(!m_editing ? "viewer" : m_mode == 1 ? "develop" : m_mode == 2 ? "black-white" : "edit");
        return;
    }
    if (command == "Settings") {
        preferences();
        return;
    }
    if (command == "Effects") {
        effects();
        return;
    }
    if (command == "Undo") {
        if (m_workspace->closeTransient())
            return;
        change([this] { document.undo(); });
        return;
    }
    if (command == "Redo") {
        change([this] { document.redo(); });
        return;
    }
    if (command == "Resize") {
        resizeDocument();
        return;
    }
    if (command == "Rotate" || command == "RotR" || command == "RotL" || command == "FlipH" ||
        command == "FlipV") {
        change(
            [&] {
                document.transformImage(command == "FlipH", command == "FlipV",
                                        command == "RotL"                            ? -90
                                        : (command == "Rotate" || command == "RotR") ? 90
                                                                                     : 0);
            },
            true);
        return;
    }
    if (command == "Channel") {
        QMenu menu(this);
        for (int i = 0; i < m_channel->count(); i++)
            menu.addAction(m_channel->itemText(i), this, [this, i] { m_workspace->setChannel(i); });
        menu.exec(QCursor::pos());
        return;
    }
    if (command == "Strip") {
        m_workspace->toggleStrip();
        return;
    }
    if (command == "Slideshow") {
        if (m_animation->isActive())
            m_animation->stop();
        else if (m_frames.size() > 1)
            m_animation->start(m_delays.value(m_frame, 100));
        return;
    }
    if (command == "swap") {
        std::swap(canvas->primary, canvas->secondary);
        m_workspace->update();
        return;
    }
    if (command == "customColor") {
        auto value = QColorDialog::getColor(canvas->primary, this, {}, QColorDialog::ShowAlphaChannel);
        if (value.isValid())
            canvas->primary = value;
        m_workspace->update();
        return;
    }
    if (command.startsWith("color:")) {
        canvas->primary = QColor::fromRgb(presentation::palette[command.mid(6).toInt()]);
        m_workspace->update();
        return;
    }
    if (command.startsWith("file:")) {
        openFile(m_files.value(command.mid(5).toInt()));
        return;
    }
    if (command.startsWith("layer:")) {
        document.state.active = command.mid(6).toInt();
        refresh();
        return;
    }
    if (command.startsWith("eye:")) {
        int i = command.mid(4).toInt();
        change([&, i] {
            document.checkpoint();
            document.state.layers[i].visible = !document.state.layers[i].visible;
        });
        return;
    }
    if (command == "LayerNew")
        change([this] { document.addLayer(L("Layer", "Calque")); });
    if (command == "LayerDup")
        change([this] { document.duplicateLayer(); });
    if (command == "LayerDelete")
        change([this] { document.removeLayer(); });
    if (command == "LayerMerge")
        change([this] { document.mergeDown(); });
    if (command == "LayerFlatten")
        change([this] {
            document.checkpoint();
            document.flatten();
        });
    if (command == "LayerUp" || command == "LayerDown")
        change([&, this] {
            int a = document.state.active, b = a + (command == "LayerUp" ? 1 : -1);
            if (b >= 0 && b < document.state.layers.size()) {
                document.checkpoint();
                document.state.layers.swapItemsAt(a, b);
                document.state.active = b;
            }
        });
}
} // namespace cyimg
