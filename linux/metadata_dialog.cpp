#include "metadata_dialog.h"
#include "cyimg_metadata_plugin.h"
#include "io.h"
#include "language.h"
#include <QtConcurrent>
#include <QtWidgets>
namespace cyimg {
MetadataDialog::MetadataDialog(const QString &filename, QWidget *parent) : QDialog(parent), m_path(filename) {
    setWindowTitle(L("Metadata — ", "Métadonnées — ") + QFileInfo(filename).fileName());
    resize(1100, 740);
    auto *layout = new QVBoxLayout(this);
    auto *top = new QHBoxLayout;
    m_search = new QLineEdit;
    m_search->setPlaceholderText(L("Search all metadata…", "Rechercher dans les métadonnées…"));
    m_group = new QComboBox;
    top->addWidget(m_search, 1);
    top->addWidget(m_group);
    layout->addLayout(top);
    auto *splitter = new QSplitter;
    m_table = new QTableWidget;
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels(
        {L("Field", "Champ"), L("Value", "Valeur"), L("Group", "Groupe"), L("Provider", "Fournisseur")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->setColumnWidth(0, 280);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    splitter->addWidget(m_table);
    auto *editor = new QWidget;
    auto *fields = new QVBoxLayout(editor);
    m_detail = new QLabel;
    m_detail->setWordWrap(true);
    m_detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_value = new QPlainTextEdit;
    fields->addWidget(m_detail);
    fields->addWidget(m_value, 1);
    m_apply = new QPushButton(L("Stage field", "Préparer le champ"));
    fields->addWidget(m_apply);
    splitter->addWidget(editor);
    splitter->setSizes({760, 340});
    layout->addWidget(splitter, 1);
    auto *hint = new QLabel(
        L("Edits are staged. Saving keeps an original backup. Pixel-storage fields remain read-only.",
          "Les modifications sont préparées. L’enregistrement conserve une sauvegarde de l’original. Les "
          "champs décrivant les pixels restent en lecture seule."));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto *bottom = new QHBoxLayout;
    auto button = [&](const QString &text, auto fn) {
        auto *b = new QPushButton(text);
        bottom->addWidget(b);
        connect(b, &QPushButton::clicked, this, fn);
    };
    button(L("Add field…", "Ajouter un champ…"), [this] { add(); });
    button(L("Delete field", "Supprimer le champ"), [this] { stage(CYMETA_DELETE); });
    button(L("Reset", "Réinitialiser"), [this] {
        m_current = {};
        m_value->clear();
        m_pending = {};
        rebuild();
    });
    button(L("Export JSON…", "Exporter en JSON…"), [this] { exportJson(); });
    bottom->addStretch();
    button(L("Save a copy…", "Enregistrer une copie…"), [this] { save(true); });
    button(L("Save", "Enregistrer"), [this] { save(false); });
    button(L("Close", "Fermer"), [this] { reject(); });
    layout->addLayout(bottom);
    connect(m_search, &QLineEdit::textChanged, this, [this] { rebuild(); });
    connect(m_group, &QComboBox::currentTextChanged, this, [this] { rebuild(); });
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this] { selected(); });
    connect(m_apply, &QPushButton::clicked, this, [this] { stage(CYMETA_SET); });
    auto *find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, m_search, qOverload<>(&QLineEdit::setFocus));
    auto *shortcut = new QShortcut(QKeySequence::Save, this);
    connect(shortcut, &QShortcut::activated, this, [this] { save(false); });
    auto *help = new QShortcut(QKeySequence::HelpContents, this);
    connect(help, &QShortcut::activated, this, [] {
        auto url =
            QUrl::fromLocalFile(QCoreApplication::applicationDirPath() + "/Documentation/Documentation.html");
        url.setFragment(QString("/%1/metadata").arg(french ? "fr" : "en"));
        QDesktopServices::openUrl(url);
    });
    reload();
}
void MetadataDialog::reload() {
    m_current = {};
    m_hash = fileHash(m_path);
    m_data = metadataRead(m_path);
    m_pending = {};
    m_group->blockSignals(true);
    m_group->clear();
    m_group->addItem(L("All groups", "Tous les groupes"), QString());
    QStringList groups;
    for (auto value : m_data["fields"].toArray())
        groups << value.toObject()["group"].toString();
    groups.removeDuplicates();
    groups.sort();
    for (auto group : groups)
        m_group->addItem(group, group);
    m_group->blockSignals(false);
    rebuild();
    if (!m_data["error"].toString().isEmpty())
        QMessageBox::warning(this, windowTitle(), m_data["error"].toString());
}
void MetadataDialog::rebuild() {
    int keep = m_table->currentRow();
    m_table->blockSignals(true);
    m_table->setRowCount(0);
    QJsonArray rows = m_data["fields"].toArray();
    for (auto edit : m_pending)
        if (edit.toObject()["operation"].toInt() == CYMETA_ADD)
            rows.append(edit);
    auto same = [](QJsonObject a, QJsonObject b) {
        return a["provider"] == b["provider"] && a["key"] == b["key"] && a["occurrence"] == b["occurrence"];
    };
    for (auto value : rows) {
        auto field = value.toObject();
        bool deleted = false;
        for (auto pending : m_pending) {
            auto edit = pending.toObject();
            if (same(field, edit)) {
                field["value"] = edit["value"];
                deleted = edit["operation"].toInt() == CYMETA_DELETE;
                field["pending"] = true;
            }
        }
        if (deleted)
            continue;
        QString filter = m_search->text();
        if (!filter.isEmpty() &&
            !QString::fromUtf8(QJsonDocument(field).toJson()).contains(filter, Qt::CaseInsensitive))
            continue;
        if (!m_group->currentData().toString().isEmpty() &&
            field["group"].toString() != m_group->currentData().toString())
            continue;
        int row = m_table->rowCount();
        m_table->insertRow(row);
        QStringList columns{field["key"].toString(), field["value"].toString(), field["group"].toString(),
                            field["provider"].toString()};
        for (int i = 0; i < 4; i++) {
            auto *item = new QTableWidgetItem(columns[i]);
            if (field["pending"].toBool())
                item->setForeground(QColor("#31d1c4"));
            item->setData(Qt::UserRole, field);
            m_table->setItem(row, i, item);
        }
    }
    m_table->blockSignals(false);
    if (m_table->rowCount())
        m_table->selectRow(std::clamp(keep, 0, m_table->rowCount() - 1));
    else
        selected();
}
void MetadataDialog::selected() {
    rememberDraft();
    auto *item = m_table->item(m_table->currentRow(), 0);
    if (!item) {
        m_value->clear();
        m_value->setReadOnly(true);
        m_apply->setEnabled(false);
        m_detail->clear();
        m_current = {};
        return;
    }
    auto field = item->data(Qt::UserRole).toJsonObject();
    m_current = field;
    m_value->setPlainText(field["value"].toString());
    bool editable = field["flags"].toInt() & CYMETA_EDITABLE;
    m_value->setReadOnly(!editable);
    m_apply->setEnabled(editable);
    m_detail->setText(field["key"].toString() + "\n" + field["type"].toString() + " · " +
                      field["provider"].toString() + "\n" +
                      (editable ? L("Editable", "Modifiable") : L("Read-only", "Lecture seule")) + "\n" +
                      field["description"].toString());
}
void MetadataDialog::stage(int operation) {
    auto *item = m_table->item(m_table->currentRow(), 0);
    if (!item)
        return;
    auto field = item->data(Qt::UserRole).toJsonObject();
    if (!(field["flags"].toInt() & CYMETA_EDITABLE))
        return;
    for (int i = m_pending.size() - 1; i >= 0; i--) {
        auto other = m_pending[i].toObject();
        if (other["provider"] == field["provider"] && other["key"] == field["key"] &&
            other["occurrence"] == field["occurrence"]) {
            if (other["operation"].toInt() == CYMETA_ADD) {
                if (operation == CYMETA_DELETE) {
                    m_pending.removeAt(i);
                    rebuild();
                    return;
                }
                operation = CYMETA_ADD;
            }
            m_pending.removeAt(i);
        }
    }
    field["operation"] = operation;
    field["value"] = m_value->toPlainText();
    m_current = field;
    m_pending.append(field);
    rebuild();
}
void MetadataDialog::add() {
    auto groups = m_data["groups"].toArray();
    if (groups.isEmpty()) {
        QMessageBox::information(this, windowTitle(),
                                 L("No metadata writer supports this format.",
                                   "Aucun moteur d’écriture ne prend en charge ce format."));
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(L("Add metadata field", "Ajouter un champ de métadonnées"));
    auto *form = new QFormLayout(&dialog);
    auto *provider = new QComboBox;
    for (auto value : m_data["providers"].toArray()) {
        auto p = value.toObject();
        if (p["write"].toBool())
            provider->addItem(p["name"].toString(), p["id"].toString());
    }
    auto *key = new QLineEdit("Xmp.dc.title");
    auto *type = new QLineEdit("LangAlt");
    auto *value = new QPlainTextEdit("x-default=");
    form->addRow(L("Provider", "Fournisseur"), provider);
    form->addRow(L("Key", "Clé"), key);
    form->addRow(L("Type", "Type"), type);
    form->addRow(L("Value", "Valeur"), value);
    auto *help = new QLabel(L("Examples: Xmp.dc.title / LangAlt / x-default=Title; Exif.Image.Artist / "
                              "Ascii; Png.Text.parameters/text / PNG-UTF8.",
                              "Exemples : Xmp.dc.title / LangAlt / x-default=Titre ; Exif.Image.Artist / "
                              "Ascii ; Png.Text.parameters/text / PNG-UTF8."));
    help->setWordWrap(true);
    form->addRow(help);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || key->text().isEmpty())
        return;
    QString group = key->text().section('.', 0, 0);
    if (group == "Png")
        group = "PNG text";
    int occurrence = 0;
    auto scan = [&](const QJsonArray &fields) {
        for (auto field : fields) {
            auto f = field.toObject();
            if (f["provider"].toString() == provider->currentData().toString() && f["key"] == key->text())
                occurrence = std::max(occurrence, f["occurrence"].toInt() + 1);
        }
    };
    scan(m_data["fields"].toArray());
    scan(m_pending);
    m_pending.append(QJsonObject{{"provider", provider->currentData().toString()},
                                 {"key", key->text()},
                                 {"type", type->text()},
                                 {"value", value->toPlainText()},
                                 {"occurrence", occurrence},
                                 {"operation", int(CYMETA_ADD)},
                                 {"group", group},
                                 {"flags", int(CYMETA_EDITABLE)}});
    m_group->setCurrentIndex(0);
    m_search->clear();
    rebuild();
}
void MetadataDialog::save(bool copy) {
    rememberDraft();
    if (m_busy || m_pending.isEmpty())
        return;
    QString destination =
        copy ? QFileDialog::getSaveFileName(
                   this, L("Save metadata copy", "Enregistrer une copie des métadonnées"),
                   QFileInfo(m_path).absolutePath() + "/" + QFileInfo(m_path).completeBaseName() +
                       "-metadata." + QFileInfo(m_path).suffix())
             : m_path;
    if (destination.isEmpty())
        return;
    m_busy = true;
    setEnabled(false);
    auto *watcher = new QFutureWatcher<QString>(this);
    QString source = m_path;
    QByteArray hash = m_hash;
    auto edits = m_pending;
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, copy] {
        QString error = watcher->result();
        watcher->deleteLater();
        m_busy = false;
        setEnabled(true);
        if (!error.isEmpty())
            QMessageBox::warning(this, windowTitle(), error);
        else if (copy)
            QMessageBox::information(
                this, windowTitle(),
                L("Copy saved. Pending edits on the original are retained.",
                  "Copie enregistrée. Les modifications préparées pour l’original sont conservées."));
        else
            reload();
    });
    watcher->setFuture(QtConcurrent::run([source, destination, edits, hash] {
        QString error;
        metadataSave(source, destination, edits, hash, error);
        return error;
    }));
}
void MetadataDialog::exportJson() {
    rememberDraft();
    QString path = QFileDialog::getSaveFileName(this, L("Export metadata", "Exporter les métadonnées"),
                                                "metadata.json", "JSON (*.json)");
    if (path.isEmpty())
        return;
    auto data = m_data;
    data["pending_edits"] = m_pending;
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly) || out.write(QJsonDocument(data).toJson()) < 0 || !out.commit())
        QMessageBox::warning(this, windowTitle(), out.errorString());
}
void MetadataDialog::reject() {
    if (m_busy)
        return;
    rememberDraft();
    if (!m_pending.isEmpty() &&
        QMessageBox::question(this, windowTitle(),
                              L("Discard staged metadata changes?",
                                "Abandonner les modifications de métadonnées préparées ?")) !=
            QMessageBox::Yes)
        return;
    QDialog::reject();
}
} // namespace cyimg

namespace cyimg {
void MetadataDialog::rememberDraft() {
    if (m_current.isEmpty() || !(m_current["flags"].toInt() & CYMETA_EDITABLE) ||
        m_current["value"].toString() == m_value->toPlainText())
        return;
    auto field = m_current;
    field["value"] = m_value->toPlainText();
    int operation = CYMETA_SET;
    for (int i = m_pending.size() - 1; i >= 0; i--) {
        auto old = m_pending[i].toObject();
        if (old["provider"] == field["provider"] && old["key"] == field["key"] &&
            old["occurrence"] == field["occurrence"]) {
            if (old["operation"].toInt() == CYMETA_ADD)
                operation = CYMETA_ADD;
            m_pending.removeAt(i);
        }
    }
    field["operation"] = operation;
    m_pending.append(field);
    m_current = field;
}
} // namespace cyimg
