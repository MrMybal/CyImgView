#pragma once
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QVector>
namespace cyimg {
struct Decoded {
    QImage image;
    QVector<QImage> frames;
    QVector<int> delays;
    QString format, error;
};
Decoded loadIsolated(const QString &path);
QJsonObject workerRequest(const QStringList &arguments, int timeout = 120000);
int runWorker(const QStringList &arguments);
QStringList supportedExtensions();
QJsonObject metadataRead(const QString &path);
QJsonObject extensionCatalog();
QVector<double> nativeModeButton(const QString &id, int button, const QVector<double> &values,
                                 QString &error);
QImage nativeEffect(QImage source, const QString &id, const QVector<double> &values, QString &error,
                    int timeout = 120000);
bool metadataSave(const QString &source, const QString &destination, const QJsonArray &edits,
                  const QByteArray &sourceHash, QString &error);
QByteArray fileHash(const QString &path);
} // namespace cyimg
