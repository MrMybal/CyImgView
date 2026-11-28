#pragma once
#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QSettings>
#include <QTimer>
#include <functional>
namespace cyimg {
struct Installation {
    QString root, config, error;
    bool managed = false, repair = false, development = false;
};
struct EngineResult {
    int code = -1;
    bool valid = false;
    QJsonObject data;
    QString error;
    bool ok() const { return valid && code == 0; }
    bool available() const { return valid && (code == 100 || code == 102); }
};
Installation inspectInstallation(const QString &root, bool development);
EngineResult parseEngineResult(const QByteArray &output, int code);
EngineResult startupCheck(const Installation &installation);
QString quoteRelaunchArgument(QString text);
bool launchEngineWindow(const Installation &, bool startup, const QString &image, qint64 *pid = nullptr);
class Updater : public QObject {
    Q_OBJECT
public:
    Updater(Installation installation, QSettings *settings, QObject *parent = nullptr);
    ~Updater() override;
    void initialize(const QString &updatedFrom);
    void check(bool manual = true);
    void setAutomatic(bool enabled);
    bool open(const QString &image);
    bool windowRunning();
    bool automatic() const { return m_automatic; }
    bool busy() const { return m_process.state() != QProcess::NotRunning; }
    const Installation &installation() const { return m_install; }
signals:
    void message(QString text, bool error);
    void available(QString version);
    void automaticChanged(bool enabled);
    void setupRequested();

private:
    Installation m_install;
    QSettings *m_settings;
    QProcess m_process;
    QTimer m_deadline, m_schedule;
    QByteArray m_output;
    std::function<void(EngineResult)> m_completion;
    bool m_automatic = true, m_initialized = false, m_manual = false;
    qint64 m_windowPid = 0;
    QString m_updatedFrom;
    void run(QStringList args, std::function<void(EngineResult)> completion);
    void preferences();
    void confirm();
    void finish(int code, QString error = {});
};
} // namespace cyimg
