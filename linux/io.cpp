#include "io.h"
#include "cyimg_edit_plugin.h"
#include "cyimg_metadata_plugin.h"
#include "cyimg_plugin.h"
#include "language.h"
#include <QApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonDocument>
#include <QLibrary>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QUuid>
#include <algorithm>
#include <cmath>
#include <memory>

struct CyImgContext {
    QImage image;
    QVector<QImage> frames;
    QVector<int> delays;
    QString format, error;
    int orientation = 1;
};
namespace cyimg {
namespace {
QString string(const wchar_t *s) { return s ? QString::fromWCharArray(s) : QString(); }
QString plugins() {
    return qEnvironmentVariable("CYIMG_PLUGIN_DIRECTORY",
                                QCoreApplication::applicationDirPath() + "/plugins");
}
QJsonObject failure(const QString &message) { return {{"ok", false}, {"error", message}}; }
QStringList libraries() {
    QStringList out;
    QDir dir(plugins());
    for (auto name : dir.entryList({"*.so"}, QDir::Files))
        out << dir.absoluteFilePath(name);
    return out;
}
CyImgEditHost effectHost() {
    CyImgEditHost host{};
    host.api_version = 1;
    host.struct_size = offsetof(CyImgEditHost, doc_size);
    host.translate = [](CyImgEditCtx *, const char *key, const wchar_t *fallback) {
        return translated(key, fallback);
    };
    host.is_cancelled = [](CyImgEditCtx *) -> int { return 0; };
    return host;
}
QJsonObject catalog() {
    QJsonArray effects, decoders, metadata;
    auto host = effectHost();
    for (auto filename : libraries()) {
        QLibrary library(filename);
        if (!library.load())
            continue;
        auto image = reinterpret_cast<CyImgGetPluginFn>(library.resolve(CYIMG_PLUGIN_ENTRY));
        if (image) {
            auto *p = image();
            if (p && p->api_version == 1)
                decoders.append(QJsonObject{{"name", string(p->name)},
                                            {"extensions", string(p->extensions)},
                                            {"file", QFileInfo(filename).fileName()}});
        }
        auto meta = reinterpret_cast<CyImgGetMetadataPluginFn>(library.resolve(CYIMG_METADATA_ENTRY));
        if (meta) {
            auto *p = meta();
            if (p && p->api_version == 1)
                metadata.append(
                    QJsonObject{{"name", string(p->name)}, {"id", string(p->id)}, {"write", bool(p->write)}});
        }
        auto edit = reinterpret_cast<CyImgGetEditPluginFn>(library.resolve(CYIMG_EDIT_PLUGIN_ENTRY));
        if (!edit)
            continue;
        auto *p = edit(&host);
        if (!p || p->api_version != 1 || p->struct_size < sizeof(CyImgEditPlugin))
            continue;
        auto add = [&](const char *kind, const char *id, const char *key, const wchar_t *name,
                       const CyImgParam *params, uint32_t count) {
            QJsonArray settings;
            for (uint32_t i = 0; i < std::min(count, 256u); i++) {
                auto &v = params[i];
                settings.append(QJsonObject{
                    {"name", string(translated(v.key, v.name))},
                    {"type", int(v.type)},
                    {"min", v.min},
                    {"max", v.max},
                    {"default", v.def},
                    {"step", v.step},
                    {"visible_if", int(v.visible_if)},
                    {"visible_value", v.visible_value},
                    {"choices", string(translated(v.key ? (std::string(v.key) + ".choices").c_str() : nullptr,
                                                  v.choices))}});
            }
            effects.append(QJsonObject{
                {"id", "native:" + QFileInfo(filename).fileName() + ":" + kind + ":" + QString::fromUtf8(id)},
                {"name", string(translated(key, name))},
                {"plugin", string(translated(p->key, p->name))},
                {"params", settings}});
        };
        for (uint32_t i = 0; i < std::min(p->effect_count, 256u); i++) {
            auto *e = p->effects[i];
            if (e && e->struct_size >= sizeof(CyImgEffect) && e->process)
                add("effect", e->id, e->key, e->name, e->params, e->param_count);
        }
        for (uint32_t i = 0; i < std::min(p->mode_count, 256u); i++) {
            auto *m = p->modes[i];
            if (m && m->struct_size >= sizeof(CyImgMode) && m->process)
                add("mode", m->id, m->key, m->name, m->controls, m->control_count);
        }
    }
    return {{"ok", true}, {"effects", effects}, {"decoders", decoders}, {"metadata", metadata}};
}
QJsonObject executeEffect(const QJsonObject &request) {
    QString id = request["id"].toString(), filename = id.section(':', 1, 1), kind = id.section(':', 2, 2),
            name = id.section(':', 3);
    if (!id.startsWith("native:") || QFileInfo(filename).fileName() != filename || !filename.endsWith(".so"))
        return failure("Invalid native extension identity");
    QLibrary library(plugins() + "/" + filename);
    if (!library.load())
        return failure(library.errorString());
    auto entry = reinterpret_cast<CyImgGetEditPluginFn>(library.resolve(CYIMG_EDIT_PLUGIN_ENTRY));
    if (!entry)
        return failure("No edit provider");
    auto host = effectHost();
    auto *plugin = entry(&host);
    if (!plugin || plugin->api_version != 1 || plugin->struct_size < sizeof(CyImgEditPlugin))
        return failure("Unsupported native edit provider");
    if (request.contains("button") && kind == "mode") {
        for (uint32_t i = 0; i < std::min(plugin->mode_count, 256u); ++i) {
            auto *mode = plugin->modes[i];
            if (!mode || QString::fromUtf8(mode->id) != name || !mode->on_button || mode->control_count > 256)
                continue;
            const int button = request["button"].toInt(-1);
            if (button < 0 || button >= int(mode->control_count) ||
                mode->controls[button].type != CYIMG_PARAM_BUTTON)
                return failure("Invalid mode control");
            QVector<double> values;
            auto input = request["values"].toArray();
            for (uint32_t j = 0; j < mode->control_count; ++j)
                values << input.at(j).toDouble(mode->controls[j].def);
            mode->on_button(&host, nullptr, uint32_t(button), values.data());
            QJsonArray output;
            for (double v : values)
                output << v;
            return {{"ok", true}, {"values", output}};
        }
        return failure("Unknown mode control");
    }
    QImage source(request["source"].toString());
    source = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (source.isNull())
        return failure("Invalid effect input");
    QImage output = source.copy();
    auto settings = request["values"].toArray();
    QVector<double> values;
    for (auto value : settings)
        values.append(value.toDouble());
    auto run = [&](auto *effect, const CyImgParam *params, uint32_t count) {
        if (count > 256)
            return CYIMG_E_FAIL;
        while (values.size() < int(count))
            values.append(params[values.size()].def);
        for (int i = 0; i < int(count); i++)
            if (!std::isfinite(values[i]))
                return CYIMG_E_FAIL;
        CyImgImage image{sizeof(image),
                         output.bits(),
                         source.constBits(),
                         uint32_t(source.width()),
                         uint32_t(source.height()),
                         uint32_t(output.bytesPerLine()),
                         {0, 0, uint32_t(source.width()), uint32_t(source.height())},
                         1,
                         uint32_t(source.width()),
                         uint32_t(source.height())};
        return effect->process(&host, nullptr, &image, values.constData());
    };
    int code = CYIMG_E_FAIL;
    if (kind == "effect")
        for (uint32_t i = 0; i < std::min(plugin->effect_count, 256u); i++) {
            auto *e = plugin->effects[i];
            if (e && QString::fromUtf8(e->id) == name) {
                code = run(e, e->params, e->param_count);
                break;
            }
        }
    else if (kind == "mode")
        for (uint32_t i = 0; i < std::min(plugin->mode_count, 256u); i++) {
            auto *m = plugin->modes[i];
            if (m && QString::fromUtf8(m->id) == name) {
                code = run(m, m->controls, m->control_count);
                break;
            }
        }
    if (code != CYIMG_OK)
        return failure("Native effect failed; original pixels were preserved");
    if (!output.save(request["output"].toString(), "PNG"))
        return failure("Cannot save native effect result");
    return {{"ok", true}};
}
QJsonObject metaInProcess(const QString &path, const QJsonArray *edits = nullptr) {
    if (edits) {
        // Authorize the complete batch from a fresh successful snapshot before
        // any writer touches the private copy. Never silently ignore a provider.
        auto snapshot = metaInProcess(path);
        if (!snapshot["ok"].toBool())
            return snapshot;
        for (auto value : *edits) {
            auto edit = value.toObject();
            bool writable = false;
            for (auto provider : snapshot["providers"].toArray()) {
                auto p = provider.toObject();
                if (p["id"] == edit["provider"] && p["write"].toBool())
                    writable = true;
            }
            if (!writable)
                return failure("No matching metadata writer: " + edit["provider"].toString());
            int operation = edit["operation"].toInt(-1);
            if (operation != CYMETA_ADD && operation != CYMETA_SET && operation != CYMETA_DELETE)
                return failure("Invalid metadata operation");
            bool allowed = false;
            if (operation == CYMETA_ADD) {
                for (auto group : snapshot["groups"].toArray())
                    if (group.toObject()["provider"] == edit["provider"])
                        allowed = true;
            } else {
                for (auto field : snapshot["fields"].toArray()) {
                    auto f = field.toObject();
                    if (f["provider"] == edit["provider"] && f["key"] == edit["key"] &&
                        f["occurrence"].toInt() == edit["occurrence"].toInt() &&
                        (f["flags"].toInt() & CYMETA_EDITABLE))
                        allowed = true;
                }
            }
            if (!allowed)
                return failure("Metadata field is read-only or absent: " + edit["key"].toString());
        }
    }
    QJsonArray fields, groups, providers;
    QStringList errors;
    bool handled = false;
    struct Context {
        QJsonArray *fields, *groups;
        QString provider, error;
    };
    CyImgMetadataHost host{1,
                           sizeof(host),
                           [](void *c, const CyImgMetadataField *f) -> int {
                               auto *ctx = static_cast<Context *>(c);
                               if (!f || f->struct_size < sizeof(CyImgMetadataField) ||
                                   ctx->fields->size() >= 50000) {
                                   ctx->error = "Invalid or excessive metadata fields";
                                   return 0;
                               }
                               ctx->fields->append(QJsonObject{{"key", string(f->key)},
                                                               {"label", string(f->label)},
                                                               {"group", string(f->group)},
                                                               {"type", string(f->type)},
                                                               {"value", string(f->value)},
                                                               {"description", string(f->description)},
                                                               {"occurrence", int(f->occurrence)},
                                                               {"flags", int(f->flags)},
                                                               {"provider", ctx->provider}});
                               return 1;
                           },
                           [](void *c, const wchar_t *g) {
                               auto *ctx = static_cast<Context *>(c);
                               auto value = QJsonObject{{"provider", ctx->provider}, {"name", string(g)}};
                               if (!ctx->groups->contains(value))
                                   ctx->groups->append(value);
                           },
                           [](void *c, const wchar_t *e) { static_cast<Context *>(c)->error = string(e); },
                           [](void *) -> int { return 0; }};
    for (const auto &filename : libraries()) {
        QLibrary library(filename);
        if (!library.load())
            continue;
        auto entry = reinterpret_cast<CyImgGetMetadataPluginFn>(library.resolve(CYIMG_METADATA_ENTRY));
        if (!entry)
            continue;
        auto *p = entry();
        if (!p || p->api_version != 1 || p->struct_size < sizeof(CyImgMetadataPlugin) || !p->read)
            continue;
        QString id = string(p->id);
        providers.append(QJsonObject{{"id", id},
                                     {"name", string(p->name)},
                                     {"version", string(p->version)},
                                     {"write", bool(p->write)}});
        Context context{&fields, &groups, id, {}};
        auto wpath = path.toStdWString();
        if (edits) {
            QVector<QJsonObject> selected;
            for (auto value : *edits)
                if (value.toObject()["provider"].toString() == id)
                    selected.append(value.toObject());
            if (selected.isEmpty())
                continue;
            if (!p->write)
                return failure("Provider is read-only: " + id);
            std::vector<std::wstring> keys, types, values;
            for (auto value : selected) {
                keys.push_back(value["key"].toString().toStdWString());
                types.push_back(value["type"].toString().toStdWString());
                values.push_back(value["value"].toString().toStdWString());
            }
            QVector<CyImgMetadataEdit> requests;
            for (int i = 0; i < selected.size(); i++)
                requests.append({sizeof(CyImgMetadataEdit), keys[i].c_str(), types[i].c_str(),
                                 values[i].c_str(), quint32(selected[i]["occurrence"].toInt()),
                                 quint32(selected[i]["operation"].toInt())});
            int code =
                p->write(&host, &context, wpath.c_str(), requests.constData(), size_t(requests.size()));
            if (code != CYMETA_OK)
                return failure(context.error.isEmpty() ? "Metadata write failed" : context.error);
            handled = true;
        } else {
            int fieldStart = fields.size(), groupStart = groups.size();
            int code = p->read(&host, &context, wpath.c_str());
            if (code == CYMETA_OK && context.error.isEmpty()) {
                handled = true;
                for (int i = fieldStart; i < fields.size(); i++) {
                    auto field = fields[i].toObject();
                    auto flags = field["flags"].toInt();
                    if (!p->write || (flags & CYMETA_STRUCTURAL))
                        field["flags"] = int(flags & ~CYMETA_EDITABLE);
                    fields[i] = field;
                }
                if (!p->write)
                    while (groups.size() > groupStart)
                        groups.removeLast();
            } else {
                while (fields.size() > fieldStart)
                    fields.removeLast();
                while (groups.size() > groupStart)
                    groups.removeLast();
                if (code != CYMETA_UNSUPPORTED || !context.error.isEmpty())
                    errors.append(context.error.isEmpty() ? "Metadata read failed: " + id : context.error);
            }
        }
    }
    if (edits && !handled && !edits->isEmpty())
        return failure("No matching metadata writer");
    return {{"ok", handled || !edits},
            {"fields", fields},
            {"groups", groups},
            {"providers", providers},
            {"warnings", errors.join("\n")}};
}
Decoded directDecode(const QString &path) {
    Decoded result;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QImageReader::setAllocationLimit(512);
    result.image = reader.read();
    result.format = QString::fromLatin1(reader.format()).toUpper();
    if (!result.image.isNull()) {
        quint64 budget = quint64(result.image.width()) * result.image.height();
        result.frames.append(result.image);
        result.delays.append(std::max(20, reader.nextImageDelay()));
        if (reader.supportsAnimation())
            for (int i = 1; i < 256 && reader.canRead(); i++) {
                auto frame = reader.read();
                if (frame.isNull())
                    break;
                budget += quint64(frame.width()) * frame.height();
                if (budget > 120000000)
                    break;
                result.frames.append(frame);
                result.delays.append(std::max(20, reader.nextImageDelay()));
            }
        return result;
    }
    for (auto filename : libraries()) {
        QLibrary library(filename);
        if (!library.load())
            continue;
        auto entry = reinterpret_cast<CyImgGetPluginFn>(library.resolve(CYIMG_PLUGIN_ENTRY));
        if (!entry)
            continue;
        auto *p = entry();
        if (!p || p->api_version != 1 || !p->decode)
            continue;
        auto extensions = string(p->extensions).split(';');
        if (!extensions.contains(QFileInfo(path).suffix(), Qt::CaseInsensitive))
            continue;
        CyImgContext ctx;
        CyImgHost host{};
        host.api_version = 1;
        host.struct_size = sizeof(host);
        host.target_size = [](CyImgContext *) -> uint32_t { return 0; };
        host.is_cancelled = [](CyImgContext *) -> int { return 0; };
        host.alloc_bgra = [](CyImgContext *c, uint32_t w, uint32_t h, int, uint32_t *stride) -> uint8_t * {
            if (!w || !h || w > 16384 || h > 16384 || quint64(w) * h > 120000000)
                return nullptr;
            c->image = QImage(int(w), int(h), QImage::Format_ARGB32_Premultiplied);
            if (c->image.isNull())
                return nullptr;
            *stride = uint32_t(c->image.bytesPerLine());
            return c->image.bits();
        };
        host.decode_encoded = [](CyImgContext *c, const void *data, size_t size) -> int {
            if (size > 512 * 1024 * 1024)
                return CYIMG_E_FAIL;
            c->image = QImage::fromData(static_cast<const uchar *>(data), int(size));
            return c->image.isNull() ? CYIMG_E_UNSUPPORTED : CYIMG_OK;
        };
        host.set_orientation = [](CyImgContext *c, uint32_t n) { c->orientation = int(n); };
        host.set_format = [](CyImgContext *c, const wchar_t *s) { c->format = string(s); };
        host.set_info = [](CyImgContext *, const wchar_t *, const wchar_t *) {};
        host.quality = [](CyImgContext *) -> uint32_t { return 1; };
        host.set_refinable = [](CyImgContext *) {};
        host.set_error = [](CyImgContext *c, const wchar_t *s) { c->error = string(s); };
        host.translate = [](CyImgContext *, const char *, const wchar_t *fallback) { return fallback; };
        auto wpath = path.toStdWString();
        int code = p->decode(&host, &ctx, wpath.c_str());
        if (code == CYIMG_OK && !ctx.image.isNull()) {
            result.image = ctx.image;
            result.format = ctx.format.isEmpty() ? string(p->name) : ctx.format;
            if (ctx.orientation == 3)
                result.image = result.image.transformed(QTransform().rotate(180));
            else if (ctx.orientation == 6)
                result.image = result.image.transformed(QTransform().rotate(90));
            else if (ctx.orientation == 8)
                result.image = result.image.transformed(QTransform().rotate(-90));
            return result;
        }
        if (!ctx.error.isEmpty())
            result.error = ctx.error;
    }
    if (result.error.isEmpty())
        result.error = reader.errorString();
    return result;
}
} // namespace
QByteArray fileHash(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f))
        return {};
    return h.result();
}
QJsonObject workerRequest(const QStringList &arguments, int timeout) {
    QProcess process;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("QT_QPA_PLATFORM", "offscreen");
    env.insert("CYIMG_LANGUAGE", french ? "fr" : "en");
    process.setProcessEnvironment(env);
    process.setProgram(QCoreApplication::applicationDirPath() + "/CyImgView");
    process.setArguments(arguments);
    process.start();
    if (!process.waitForStarted(5000))
        return failure(process.errorString());
    if (!process.waitForFinished(timeout)) {
        process.kill();
        process.waitForFinished(5000);
        return failure("Image/provider operation timed out");
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return failure("The image or metadata provider failed; the document was preserved.");
    auto output = process.readAllStandardOutput();
    if (output.size() > 32 * 1024 * 1024)
        return failure("Metadata response exceeds the limit");
    QJsonParseError error;
    auto json = QJsonDocument::fromJson(output, &error);
    if (error.error != QJsonParseError::NoError || !json.isObject())
        return failure("Invalid provider response");
    return json.object();
}
Decoded loadIsolated(const QString &path) {
    Decoded result;
    QTemporaryDir directory;
    if (!directory.isValid()) {
        result.error = "Cannot create image workspace";
        return result;
    }
    auto data = workerRequest({"--decode-worker", path, directory.path()});
    if (!data["ok"].toBool()) {
        result.error = data["error"].toString();
        return result;
    }
    result.format = data["format"].toString();
    auto frames = data["frames"].toArray();
    for (auto value : frames) {
        auto f = value.toObject();
        QString name = f["file"].toString();
        if (QFileInfo(name).fileName() != name) {
            result.error = "Invalid image worker filename";
            return result;
        }
        QImage image(directory.filePath(name));
        if (image.isNull()) {
            result.error = "Cannot read decoded frame";
            return result;
        }
        result.frames.append(image);
        result.delays.append(f["delay"].toInt(100));
    }
    if (result.frames.isEmpty()) {
        result.error = "No decoded image";
        return result;
    }
    result.image = result.frames[0];
    return result;
}
QJsonObject metadataRead(const QString &path) {
    auto data = workerRequest({"--metadata-worker", path});
    if (!data["ok"].toBool())
        return data;
    auto fields = data["fields"].toArray();
    QFileInfo info(path);
    const QPair<QString, QString> values[] = {
        {"File.Name", info.fileName()},
        {"File.Path", info.absoluteFilePath()},
        {"File.Size", QString::number(info.size())},
        {"File.ModifiedUtc", info.lastModified().toUTC().toString(Qt::ISODateWithMs)}};
    for (auto value : values)
        fields.prepend(QJsonObject{{"key", value.first},
                                   {"label", value.first},
                                   {"group", "File"},
                                   {"type", "String"},
                                   {"value", value.second},
                                   {"flags", int(CYMETA_STRUCTURAL)},
                                   {"occurrence", 0},
                                   {"provider", "filesystem"}});
    data["fields"] = fields;
    return data;
}
QJsonObject extensionCatalog() { return workerRequest({"--extensions-worker"}); }
QVector<double> nativeModeButton(const QString &id, int button, const QVector<double> &values,
                                 QString &error) {
    QTemporaryDir directory;
    QFile file(directory.filePath("button.json"));
    if (!directory.isValid() || !file.open(QIODevice::WriteOnly)) {
        error = "Cannot stage mode control";
        return {};
    }
    QJsonArray input;
    for (double v : values)
        input << v;
    file.write(QJsonDocument(QJsonObject{{"id", id}, {"button", button}, {"values", input}}).toJson());
    file.close();
    auto response = workerRequest({"--effect-worker", file.fileName()}, 5000);
    if (!response["ok"].toBool()) {
        error = response["error"].toString();
        return {};
    }
    QVector<double> result;
    for (auto v : response["values"].toArray())
        result << v.toDouble();
    return result;
}
QImage nativeEffect(QImage source, const QString &id, const QVector<double> &values, QString &error,
                    int timeout) {
    QTemporaryDir dir;
    if (!dir.isValid()) {
        error = "Cannot create effect workspace";
        return {};
    }
    QString input = dir.filePath("source.png"), output = dir.filePath("result.png"),
            request = dir.filePath("request.json");
    if (!source.save(input, "PNG")) {
        error = "Cannot stage effect source";
        return {};
    }
    QJsonArray settings;
    for (double value : values)
        settings.append(value);
    QFile file(request);
    if (!file.open(QIODevice::WriteOnly)) {
        error = file.errorString();
        return {};
    }
    file.write(
        QJsonDocument(QJsonObject{{"id", id}, {"values", settings}, {"source", input}, {"output", output}})
            .toJson());
    file.close();
    auto result = workerRequest({"--effect-worker", request}, timeout);
    if (!result["ok"].toBool()) {
        error = result["error"].toString();
        return {};
    }
    QImage image(output);
    if (image.size() != source.size()) {
        error = "Invalid native effect output dimensions";
        return {};
    }
    return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}
bool metadataSave(const QString &source, const QString &destination, const QJsonArray &edits,
                  const QByteArray &expected, QString &error) {
    if (expected.isEmpty() || fileHash(source) != expected) {
        error = "The source changed on disk. Reopen metadata before saving.";
        return false;
    }
    QTemporaryDir directory;
    if (!directory.isValid()) {
        error = "Cannot create metadata workspace";
        return false;
    }
    QString copy = directory.filePath("working." + QFileInfo(source).suffix());
    if (!QFile::copy(source, copy)) {
        error = "Cannot create private metadata copy";
        return false;
    }
    QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner);
    QFile request(directory.filePath("edits.json"));
    if (!request.open(QIODevice::WriteOnly)) {
        error = request.errorString();
        return false;
    }
    request.write(QJsonDocument(edits).toJson(QJsonDocument::Compact));
    request.close();
    auto result = workerRequest({"--metadata-worker", copy, request.fileName()});
    if (!result["ok"].toBool()) {
        error = result["error"].toString();
        return false;
    }
    if (fileHash(source) != expected) {
        error = "The source changed while metadata was being written.";
        return false;
    }
    if (QFileInfo(source).absoluteFilePath() == QFileInfo(destination).absoluteFilePath()) {
        QString backup = source + ".metadata-backup-" +
                         QDateTime::currentDateTimeUtc().toString("yyyyMMdd-hhmmss") + "-" +
                         QUuid::createUuid().toString(QUuid::Id128).left(8);
        if (!QFile::copy(source, backup)) {
            error = "Cannot preserve original backup";
            return false;
        }
    }
    QFile input(copy);
    QSaveFile output(destination);
    if (!input.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly)) {
        error = "Cannot open metadata destination";
        return false;
    }
    while (!input.atEnd()) {
        auto bytes = input.read(1 << 20);
        if (bytes.isEmpty() && input.error() != QFile::NoError) {
            error = input.errorString();
            return false;
        }
        if (output.write(bytes) != bytes.size()) {
            error = output.errorString();
            return false;
        }
    }
    output.setPermissions(QFileInfo(source).permissions());
    if (!output.commit()) {
        error = output.errorString();
        return false;
    }
    return true;
}
QStringList supportedExtensions() {
    QStringList out = {"cyimg", "cr2", "cr3", "nef", "arw", "dng", "orf", "raf", "rw2", "pef", "srw"};
    for (auto format : QImageReader::supportedImageFormats())
        out << QString::fromLatin1(format);
    return out;
}
int runWorker(const QStringList &args) {
    QJsonObject result;
    if (args[0] == "--extensions-worker" && args.size() == 1)
        result = catalog();
    else if (args[0] == "--effect-worker" && args.size() == 2) {
        QFile f(args[1]);
        if (!f.open(QIODevice::ReadOnly) || f.size() > 4 * 1024 * 1024)
            result = failure("Invalid effect request");
        else
            result = executeEffect(QJsonDocument::fromJson(f.readAll()).object());
    } else if (args[0] == "--decode-worker" && args.size() == 3) {
        auto decoded = directDecode(args[1]);
        if (decoded.image.isNull())
            result = failure(decoded.error);
        else {
            if (decoded.frames.isEmpty()) {
                decoded.frames = {decoded.image};
                decoded.delays = {100};
            }
            QJsonArray frames;
            for (int i = 0; i < decoded.frames.size(); i++) {
                QString name = QString::number(i) + ".png";
                if (!decoded.frames[i].save(QDir(args[2]).filePath(name), "PNG")) {
                    result = failure("Cannot write decoded frame");
                    break;
                }
                frames.append(QJsonObject{{"file", name}, {"delay", decoded.delays.value(i, 100)}});
            }
            if (result.isEmpty())
                result = {{"ok", true}, {"format", decoded.format}, {"frames", frames}};
        }
    } else if (args[0] == "--metadata-worker" && (args.size() == 2 || args.size() == 3)) {
        QJsonArray edits;
        if (args.size() == 3) {
            QFile f(args[2]);
            if (!f.open(QIODevice::ReadOnly) || f.size() > 4 * 1024 * 1024)
                result = failure("Invalid metadata edit request");
            else {
                auto json = QJsonDocument::fromJson(f.readAll());
                if (!json.isArray())
                    result = failure("Invalid metadata edits");
                else
                    edits = json.array();
            }
        }
        if (result.isEmpty())
            result = metaInProcess(args[1], args.size() == 3 ? &edits : nullptr);
    } else
        result = failure("Invalid worker arguments");
    QByteArray bytes = QJsonDocument(result).toJson(QJsonDocument::Compact);
    fwrite(bytes.constData(), 1, size_t(bytes.size()), stdout);
    fputc('\n', stdout);
    return 0;
}
} // namespace cyimg
