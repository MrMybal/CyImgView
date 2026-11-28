#include "io.h"
#include "language.h"
#include "signals.h"
#include "updater.h"
#include "version.h"
#include "window.h"
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLocale>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QTranslator>
#include <iostream>
#include <sys/resource.h>
int main(int argc, char **argv) {
    using namespace cyimg;
    QStringList arguments;
    for (int i = 1; i < argc; i++)
        arguments << QString::fromLocal8Bit(argv[i]);
    if (arguments == QStringList{"--version"}) {
        std::cout << CYIMG_VERSION_STR << '\n';
        return 0;
    }
    bool worker =
        !arguments.isEmpty() && (arguments[0] == "--decode-worker" || arguments[0] == "--metadata-worker" ||
                                 arguments[0] == "--extensions-worker" || arguments[0] == "--effect-worker");
    if (worker) {
        french = qEnvironmentVariable("CYIMG_LANGUAGE", "en") == "fr";
        rlimit noCore{0, 0};
        setrlimit(RLIMIT_CORE, &noCore);
        QApplication app(argc, argv);
        QCoreApplication::setApplicationName("CyImgView");
        return runWorker(arguments);
    }
    QString filename, updatedFrom, capture, language;
    bool literal = false;
    for (int i = 0; i < arguments.size(); i++) {
        auto arg = arguments[i];
        if (!literal && arg == "--") {
            literal = true;
            continue;
        }
        if (!literal && (arg == "--cy-updated-from" || arg == "--qa-capture" || arg == "--lang")) {
            if (i + 1 >= arguments.size()) {
                std::cerr << "Missing launch argument\n";
                return 2;
            }
            auto value = arguments[++i];
            if (arg == "--cy-updated-from")
                updatedFrom = value;
            else if (arg == "--qa-capture")
                capture = value;
            else
                language = value;
        } else if (filename.isEmpty())
            filename = arg;
    }
    Installation installation;
    QString settingsFile;
    {
        QCoreApplication boot(argc, argv);
        QCoreApplication::setApplicationName("CyImgView");
        QCoreApplication::setOrganizationName("CyberAlien");
        auto root = QFileInfo(QCoreApplication::applicationFilePath()).absolutePath();
        installation = inspectInstallation(root, CYIMG_DEVELOPMENT_BUILD != 0);
        QString config =
            installation.config.isEmpty()
                ? QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/CyImgView"
                : installation.config;
        QDir().mkpath(config);
        settingsFile = config + "/settings.ini";
        QSettings settings(settingsFile, QSettings::IniFormat);
        QString selected = language.isEmpty()
                               ? settings
                                     .value("settings/language",
                                            QLocale::system().language() == QLocale::French ? "fr" : "en")
                                     .toString()
                               : language;
        french = selected == "fr";
        if (installation.managed) {
            auto result = startupCheck(installation);
            if (result.valid && result.code == 103) {
                if (launchEngineWindow(installation, true, filename))
                    return 0;
                installation.error = "Cannot start CyInstaller recovery";
                installation.managed = false;
                installation.repair = true;
            } else if (!result.ok()) {
                installation.error = result.error;
                installation.managed = false;
                installation.repair = true;
            }
        }
        if (!updatedFrom.isEmpty()) {
            QString resume = settings.value("cyinstaller/resume_path").toString();
            if (QFileInfo::exists(resume))
                filename = resume;
        }
    }
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("CyImgView");
    QCoreApplication::setOrganizationName("CyberAlien");
    QCoreApplication::setApplicationVersion(CYIMG_VERSION_STR);
    QTranslator qtTranslation;
    if (french) {
        bool translated =
            qtTranslation.load(QCoreApplication::applicationDirPath() + "/translations/qtbase_fr.qm");
        if (!translated)
            translated =
                qtTranslation.load(QLibraryInfo::path(QLibraryInfo::TranslationsPath) + "/qtbase_fr.qm");
        if (translated)
            app.installTranslator(&qtTranslation);
    }
    QSettings settings(settingsFile, QSettings::IniFormat);
    if (!language.isEmpty())
        settings.setValue("settings/language", language);
    Updater updater(installation, &settings);
    Window window(&settings, &updater);
    installCloseSignals(&window);
    window.show();
    QTimer::singleShot(0, &window, [&] {
        updater.initialize(updatedFrom);
        if (!filename.isEmpty())
            window.openFile(filename, false);
    });
    if (!capture.isEmpty())
        QTimer::singleShot(700, &window, [&] {
            window.qaCapture(capture);
            app.quit();
        });
    return app.exec();
}
