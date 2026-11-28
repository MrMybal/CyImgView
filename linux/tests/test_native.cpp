#include "canvas.h"
#include "cyimg_metadata_plugin.h"
#include "dialogs.h"
#include "document.h"
#include "io.h"
#include "language.h"
#include "photo_panel.h"
#include "presentation.h"
#include "signals.h"
#include "updater.h"
#include "window.h"
#include "workspace.h"
#include <QJsonDocument>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QtTest>
#include <QtWidgets>
#include <signal.h>
#include <unistd.h>
using namespace cyimg;
class NativeTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { QApplication::setQuitOnLastWindowClosed(false); }
    void projectRoundTrip() {
        QTemporaryDir dir;
        Document doc;
        doc.create({90, 70}, Qt::transparent);
        doc.addLayer("Calque 日本 😀");
        auto &l = doc.state.layers[1];
        l.object = true;
        l.tool = Tool::Text;
        l.text = "Été 日本 😀";
        l.a = {4, 5};
        l.b = {84, 62};
        l.width = 18;
        l.color = QColor("#eab040");
        l.opacity = .6;
        l.blend = 2;
        l.transform = QTransform(1, .1, .05, 1, 2, 3);
        doc.addLayer({}, true);
        doc.state.layers[1].mask.fill(180);
        const Layer expected = doc.state.layers[1];
        QString error, path = dir.filePath("Projet 日本.cyimg");
        QVERIFY2(doc.saveProject(path, error), qPrintable(error));
        Document read;
        QVERIFY2(read.openProject(path, error), qPrintable(error));
        QCOMPARE(read.state.layers.size(), 2);
        QCOMPARE(read.state.layers[1].text, expected.text);
        QCOMPARE(read.state.layers[1].name, expected.name);
        QCOMPARE(read.state.layers[1].mask, expected.mask);
        QCOMPARE(read.composite(), doc.composite());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.read(4), QByteArray("CYE1", 4));
    }
    void invalidProjectPreservesOpenDocument() {
        QTemporaryDir dir;
        QString path = dir.filePath("bad.cyimg");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("CYE1", 4);
        f.close();
        Document doc;
        doc.create({31, 27}, Qt::red);
        QImage before = doc.composite();
        QString error;
        QVERIFY(!doc.openProject(path, error));
        QCOMPARE(doc.composite(), before);
    }
    void windowsFixture() {
        QString path = qEnvironmentVariable("CYIMG_WINDOWS_PROJECT", QStringLiteral(CYIMG_WINDOWS_FIXTURE));
        if (path.isEmpty())
            QSKIP("Supply CYIMG_WINDOWS_PROJECT for cross-platform fixture coverage");
        Document doc;
        QString error;
        QVERIFY2(doc.openProject(path, error), qPrintable(error));
        QVERIFY(!doc.composite().isNull());
        QVERIFY(doc.state.layers.size() > 1);
        QTemporaryDir dir;
        QVERIFY2(doc.saveProject(dir.filePath("windows-roundtrip.cyimg"), error), qPrintable(error));
        Document again;
        QVERIFY(again.openProject(dir.filePath("windows-roundtrip.cyimg"), error));
        QCOMPARE(again.composite(), doc.composite());
    }
    void paintUndoAndMask() {
        Document doc;
        doc.create({80, 60}, Qt::white);
        auto before = doc.composite();
        doc.checkpoint();
        QVERIFY(doc.paint({10, 10}, {60, 40}, Qt::red, 8, false, false));
        QVERIFY(doc.composite() != before);
        QVERIFY(doc.undo());
        QCOMPARE(doc.composite(), before);
        QVERIFY(doc.redo());
        doc.addLayer({}, true);
        doc.paint({10, 10}, {60, 40}, Qt::black, 12, false, true);
        QVERIFY(qAlpha(doc.composite().pixel(30, 24)) < 255);
    }
    void dynamicObjectsRequireRasterization() {
        Document doc;
        doc.create({80, 60}, Qt::white);
        doc.addLayer("object");
        auto &l = doc.state.layers[1];
        l.object = true;
        l.tool = Tool::Rect;
        l.a = {10, 10};
        l.b = {50, 40};
        l.color = Qt::red;
        l.width = 3;
        auto before = doc.composite();
        QVERIFY(!doc.paint({10, 10}, {40, 30}, Qt::blue, 8, false, false));
        QCOMPARE(doc.composite(), before);
        doc.checkpoint();
        doc.rasterize(1);
        QVERIFY(doc.paint({10, 10}, {40, 30}, Qt::blue, 8, false, false));
        QVERIFY(!doc.state.layers[1].object);
        QVERIFY(doc.undo());
        QVERIFY(doc.state.layers[1].object);
    }
    void rightDragOnlyPans() {
        Document doc;
        doc.create({100, 80}, Qt::white);
        doc.addLayer("object");
        auto &l = doc.state.layers[1];
        l.object = true;
        l.a = {20, 20};
        l.b = {75, 60};
        l.color = Qt::red;
        Canvas canvas(&doc);
        canvas.resize(640, 460);
        canvas.show();
        canvas.fit();
        canvas.tool = Tool::Move;
        auto before = doc.composite();
        int undo = doc.undoCount();
        auto transform = l.transform;
        auto pan = canvas.pan();
        QTest::mousePress(&canvas, Qt::RightButton, Qt::NoModifier, {250, 190});
        QMouseEvent move(QEvent::MouseMove, QPointF(320, 225), canvas.mapToGlobal(QPoint(320, 225)),
                         Qt::NoButton, Qt::RightButton, Qt::NoModifier);
        QApplication::sendEvent(&canvas, &move);
        QTest::mouseRelease(&canvas, Qt::RightButton, Qt::NoModifier, {320, 225});
        QCOMPARE(doc.composite(), before);
        QCOMPARE(doc.state.layers[1].transform, transform);
        QCOMPARE(doc.undoCount(), undo);
        QVERIFY(canvas.pan() != pan);
    }
    void fitUsesCentralAvailableArea() {
        Document doc;
        doc.create({1920, 1080}, Qt::white);
        Canvas canvas(&doc);
        canvas.resize(640, 360);
        canvas.show();
        canvas.fit();
        QRectF viewport = canvas.rect();
        QVERIFY(viewport.contains(canvas.imageRectangle()));
    }
    void workspaceModesPreserveLayersAndCancel() {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("ui.ini"), QSettings::IniFormat);
        Window window(&settings, nullptr);
        window.document.fromImage(demoImage({160, 100}));
        window.document.addLayer("annotation");
        auto &object = window.document.state.layers[1];
        object.object = true;
        object.tool = Tool::Rect;
        object.a = {4, 5};
        object.b = {90, 70};
        object.color = Qt::cyan;
        object.width = 3;
        window.document.state.active = 0;
        window.show();
        window.refresh();
        auto before = window.document.composite();
        int history = window.document.undoCount();
        window.setWorkspaceMode(1);
        QCOMPARE(window.canvas->preview, before);
        window.setWorkspaceMode(0);
        QCOMPARE(window.document.undoCount(), history);
        window.setWorkspaceMode(2);
        QVERIFY(window.editing());
        QVERIFY(window.canvas->readOnly);
        QVERIFY(!window.canvas->preview.isNull());
        QVERIFY(window.canvas->preview != before);
        QCOMPARE(window.document.composite(), before);
        window.workspace()->cancelAdjustment();
        QCOMPARE(window.document.composite(), before);
        QCOMPARE(window.document.undoCount(), history);
        QVERIFY(!window.canvas->readOnly);
        window.setWorkspaceMode(2);
        window.setWorkspaceMode(0);
        QCOMPARE(window.document.state.layers.size(), 2);
        QVERIFY(window.document.state.layers[1].object);
        QVERIFY(window.document.composite() != before);
        QVERIFY(window.document.undo());
        QCOMPARE(window.document.composite(), before);
        window.document.dirty = false;
    }
    void effectsGalleryStaysInWorkspaceAndCancels() {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("ui.ini"), QSettings::IniFormat);
        Window window(&settings, nullptr);
        window.document.fromImage(demoImage({160, 100}));
        window.setWorkspaceMode(0);
        window.show();
        auto before = window.document.composite();
        int history = window.document.undoCount();
        window.workspace()->showGallery();
        QTest::qWait(30);
        QVERIFY(window.workspace()->galleryVisible());
        QVERIFY(window.canvas->readOnly);
        QVERIFY(window.workspace()->findChild<QWidget *>("effectGallery"));
        auto cards = window.workspace()->findChildren<QPushButton *>("effectCard");
        QCOMPARE(cards.size(), 6);
        cards[3]->click();
        QTest::qWait(100);
        QTRY_VERIFY(!window.canvas->preview.isNull());
        QCOMPARE(window.document.composite(), before);
        QVERIFY(window.workspace()->closeTransient());
        QCOMPARE(window.document.composite(), before);
        QCOMPARE(window.document.undoCount(), history);
        QVERIFY(window.canvas->preview.isNull());
        QVERIFY(!window.canvas->readOnly);
        window.document.dirty = false;
    }
    void effectsApplyCanBeUndoneWithoutFlattening() {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("ui.ini"), QSettings::IniFormat);
        Window window(&settings, nullptr);
        window.document.fromImage(demoImage({160, 100}));
        window.document.addLayer("object");
        auto &layer = window.document.state.layers[1];
        layer.object = true;
        layer.tool = Tool::Rect;
        layer.a = {5, 5};
        layer.b = {80, 70};
        layer.width = 3;
        layer.color = Qt::cyan;
        window.document.state.active = 0;
        auto before = window.document.composite();
        window.setWorkspaceMode(0);
        window.show();
        window.workspace()->showGallery();
        QTest::qWait(20);
        auto cards = window.workspace()->findChildren<QPushButton *>("effectCard");
        QCOMPARE(cards.size(), 6);
        cards[3]->click();
        auto apply = window.workspace()->findChild<QPushButton *>("effectApply");
        QVERIFY(apply);
        apply->click();
        QTRY_VERIFY(window.document.composite() != before);
        QCOMPARE(window.document.state.layers.size(), 2);
        QVERIFY(window.document.state.layers[1].object);
        QVERIFY(window.document.undo());
        QCOMPARE(window.document.composite(), before);
        window.document.dirty = false;
    }
    void newDocumentTemplatesAndCustomDimensions() {
        NewDocumentDialog dialog;
        for (int category = 0; category < 3; category++) {
            auto tab = dialog.findChild<QPushButton *>(QString("category%1").arg(category));
            QVERIFY(tab);
            tab->click();
            for (int i = 0; i < 6; i++) {
                auto preset = dialog.findChild<QAbstractButton *>(QString("template%1").arg(i));
                QVERIFY(preset);
                preset->click();
                QCOMPARE(dialog.documentSize(), QSize(presentation::templates[category][i].w,
                                                      presentation::templates[category][i].h));
            }
        }
        auto width = dialog.findChild<QSpinBox *>("documentWidth");
        auto height = dialog.findChild<QSpinBox *>("documentHeight");
        QVERIFY(width && height);
        width->setValue(801);
        height->setValue(603);
        QCOMPARE(dialog.documentSize(), QSize(801, 603));
        QCOMPARE(dialog.background(), QColor(Qt::transparent));
    }
    void nativeBlackWhitePresetsAndConditionalControls() {
        auto catalog = extensionCatalog()["effects"].toArray();
        QString id;
        QVector<double> values;
        int sepia = -1;
        for (auto entry : catalog) {
            auto e = entry.toObject();
            if (!e["id"].toString().endsWith(":mode:bw"))
                continue;
            id = e["id"].toString();
            auto fields = e["params"].toArray();
            for (int i = 0; i < fields.size(); i++) {
                auto f = fields[i].toObject();
                values << f["default"].toDouble();
                if (f["name"].toString() == "Sepia" || f["name"].toString() == QString::fromUtf8("Sépia"))
                    sepia = i;
            }
        }
        QVERIFY(!id.isEmpty());
        QVERIFY(sepia >= 0);
        QString error;
        auto preset = nativeModeButton(id, sepia, values, error);
        QCOMPARE(preset.size(), values.size());
        QVERIFY(preset != values);
        auto output = nativeEffect(demoImage({80, 60}), id, preset, error);
        QVERIFY2(!output.isNull(), qPrintable(error));
        auto c = output.pixelColor(30, 20);
        QVERIFY(c.red() != c.blue());
    }
    void softBrushOpacityDoesNotAccumulateWithinStroke() {
        Document doc;
        doc.create({80, 60}, Qt::transparent);
        Canvas canvas(&doc);
        canvas.resize(80, 60);
        canvas.show();
        canvas.fit();
        canvas.tool = Tool::Brush;
        canvas.primary = Qt::red;
        canvas.brushWidth = 20;
        canvas.brushOpacity = .5;
        canvas.brushHardness = 0;
        auto origin = canvas.imageRectangle().topLeft().toPoint();
        QTest::mousePress(&canvas, Qt::LeftButton, Qt::NoModifier, origin + QPoint(30, 30));
        QTest::mouseMove(&canvas, origin + QPoint(45, 30));
        QTest::mouseMove(&canvas, origin + QPoint(30, 30));
        QTest::mouseRelease(&canvas, Qt::LeftButton, Qt::NoModifier, origin + QPoint(30, 30));
        auto pixels = doc.composite();
        int center = qAlpha(pixels.pixel(30, 30)), edge = qAlpha(pixels.pixel(30, 38));
        QVERIFY(center > 105 && center < 135);
        QVERIFY(edge > 0 && edge < center);
        QVERIFY(doc.undo());
        QCOMPARE(qAlpha(doc.composite().pixel(30, 30)), 0);
    }
    void layerBlendAndMasks() {
        Document doc;
        doc.create({32, 32}, Qt::white);
        doc.addLayer("top");
        doc.state.layers[1].pixels.fill(Qt::red);
        doc.state.layers[1].opacity = .5;
        auto colour = doc.composite().pixelColor(2, 2);
        QVERIFY(colour.red() > 250 && colour.green() > 120 && colour.green() < 135);
        doc.state.layers[1].blend = 1;
        doc.addLayer({}, true);
        doc.state.layers[1].mask.fill(0);
        QCOMPARE(doc.composite().pixelColor(2, 2), QColor(Qt::white));
    }
    void mergeBakesEachOpacityAndMaskOnce() {
        Document doc;
        doc.create({24, 24}, Qt::blue);
        doc.state.layers[0].opacity = .4;
        doc.addLayer("top");
        doc.state.layers[1].pixels.fill(Qt::red);
        doc.state.layers[1].opacity = .6;
        doc.addLayer({}, true);
        doc.state.layers[1].mask.fill(180);
        auto before = doc.composite();
        doc.mergeDown();
        QCOMPARE(doc.state.layers.size(), 1);
        QCOMPARE(doc.composite(), before);
        QVERIFY(doc.undo());
        QCOMPARE(doc.state.layers.size(), 2);
        QCOMPARE(doc.composite(), before);
    }
    void isolatedImageDecode() {
        QTemporaryDir dir;
        QString path = dir.filePath("Été 日本.png");
        QImage image = demoImage({72, 48});
        QVERIFY(image.save(path));
        auto result = loadIsolated(path);
        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
        QCOMPARE(result.image.size(), image.size());
        QCOMPARE(result.image.convertToFormat(QImage::Format_ARGB32_Premultiplied), image);
    }
    void metadataPrivateSaveBackupAndConflict() {
        QTemporaryDir dir;
        QString source = dir.filePath("Source 日本.png"), copy = dir.filePath("Copy.png");
        auto pixels = demoImage({72, 48});
        QVERIFY(pixels.save(source));
        auto original = fileHash(source);
        auto data = metadataRead(source);
        QVERIFY2(data["ok"].toBool(), qPrintable(data["error"].toString()));
        QVERIFY(!data["providers"].toArray().isEmpty());
        QJsonArray edits{QJsonObject{{"provider", "exiv2"},
                                     {"key", "Png.Text.parameters/text"},
                                     {"type", "PNG-UTF8"},
                                     {"value", "CyImgView Linux · 日本 😀"},
                                     {"occurrence", 0},
                                     {"operation", int(CYMETA_ADD)}}};
        QString error;
        QVERIFY2(metadataSave(source, copy, edits, original, error), qPrintable(error));
        QCOMPARE(fileHash(source), original);
        QCOMPARE(QImage(copy).convertToFormat(QImage::Format_ARGB32_Premultiplied), pixels);
        auto changed = metadataRead(copy);
        bool found = false;
        for (auto value : changed["fields"].toArray())
            if (value.toObject()["key"] == "Png.Text.parameters/text") {
                QCOMPARE(value.toObject()["value"].toString(),
                         QString::fromUtf8("CyImgView Linux · 日本 😀"));
                found = true;
            }
        QVERIFY(found);
        QVERIFY2(metadataSave(source, source, edits, original, error), qPrintable(error));
        QVERIFY(!QDir(dir.path()).entryList({"*.metadata-backup-*"}).isEmpty());
        QVERIFY(!metadataSave(source, copy, edits, original, error));
        QJsonArray unsupported = edits;
        unsupported.append(QJsonObject{{"provider", "missing-provider"},
                                       {"key", "Unknown.Title"},
                                       {"operation", int(CYMETA_ADD)},
                                       {"value", "must not be ignored"}});
        auto beforeRejectedBatch = fileHash(copy);
        QVERIFY(!metadataSave(copy, copy, unsupported, beforeRejectedBatch, error));
        QCOMPARE(fileHash(copy), beforeRejectedBatch);
    }
    void nativeEffectsAndModes() {
        auto catalog = extensionCatalog();
        QVERIFY(catalog["ok"].toBool());
        QVERIFY(catalog["effects"].toArray().size() >= 4);
        QImage source = demoImage({80, 60});
        bool sawMode = false;
        for (auto value : catalog["effects"].toArray()) {
            auto effect = value.toObject();
            QVector<double> settings;
            for (auto field : effect["params"].toArray())
                settings.append(field.toObject()["default"].toDouble());
            QString error;
            QImage output = nativeEffect(source, effect["id"].toString(), settings, error);
            QVERIFY2(!output.isNull(), qPrintable(effect["id"].toString() + ": " + error));
            QCOMPARE(output.size(), source.size());
            if (effect["id"].toString().contains(":mode:"))
                sawMode = true;
        }
        QVERIFY(sawMode);
    }
    void bundledPluginTranslations() {
        struct Restore {
            bool was = french;
            ~Restore() { french = was; }
        } restore;
        french = false;
        auto english = extensionCatalog()["effects"].toArray();
        french = true;
        auto francais = extensionCatalog()["effects"].toArray();
        bool translatedName = false;
        QCOMPARE(english.size(), francais.size());
        for (int i = 0; i < english.size(); i++)
            if (english[i].toObject()["name"] != francais[i].toObject()["name"])
                translatedName = true;
        QVERIFY(translatedName);
    }
    void nativeDecoderAndMetadataExtension() {
        QThreadPool::globalInstance()->waitForDone();
        QTemporaryDir directory;
        QVERIFY(QFile::copy(
            qEnvironmentVariable("CYIMG_NATIVE_TEST_PLUGIN", QStringLiteral(CYIMG_NATIVE_TEST_PLUGIN)),
            directory.filePath("fixture.so")));
        QString path = directory.filePath("image.cytest");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("fixture");
        file.close();
        struct ResetEnvironment {
            ~ResetEnvironment() {
                qunsetenv("CYIMG_TEST_CRASH");
                qunsetenv("CYIMG_PLUGIN_DIRECTORY");
            }
        } reset;
        qputenv("CYIMG_PLUGIN_DIRECTORY", directory.path().toUtf8());
        auto image = loadIsolated(path);
        QVERIFY2(image.error.isEmpty(), qPrintable(image.error));
        QCOMPARE(image.image.size(), QSize(32, 24));
        auto metadata = metadataRead(path);
        QVERIFY(metadata["ok"].toBool());
        bool found = false;
        for (auto value : metadata["fields"].toArray())
            if (value.toObject()["key"] == "Fixture.Title")
                found = true;
        QVERIFY(found);
        qputenv("CYIMG_TEST_CRASH", "1");
        auto failed = loadIsolated(path);
        QVERIFY(failed.image.isNull());
        QVERIFY(!failed.error.isEmpty());
        QVERIFY(!metadataRead(path)["ok"].toBool());
        qunsetenv("CYIMG_TEST_CRASH");
        qunsetenv("CYIMG_PLUGIN_DIRECTORY");
    }
    void engineProtocolAndState() {
        auto skipped =
            parseEngineResult("{\"v\":1,\"type\":\"result\",\"code\":0,\"status\":\"skipped\"}\n", 0);
        QVERIFY(skipped.ok());
        QCOMPARE(skipped.data["status"].toString(), QString("skipped"));
        QVERIFY(!parseEngineResult("garbage", 0).valid);
        QVERIFY(!parseEngineResult("{\"v\":1,\"type\":\"result\",\"code\":100}", 0).valid);
        QTemporaryDir dir;
        QVERIFY(!inspectInstallation(dir.path(), false).managed);
        QVERIFY(inspectInstallation(dir.path(), true).development);
        QDir().mkpath(dir.filePath("_cyinstall"));
        QVERIFY(inspectInstallation(dir.path(), false).repair);
        QCOMPARE(quoteRelaunchArgument("/tmp/image 日本 \"test\".png"),
                 QString("\"/tmp/image 日本 \\\"test\\\".png\""));
    }
    void sigtermAllowsUnsavedCancel() {
        QTemporaryDir dir;
        QSettings settings(dir.filePath("settings.ini"), QSettings::IniFormat);
        Window window(&settings, nullptr);
        window.document.create({100, 80}, Qt::white);
        window.refresh();
        window.show();
        installCloseSignals(&window);
        QTimer timer;
        timer.setInterval(20);
        connect(&timer, &QTimer::timeout, [] {
            for (auto *widget : QApplication::topLevelWidgets())
                if (auto *box = qobject_cast<QMessageBox *>(widget))
                    if (auto *cancel = box->button(QMessageBox::Cancel))
                        cancel->click();
        });
        timer.start();
        ::kill(getpid(), SIGTERM);
        QTest::qWait(180);
        QVERIFY(window.isVisible());
        QVERIFY(window.document.dirty);
        timer.stop();
        window.document.dirty = false;
        window.close();
    }
};
QTEST_MAIN(NativeTests)
#include "test_native.moc"
