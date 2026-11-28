#include "updater.h"
#include "language.h"
#include "version.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QUrl>
#include <cerrno>
#include <signal.h>
#include <unistd.h>
namespace cyimg {
namespace {
QJsonObject jsonFile(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 256 * 1024)
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}
QString cli(const Installation &i) { return i.root + "/_cyinstall/cyinstall"; }
QStringList args(const QStringList &operation) {
    QStringList out{"--json", "--no-elevate", "--lang", french ? "fr" : "en"};
    out.append(operation);
    return out;
}
} // namespace
Installation inspectInstallation(const QString &root, bool development) {
    Installation i;
    i.root = QFileInfo(root).canonicalFilePath();
    i.development = development;
    if (development)
        return i;
    if (!QFileInfo::exists(root + "/_cyinstall"))
        return i;
    i.repair = true;
    auto record = jsonFile(root + "/_cyinstall/app-install.json");
    const auto recorded = record["install_dir"].toString();
    const bool portable = record["portable"].toBool();
    if (record["schema_version"].toInt() != 1 || record["app_id"].toString() != "mrmybal.cyimgview" ||
        (portable ? recorded != "." : QFileInfo(recorded).canonicalFilePath() != i.root)) {
        i.error = "Invalid CyInstaller installation identity or directory";
        return i;
    }
    auto config = record["paths"].toObject()["config"].toString();
    if (portable) {
        const auto marker = jsonFile(root + "/_cyinstall/portable.json");
        if (marker["app_id"].toString() != "mrmybal.cyimgview" || marker["portable_format"].toInt() != 1 ||
            config != "UserData/config" || QFileInfo(root + "/_cyinstall").isSymLink() ||
            QFileInfo(root + "/UserData").isSymLink() || QFileInfo(root + "/" + config).isSymLink()) {
            i.error = "Invalid portable CyInstaller record";
            return i;
        }
        config = i.root + "/" + config;
    }
    if (!QDir::isAbsolutePath(config)) {
        i.error = "Invalid installation configuration path";
        return i;
    }
    i.config = config;
    auto manifest = jsonFile(root + "/_cyinstall/cyinstaller.json");
    if (manifest["app"].toObject()["id"].toString() != "mrmybal.cyimgview" ||
        !QFileInfo(cli(i)).isExecutable() || !QFileInfo(root + "/_cyinstall/cyinstall-ui").isExecutable()) {
        i.error = "Incomplete CyInstaller engine";
        return i;
    }
    i.repair = false;
    i.managed = true;
    return i;
}
EngineResult parseEngineResult(const QByteArray &bytes, int exitCode) {
    EngineResult result;
    result.code = exitCode;
    for (auto line : bytes.split('\n')) {
        auto json = QJsonDocument::fromJson(line).object();
        if (json["type"].toString() == "result")
            result.data = json;
    }
    if (result.data["v"].toInt(-1) != 1 || !result.data["code"].isDouble() ||
        result.data["code"].toInt(-999) != exitCode) {
        result.error = "CyInstaller returned an incomplete or inconsistent result";
        return result;
    }
    result.valid = true;
    result.error = result.data["message"].toString();
    return result;
}
EngineResult startupCheck(const Installation &i) {
    QProcess p;
    p.setWorkingDirectory(i.root + "/_cyinstall");
    p.start(cli(i), args({"startup"}));
    if (!p.waitForStarted(5000))
        return {-1, false, {}, p.errorString()};
    if (!p.waitForFinished(30000)) {
        p.kill();
        p.waitForFinished(5000);
        return {-1, false, {}, "CyInstaller startup timed out"};
    }
    return parseEngineResult(p.readAllStandardOutput(),
                             p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1);
}
QString quoteRelaunchArgument(QString text) {
    QString out = "\"";
    int slashes = 0;
    for (QChar c : text) {
        if (c == '\\') {
            slashes++;
            continue;
        }
        if (c == '"') {
            out += QString(slashes * 2 + 1, '\\');
            out += c;
        } else {
            out += QString(slashes, '\\');
            out += c;
        }
        slashes = 0;
    }
    out += QString(slashes * 2, '\\');
    out += '"';
    return out;
}

bool launchEngineWindow(const Installation &i, bool startup, const QString &image, qint64 *pid) {
    if (!i.managed)
        return false;
    QStringList arguments{"--lang", french ? "fr" : "en"};
    if (startup)
        arguments << "startup";
    else
        arguments << "update" << "ui";
    arguments << "--wait-pid" << QString::number(getpid()) << "--relaunch";
    if (!image.isEmpty())
        arguments << "--relaunch-args" << quoteRelaunchArgument(image);
    return QProcess::startDetached(i.root + "/_cyinstall/cyinstall-ui", arguments, i.root + "/_cyinstall",
                                   pid);
}
Updater::Updater(Installation i, QSettings *settings, QObject *parent)
    : QObject(parent), m_install(std::move(i)), m_settings(settings) {
    m_deadline.setSingleShot(true);
    m_deadline.setInterval(180000);
    m_schedule.setInterval(3600000);
    connect(&m_schedule, &QTimer::timeout, this, [this] { check(false); });
    connect(&m_deadline, &QTimer::timeout, this, [this] {
        m_process.kill();
        finish(-1, L("CyInstaller timed out.", "Délai CyInstaller dépassé."));
    });
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] {
        m_output += m_process.readAllStandardOutput();
        if (m_output.size() > 4 * 1024 * 1024) {
            m_process.kill();
            finish(-1, L("CyInstaller response is too large.", "Réponse CyInstaller trop volumineuse."));
        }
    });
    connect(&m_process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus status) {
                finish(status == QProcess::NormalExit ? code : -1);
            });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(-1, m_process.errorString());
    });
}
Updater::~Updater() {
    m_completion = {};
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(5000);
    }
}
void Updater::run(QStringList operation, std::function<void(EngineResult)> completion) {
    if (busy() || windowRunning()) {
        emit message(L("CyInstaller is already busy.", "CyInstaller est déjà occupé."), false);
        return;
    }
    m_output.clear();
    m_completion = std::move(completion);
    m_process.setWorkingDirectory(m_install.root + "/_cyinstall");
    m_process.start(cli(m_install), args(operation));
    m_deadline.start();
}
void Updater::finish(int code, QString error) {
    if (!m_completion)
        return;
    m_deadline.stop();
    m_output += m_process.readAllStandardOutput();
    auto result = error.isEmpty() ? parseEngineResult(m_output, code) : EngineResult{code, false, {}, error};
    auto callback = std::move(m_completion);
    m_completion = {};
    callback(result);
}
void Updater::initialize(const QString &from) {
    m_updatedFrom = from;
    if (!m_install.managed) {
        emit automaticChanged(false);
        if (m_install.repair)
            emit message(L("CyInstaller needs repair. The viewer remains usable.",
                           "CyInstaller doit être réparé. La visionneuse reste utilisable."),
                         true);
        return;
    }
    preferences();
}
void Updater::preferences() {
    run({"config", "get", "auto_check"}, [this](EngineResult result) {
        if (!result.ok()) {
            emit message(result.error, true);
            return;
        }
        if (!m_settings->value("cyinstaller/preferences_migrated", false).toBool()) {
            bool legacy = m_settings->value("update/auto", true).toBool();
            run({"config", "set", "auto_check", legacy ? "true" : "false"},
                [this, legacy](EngineResult saved) {
                    if (!saved.ok()) {
                        emit message(saved.error, true);
                        return;
                    }
                    m_settings->setValue("cyinstaller/preferences_migrated", 1);
                    m_automatic = legacy;
                    emit automaticChanged(legacy);
                    confirm();
                });
        } else {
            m_automatic = result.data["value"].toBool(true);
            emit automaticChanged(m_automatic);
            confirm();
        }
    });
}
void Updater::confirm() {
    run({"confirm"}, [this](EngineResult result) {
        if (!result.ok()) {
            emit message(result.error, true);
            return;
        }
        m_initialized = true;
        m_settings->sync();
        if (!m_updatedFrom.isEmpty()) {
            m_settings->setValue("cyinstaller/last_updated_from", m_updatedFrom);
            m_settings->remove("cyinstaller/resume_path");
            m_settings->sync();
            emit message(L("Updated to ", "Mise à jour vers ") + QCoreApplication::applicationVersion(),
                         false);
        }
        if (m_automatic) {
            m_schedule.start();
            QTimer::singleShot(4000, this, [this] { check(false); });
        }
    });
}
bool Updater::windowRunning() {
    if (m_windowPid && ::kill(pid_t(m_windowPid), 0) != 0 && errno == ESRCH)
        m_windowPid = 0;
    return m_windowPid != 0;
}
bool Updater::open(const QString &image) {
    if (!m_install.managed) {
        emit setupRequested();
        return false;
    }
    if (busy() || windowRunning()) {
        emit message(L("CyInstaller is already open.", "CyInstaller est déjà ouvert."), false);
        return false;
    }
    if (!launchEngineWindow(m_install, false, image, &m_windowPid)) {
        emit message(L("Cannot start the installed CyInstaller window.",
                       "Impossible de lancer la fenêtre CyInstaller installée."),
                     true);
        return false;
    }
    return true;
}
void Updater::check(bool manual) {
    if (!m_install.managed) {
        if (manual)
            emit setupRequested();
        return;
    }
    if (!m_initialized || busy() || windowRunning())
        return;
    run(manual ? QStringList{"check"} : QStringList{"check", "--auto"}, [this, manual](EngineResult result) {
        if (!result.valid || (!result.ok() && !result.available())) {
            if (manual)
                emit message(result.error, true);
            return;
        }
        QString version = result.data["latest_version"].toString();
        if (result.available()) {
            emit available(version);
            QString text = L("Update available: ", "Mise à jour disponible : ") + version;
            if (result.data["offline"].toBool() || result.data["cached"].toBool())
                text += L(" (cached)", " (cache)");
            emit message(text, false);
        } else if (manual) {
            QString status = result.data["status"].toString();
            if (status == "skipped")
                emit available(version);
            else if (result.data["offline"].toBool() || result.data["cached"].toBool())
                emit message(L("Offline or cached update information.",
                               "Informations de mise à jour hors ligne ou en cache."),
                             false);
            else if (status == "up_to_date")
                emit message(L("CyImgView is up to date.", "CyImgView est à jour."), false);
            else
                emit message(result.error, false);
        }
    });
}
void Updater::setAutomatic(bool enabled) {
    if (!m_install.managed) {
        emit setupRequested();
        return;
    }
    run({"config", "set", "auto_check", enabled ? "true" : "false"}, [this, enabled](EngineResult result) {
        if (!result.ok()) {
            emit message(result.error, true);
            emit automaticChanged(m_automatic);
            return;
        }
        m_automatic = enabled;
        m_settings->setValue("update/auto", enabled);
        emit automaticChanged(enabled);
        if (enabled)
            m_schedule.start();
        else
            m_schedule.stop();
    });
}
} // namespace cyimg
