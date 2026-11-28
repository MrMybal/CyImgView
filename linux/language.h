#pragma once
#include <QFile>
#include <QString>
#include <map>
#include <string>
namespace cyimg {
inline bool french = false;
inline QString L(const char *english, const char *francais) {
    return QString::fromUtf8(french ? francais : english);
}
// The bundled plugins share the application's existing translation keys. The
// immutable maps keep wchar_t pointers stable for the duration of native calls.
inline const wchar_t *translated(const char *key, const wchar_t *fallback) {
    if (!key)
        return fallback;
    using Table = std::map<std::string, std::wstring>;
    static const auto tables = [] {
        std::pair<Table, Table> result;
        for (bool fr : {false, true}) {
            auto &table = fr ? result.second : result.first;
            for (const auto *part : {"core", "core2", "ui", "viewer", "document", "develop", "editapi",
                                     "editplugins", "metadata", "manual", "cyupdate", "openwith",
                                     "pluginnames", "plugins1", "plugins2", "gpu"}) {
                QFile file(QString(":/lang/%1.%2.lang").arg(part, fr ? "fr" : "en"));
                if (!file.open(QIODevice::ReadOnly))
                    continue;
                for (auto line : QString::fromUtf8(file.readAll()).split('\n')) {
                    int separator = line.indexOf('=');
                    if (separator < 0 || line.startsWith('#') || line.startsWith('@'))
                        continue;
                    table.insert_or_assign(
                        line.left(separator).trimmed().toStdString(),
                        line.mid(separator + 1).trimmed().replace("\\n", "\n").toStdWString());
                }
            }
        }
        return result;
    }();
    const auto &table = french ? tables.second : tables.first;
    auto value = table.find(key);
    return value == table.end() ? fallback : value->second.c_str();
}
} // namespace cyimg
