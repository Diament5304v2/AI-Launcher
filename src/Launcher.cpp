#include "Launcher.h"
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QSpinBox>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>

namespace {
QJsonObject readObject(const QString& path, QString& error) {
    QFile file(path);
    if (!file.exists()) return {};
    if (!file.open(QIODevice::ReadOnly)) { error = file.errorString(); return {}; }
    QJsonParseError parse;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
        error = parse.errorString();
        return {};
    }
    return doc.object();
}
bool writeObject(const QString& path, const QJsonObject& object, QString& error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { error = file.errorString(); return false; }
    if (file.write(QJsonDocument(object).toJson()) < 0 || !file.commit()) {
        error = file.errorString();
        return false;
    }
    return true;
}
QLabel* label(const QString& value, const char* role = nullptr) {
    auto* l = new QLabel(value);
    l->setWordWrap(true);
    if (role) l->setProperty("role", role);
    return l;
}
QIcon glyph(const QString& name, const QColor& color = QColor("#aab0c6")) {
    static const QMap<QString, QString> paths = {
        {"instances", "M3 7l9-5 9 5-9 5-9-5zm0 0v10l9 5 9-5V7M12 12v10"},
        {"mods", "M4 4h6v4a2 2 0 1 0 4 0V4h6v6h-3a2 2 0 1 0 0 4h3v6h-6v-3a2 2 0 1 0-4 0v3H4v-6h3a2 2 0 1 0 0-4H4z"},
        {"accounts", "M12 12a4 4 0 1 0 0-8 4 4 0 0 0 0 8zm-8 9v-2a7 7 0 0 1 7-5h2a7 7 0 0 1 7 5v2"},
        {"logs", "M4 5h16v14H4zM7 9l3 3-3 3m5 0h5"},
        {"settings", "M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8zm-2-5h4l1 3 3-1 3 3-1 3 2 1-2 2 1 3-3 3-3-1-1 3h-4l-1-3-3 1-3-3 1-3-2-2 2-1-1-3 3-3 3 1z"},
        {"plus", "M12 4v16M4 12h16"},
        {"edit", "M4 20l5-1 11-11-4-4L5 15zM13 7l4 4"},
        {"folder", "M3 6h7l2 3h9v11H3z"},
        {"trash", "M4 7h16M9 7V4h6v3m-9 0 1 13h10l1-13M10 10v7m4-7v7"}
    };
    const QString svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path d='%1' fill='none' stroke='%2' stroke-width='1.7' stroke-linecap='round' stroke-linejoin='round'/></svg>")
        .arg(paths.value(name), color.name());
    QSvgRenderer renderer(svg.toUtf8());
    QPixmap pix(48, 48);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    renderer.render(&painter);
    painter.end();
    return QIcon(pix);
}
class CubeArt : public QWidget {
public:
    explicit CubeArt(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumSize(150, 150);
        setMaximumSize(240, 190);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width() / 2.0, height() / 2.0);
        const qreal s = qMin(width() / 220.0, height() / 180.0);
        p.scale(s, s);
        p.setPen(QPen(QColor("#34314d"), 1));
        for (int i = -3; i <= 3; ++i) {
            p.drawLine(QPointF(-100 + i * 18, 30 + i * 9), QPointF(0 + i * 18, 80 + i * 9));
            p.drawLine(QPointF(100 + i * 18, 30 + i * 9), QPointF(0 + i * 18, 80 + i * 9));
        }
        auto face = [&p](std::initializer_list<QPointF> points, const QColor& c) {
            QPolygonF poly;
            for (const auto& point : points) poly << point;
            p.setPen(Qt::NoPen); p.setBrush(c); p.drawPolygon(poly);
        };
        face({{0,-67},{70,-30},{0,8},{-70,-30}}, QColor("#a99bff"));
        face({{-70,-30},{0,8},{0,65},{-70,27}}, QColor("#6955d9"));
        face({{70,-30},{0,8},{0,65},{70,27}}, QColor("#4334a6"));
        face({{0,-52},{42,-30},{0,-7},{-42,-30}}, QColor("#d5cdff"));
        face({{0,-41},{20,-30},{0,-19},{-20,-30}}, QColor("#8070ea"));
    }
};
}

LauncherStore::LauncherStore(const QString& dataRoot) {
    QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (docs.isEmpty()) docs = QDir::home().filePath("Documents");
    rootPath = dataRoot.isEmpty() ? QDir(docs).filePath("AI Launcher") : dataRoot;
    QDir dir;
    if (!dir.mkpath(rootPath) || !dir.mkpath(QDir(rootPath).filePath("instances")) ||
        !dir.mkpath(QDir(rootPath).filePath("cache"))) {
        startupError = rootPath;
        return;
    }
    QString error;
    const auto config = readObject(QDir(rootPath).filePath("config.json"), error);
    if (!error.isEmpty()) { startupError = error; configReadable = false; }
    const QString saved = config.value("language").toString("en");
    if (saved == "en" || saved == "pl") locale = saved;
    error.clear();
    const auto data = readObject(QDir(rootPath).filePath("instances.json"), error);
    if (!error.isEmpty()) { startupError = error; profilesReadable = false; }
    for (const auto& value : data.value("instances").toArray()) {
        const auto obj = value.toObject();
        Instance item;
        item.id = obj.value("id").toString();
        if (QUuid(item.id).isNull()) continue;
        item.name = obj.value("name").toString();
        item.minecraft = obj.value("minecraft").toString();
        item.loader = obj.value("loader").toString("Vanilla");
        item.loaderVersion = obj.value("loaderVersion").toString();
        item.javaPath = obj.value("javaPath").toString();
        item.ramMb = obj.value("ramMb").toInt(2048);
        profiles.append(item);
    }
}
QString LauncherStore::instancePath(const QString& id) const {
    return QDir(rootPath).filePath("instances/" + QUuid(id).toString(QUuid::WithoutBraces));
}
bool LauncherStore::writeConfig(QString& error) const {
    return writeObject(QDir(rootPath).filePath("config.json"), {{"language", locale}}, error);
}
bool LauncherStore::setLanguage(const QString& language, QString& error) {
    if (language != "en" && language != "pl") return false;
    if (!configReadable) { error = QDir(rootPath).filePath("config.json"); return false; }
    const auto old = locale;
    locale = language;
    if (writeConfig(error)) return true;
    locale = old;
    return false;
}
bool LauncherStore::writeProfiles(const QVector<Instance>& items, QString& error) const {
    if (!profilesReadable) { error = QDir(rootPath).filePath("instances.json"); return false; }
    QJsonArray array;
    for (const auto& i : items) {
        array.append(QJsonObject{{"id",i.id},{"name",i.name},{"minecraft",i.minecraft},
            {"loader",i.loader},{"loaderVersion",i.loaderVersion},{"javaPath",i.javaPath},{"ramMb",i.ramMb}});
    }
    return writeObject(QDir(rootPath).filePath("instances.json"), {{"instances",array}}, error);
}
bool LauncherStore::saveInstance(Instance instance, QString& error) {
    if (!profilesReadable) { error = QDir(rootPath).filePath("instances.json"); return false; }
    if (instance.id.isEmpty()) instance.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (!QDir().mkpath(instancePath(instance.id))) { error = instancePath(instance.id); return false; }
    auto updated = profiles;
    bool found = false;
    for (auto& i : updated) if (i.id == instance.id) { i = instance; found = true; break; }
    if (!found) updated.append(instance);
    if (!writeProfiles(updated, error)) return false;
    profiles = updated;
    return true;
}
bool LauncherStore::removeInstance(const QString& id, QString& error) {
    auto updated = profiles;
    for (int n = updated.size() - 1; n >= 0; --n) if (updated[n].id == id) updated.removeAt(n);
    if (!writeProfiles(updated, error)) return false;
    profiles = updated;
    return true;
}
void Translator::setLanguage(const QString& language) {
    QString error;
    strings = readObject(":/i18n/" + language + ".json", error);
}
QString Translator::get(const QString& key) const { return strings.value(key).toString(key); }

LauncherWindow::LauncherWindow(QWidget* parent, const QString& dataRoot) : QMainWindow(parent), store(dataRoot) {
    setWindowTitle("AI Launcher");
    resize(1120, 740);
    setMinimumSize(780, 540);
    trn.setLanguage(store.language());
    addLog("logStarted");
    rebuild();
    if (!store.loadError().isEmpty()) notifyError(store.loadError());
}

void LauncherWindow::rebuild() {
    setStyleSheet(R"CSS(
        QWidget { background: #101320; color: #e7e9f4; font-family: "Segoe UI", "Noto Sans", "Arial"; font-size: 14px; }
        QFrame#sidebar { background: #151929; border: none; border-right: 1px solid #292e43; }
        QFrame#sidebar QWidget { background: transparent; }
        QLabel[role="brand"] { font-size: 21px; font-weight: 700; color: #f5f3ff; }
        QLabel[role="muted"] { color: #a0a8c0; font-size: 13px; }
        QLabel[role="title"] { font-size: 30px; font-weight: 700; color: #f3f2ff; }
        QLabel[role="section"] { font-size: 19px; font-weight: 600; color: #f1efff; }
        QLabel[role="eyebrow"] { color: #a99bff; font-size: 11px; font-weight: 700; letter-spacing: 1px; }
        QFrame#panel { background: #1a1e30; border: 1px solid #30364e; border-radius: 16px; }
        QFrame#panel QWidget { background: transparent; }
        QFrame#panel QPushButton { background: #292e45; }
        QPushButton { border: 1px solid #363d56; border-radius: 9px; background: #242a40; padding: 9px 15px; font-weight: 600; }
        QPushButton:hover { background: #333a54; border-color: #555f80; }
        QPushButton:pressed { background: #20253a; }
        QPushButton:disabled { color: #737b94; background: #202538; border-color: #2b3146; }
        QPushButton#primary, QFrame#panel QPushButton#primary { background: #7662e8; color: white; border: 1px solid #8e7bf9; }
        QPushButton#primary:hover, QFrame#panel QPushButton#primary:hover { background: #8876f3; }
        QPushButton#primary:pressed { background: #604bc9; }
        QPushButton#nav { border: 1px solid transparent; background: transparent; text-align: left; padding: 11px 12px; color: #b6bed4; font-weight: 500; }
        QPushButton#nav:hover { background: #242a40; color: #f3f0ff; }
        QPushButton#nav:checked { background: #30294f; border-color: #514484; color: #e4ddff; font-weight: 600; }
        QLineEdit, QComboBox, QSpinBox { background: #202539; border: 1px solid #38415b; border-radius: 8px; padding: 8px; selection-background-color: #6955d9; }
        QLineEdit:focus, QComboBox:focus, QSpinBox:focus { border-color: #a99bff; }
        QComboBox QAbstractItemView { background: #22273c; selection-background-color: #514484; }
        QScrollArea { border: none; }
        QScrollBar:vertical { background: #151929; width: 10px; margin: 0; }
        QScrollBar::handle:vertical { background: #414963; border-radius: 5px; min-height: 30px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
    )CSS");
    auto* central = new QWidget;
    auto* row = new QHBoxLayout(central);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    auto* side = new QFrame;
    side->setObjectName("sidebar");
    side->setFixedWidth(218);
    auto* nav = new QVBoxLayout(side);
    nav->setContentsMargins(16, 24, 16, 18);
    nav->setSpacing(7);
    auto* brandRow = new QHBoxLayout;
    auto* logo = new QLabel;
    logo->setPixmap(QIcon(":/logo.svg").pixmap(42, 42));
    brandRow->addWidget(logo);
    brandRow->addWidget(label("AI Launcher", "brand"));
    brandRow->addStretch();
    nav->addLayout(brandRow);
    nav->addSpacing(30);
    nav->addWidget(label(t("navigation").toUpper(), "eyebrow"));
    nav->addSpacing(4);
    const QVector<QPair<QString, QString>> entries = {
        {"instances","instances"}, {"mods","mods"}, {"accounts","accounts"},
        {"logs","logs"}, {"settings","settings"}};
    for (const auto& entry : entries) {
        auto* button = new QPushButton(glyph(entry.first, page == entry.first ? QColor("#c6baff") : QColor("#aab0c6")), t(entry.second));
        button->setObjectName("nav");
        button->setIconSize(QSize(21, 21));
        button->setCheckable(true);
        button->setChecked(page == entry.first);
        connect(button, &QPushButton::clicked, this, [this, key = entry.first] { navigate(key); });
        nav->addWidget(button);
    }
    nav->addStretch();
    nav->addWidget(label(QString("AI Launcher  ·  %1").arg(APP_VERSION), "muted"));
    row->addWidget(side);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget;
    body = new QVBoxLayout(content);
    body->setContentsMargins(32, 30, 32, 30);
    body->setSpacing(16);
    scroll->setWidget(content);
    row->addWidget(scroll, 1);
    if (page == "instances") showInstances();
    else if (page == "mods") showMods();
    else if (page == "accounts") showAccounts();
    else if (page == "logs") showLogs();
    else showSettings();
    body->addStretch();
    setCentralWidget(central);
}
void LauncherWindow::navigate(const QString& destination) {
    if (page == destination) return;
    page = destination;
    rebuild();
}
void LauncherWindow::heading(const QString& title, const QString& subtitle) {
    auto* box = new QVBoxLayout;
    box->setSpacing(4);
    box->addWidget(label(title, "title"));
    box->addWidget(label(subtitle, "muted"));
    body->addLayout(box);
}
QWidget* LauncherWindow::panel() {
    auto* frame = new QFrame;
    frame->setObjectName("panel");
    return frame;
}
void LauncherWindow::showInstances() {
    heading(t("instances"), t("instancesSubtitle"));
    if (store.instances().isEmpty()) {
        auto* card = panel();
        auto* layout = new QHBoxLayout(card);
        layout->setContentsMargins(22, 18, 18, 18);
        layout->setSpacing(12);
        auto* text = new QVBoxLayout;
        text->setSpacing(10);
        text->addWidget(label(t("workspace").toUpper(), "eyebrow"));
        text->addWidget(label(t("emptyTitle"), "section"));
        text->addWidget(label(t("emptyDescription"), "muted"));
        auto* create = new QPushButton(glyph("plus", Qt::white), t("createInstance"));
        create->setObjectName("primary");
        connect(create, &QPushButton::clicked, this, [this] { editInstance(); });
        text->addWidget(create, 0, Qt::AlignLeft);
        layout->addLayout(text, 1);
        layout->addWidget(new CubeArt, 0, Qt::AlignCenter);
        body->addWidget(card);
        return;
    }
    auto* create = new QPushButton(glyph("plus", Qt::white), t("createInstance"));
    create->setObjectName("primary");
    connect(create, &QPushButton::clicked, this, [this] { editInstance(); });
    body->addWidget(create, 0, Qt::AlignLeft);
    for (const auto& instance : store.instances()) {
        auto* card = panel();
        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(18, 16, 18, 16);
        layout->addWidget(label(instance.name, "section"));
        layout->addWidget(label(QString("%1  ·  %2 %3  ·  %4 MB").arg(instance.minecraft, instance.loader, instance.loaderVersion).arg(instance.ramMb), "muted"));
        auto* actions = new QHBoxLayout;
        auto* edit = new QPushButton(glyph("edit"), t("edit"));
        auto* remove = new QPushButton(glyph("trash"), t("remove"));
        connect(edit, &QPushButton::clicked, this, [this, instance] { editInstance(&instance); });
        connect(remove, &QPushButton::clicked, this, [this, instance] { removeInstance(instance); });
        actions->addWidget(edit);
        actions->addWidget(remove);
        actions->addStretch();
        layout->addLayout(actions);
        body->addWidget(card);
    }
}
void LauncherWindow::showMods() {
    heading(t("mods"), t("modsSubtitle"));
    auto* card = panel();
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->addWidget(label(t("modsComing"), "section"));
    layout->addWidget(label(t("modsDescription"), "muted"));
    body->addWidget(card);
}
void LauncherWindow::showAccounts() {
    heading(t("accounts"), t("accountsSubtitle"));
    auto* card = panel();
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->addWidget(label(t("accountsComing"), "section"));
    layout->addWidget(label(t("accountsDescription"), "muted"));
    body->addWidget(card);
}
void LauncherWindow::showLogs() {
    heading(t("logs"), t("logsSubtitle"));
    auto* card = panel();
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 18, 18, 18);
    for (const auto& entry : logs) {
        QString message = t(entry.first);
        if (!entry.second.isEmpty()) message += "  ·  " + entry.second;
        layout->addWidget(label(message));
    }
    body->addWidget(card);
}
void LauncherWindow::showSettings() {
    heading(t("settings"), t("settingsSubtitle"));
    auto* card = panel();
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(10);
    layout->addWidget(label(t("language"), "section"));
    layout->addWidget(label(t("languageDescription"), "muted"));
    auto* language = new QComboBox;
    language->addItem("English", "en");
    language->addItem("Polski", "pl");
    language->setCurrentIndex(language->findData(store.language()));
    language->setMinimumWidth(180);
    layout->addWidget(language, 0, Qt::AlignLeft);
    connect(language, &QComboBox::currentIndexChanged, this, [this, language](int index) {
        const QString selected = language->itemData(index).toString();
        QTimer::singleShot(0, this, [this, selected] {
            QString error;
            if (!store.setLanguage(selected, error)) { notifyError(error); rebuild(); return; }
            trn.setLanguage(store.language());
            addLog("logLanguage");
            rebuild();
        });
    });
    body->addWidget(card);
    auto* storage = panel();
    auto* storageLayout = new QVBoxLayout(storage);
    storageLayout->setContentsMargins(20, 20, 20, 20);
    storageLayout->addWidget(label(t("storage"), "section"));
    storageLayout->addWidget(label(QDir::toNativeSeparators(store.root()), "muted"));
    auto* open = new QPushButton(glyph("folder"), t("openFolder"));
    connect(open, &QPushButton::clicked, this, [this] {
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(store.root()))) notifyError(t("openFailed"));
    });
    storageLayout->addWidget(open, 0, Qt::AlignLeft);
    body->addWidget(storage);
}
void LauncherWindow::notifyError(const QString& detail) {
    QMessageBox box(QMessageBox::Warning, t("error"), t("errorDescription") + "\n\n" + detail, QMessageBox::NoButton, this);
    box.addButton(t("ok"), QMessageBox::AcceptRole);
    box.exec();
}
void LauncherWindow::addLog(const QString& key, const QString& value) {
    logs.append({key, value});
}
void LauncherWindow::editInstance(const Instance* existing) {
    const bool editing = existing != nullptr;
    Instance item = editing ? *existing : Instance{};
    QDialog dialog(this);
    dialog.setWindowTitle(t(editing ? "editInstance" : "createInstance"));
    dialog.setMinimumWidth(440);
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(22, 22, 22, 22);
    layout->setSpacing(14);
    layout->addWidget(label(t(editing ? "editInstance" : "createInstance"), "section"));
    auto* form = new QFormLayout;
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setSpacing(10);
    auto* name = new QLineEdit(item.name);
    auto* minecraft = new QLineEdit(item.minecraft);
    minecraft->setPlaceholderText("1.21.1");
    auto* loader = new QComboBox;
    loader->addItems({"Vanilla", "Fabric", "Forge", "NeoForge"});
    if (loader->findText(item.loader) >= 0) loader->setCurrentText(item.loader);
    auto* loaderVersion = new QLineEdit(item.loaderVersion);
    loaderVersion->setEnabled(loader->currentText() != "Vanilla");
    connect(loader, &QComboBox::currentTextChanged, &dialog, [loaderVersion](const QString& value) {
        loaderVersion->setEnabled(value != "Vanilla");
    });
    auto* ram = new QSpinBox;
    ram->setRange(512, 65536);
    ram->setSingleStep(512);
    ram->setSuffix(" MB");
    ram->setValue(item.ramMb);
    auto* java = new QLineEdit(item.javaPath);
    java->setPlaceholderText(t("javaPlaceholder"));
    auto* javaRow = new QWidget;
    auto* javaLayout = new QHBoxLayout(javaRow);
    javaLayout->setContentsMargins(0, 0, 0, 0);
    javaLayout->addWidget(java, 1);
    auto* browse = new QPushButton(t("browse"));
    connect(browse, &QPushButton::clicked, &dialog, [this, &dialog, java] {
        const QString path = QFileDialog::getOpenFileName(&dialog, t("selectJava"), java->text());
        if (!path.isEmpty()) java->setText(path);
    });
    javaLayout->addWidget(browse);
    form->addRow(t("name"), name);
    form->addRow(t("minecraftVersion"), minecraft);
    form->addRow(t("loader"), loader);
    form->addRow(t("loaderVersion"), loaderVersion);
    form->addRow(t("memory"), ram);
    form->addRow(t("javaPath"), javaRow);
    layout->addLayout(form);
    auto* buttons = new QDialogButtonBox;
    auto* save = buttons->addButton(t("save"), QDialogButtonBox::AcceptRole);
    save->setObjectName("primary");
    buttons->addButton(t("cancel"), QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (name->text().trimmed().isEmpty() || minecraft->text().trimmed().isEmpty() ||
            (loader->currentText() != "Vanilla" && loaderVersion->text().trimmed().isEmpty())) {
            QMessageBox warning(QMessageBox::Warning, t("error"), t("requiredFields"), QMessageBox::NoButton, &dialog);
            warning.addButton(t("ok"), QMessageBox::AcceptRole);
            warning.exec();
            return;
        }
        dialog.accept();
    });
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted) return;
    item.name = name->text().trimmed();
    item.minecraft = minecraft->text().trimmed();
    item.loader = loader->currentText();
    item.loaderVersion = item.loader == "Vanilla" ? QString() : loaderVersion->text().trimmed();
    item.ramMb = ram->value();
    item.javaPath = java->text().trimmed();
    QString error;
    if (!store.saveInstance(item, error)) { notifyError(error); return; }
    addLog(editing ? "logEdited" : "logCreated", item.name);
    rebuild();
}
void LauncherWindow::removeInstance(const Instance& instance) {
    QMessageBox confirmation(QMessageBox::Question, t("remove"), t("removeConfirm").arg(instance.name), QMessageBox::NoButton, this);
    auto* yes = confirmation.addButton(t("yes"), QMessageBox::AcceptRole);
    auto* no = confirmation.addButton(t("no"), QMessageBox::RejectRole);
    confirmation.setDefaultButton(no);
    confirmation.exec();
    if (confirmation.clickedButton() != yes) return;
    QString error;
    if (!store.removeInstance(instance.id, error)) { notifyError(error); return; }
    addLog("logRemoved", instance.name);
    rebuild();
}
