#include "Launcher.h"
#include "Catalog.h"
#include "Game.h"
#include "Updater.h"
#include "Content.h"
#include "OptiFineInstaller.h"
#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QCryptographicHash>
#include <QCloseEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QImage>
#include <QPixmap>
#include <QClipboard>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QProcessEnvironment>
#include <QScrollBar>
#include <cstdio>
#include <QMap>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QProgressBar>
#include <QProgressDialog>
#include <QProcess>
#include <QSignalBlocker>
#include <QSaveFile>
#include <QScrollArea>
#include <QSpinBox>
#include <QStandardPaths>
#include <QSvgRenderer>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>
#include <QFutureWatcher>
#include <QNetworkReply>
#include <QtConcurrent>
#include <QDateTime>
#include <QFileInfo>
#include <QRegularExpression>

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
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    if (role) l->setProperty("role", role);
    return l;
}
// Lets long file names and paths shrink instead of pushing content off screen.
QLabel* shrinkable(QLabel* l) {
    l->setMinimumWidth(1);
    return l;
}
QString logLine(const Translator& translator, const QPair<QString, QString>& entry) {
    QString message = translator.get(entry.first);
    if (!entry.second.isEmpty()) message += "  ·  " + entry.second;
    return message;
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
    minecraftRoot = config.value("minecraftDirectory").toString(Game::defaultMinecraftDirectory());
    ghPath = config.value("githubCli").toString();
    for (const auto& value : config.value("offlineAccounts").toArray()) {
        const QString name = value.toString();
        if (!name.isEmpty() && !accounts.contains(name, Qt::CaseInsensitive)) accounts.append(name);
    }
    active = config.value("activeAccount").toString();
    if (!accounts.contains(active)) active = accounts.isEmpty() ? QString() : accounts.first();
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
        item.ramMb = qBound(512, obj.value("ramMb").toInt(2048), 65536);
        profiles.append(item);
    }
}
QString LauncherStore::instancePath(const QString& id) const {
    return QDir(rootPath).filePath("instances/" + QUuid(id).toString(QUuid::WithoutBraces));
}
bool LauncherStore::writeConfig(QString& error) const {
    return writeObject(QDir(rootPath).filePath("config.json"),
        {{"language", locale}, {"offlineAccounts", QJsonArray::fromStringList(accounts)}, {"activeAccount", active},
         {"minecraftDirectory", minecraftRoot}, {"githubCli", ghPath}}, error);
}
bool LauncherStore::setPaths(const QString& minecraft, const QString& github, QString& error) {
    if (!configReadable) { error = QDir(rootPath).filePath("config.json"); return false; }
    const auto oldMinecraft = minecraftRoot, oldGithub = ghPath;
    minecraftRoot = minecraft;
    ghPath = github;
    if (writeConfig(error)) return true;
    minecraftRoot = oldMinecraft; ghPath = oldGithub;
    return false;
}
bool LauncherStore::setAccounts(const QStringList& names, const QString& selected, QString& error) {
    if (!configReadable) { error = QDir(rootPath).filePath("config.json"); return false; }
    const auto oldNames = accounts;
    const auto oldActive = active;
    accounts = names;
    active = selected;
    if (writeConfig(error)) return true;
    accounts = oldNames;
    active = oldActive;
    return false;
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
    catalog = new Catalog(QDir(store.root()).filePath("cache/network"), this);
    updater = new Updater(catalog, QDir(store.root()).filePath("cache"), this);
    content = new Content(catalog, QDir(store.root()).filePath("cache"), this);
    browserTimer = new QTimer(this);
    browserTimer->setSingleShot(true);
    browserTimer->setInterval(350);
    connect(browserTimer, &QTimer::timeout, this, [this] {
        if (page == "mods" && browserOpen) { browserOffset = 0; searchBrowser(); }
    });
    connect(content, &Content::progress, this, [this](int done, int total) {
        if (auto* bar = findChild<QProgressBar*>("contentProgress")) {
            bar->setRange(0, total);
            bar->setValue(done);
        }
    });
    connect(content, &Content::packReady, this, [this](const QJsonObject& profile, const QString& directory) {
        Instance item;
        item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        item.name = profile.value("name").toString();
        item.minecraft = profile.value("minecraft").toString();
        item.loader = profile.value("loader").toString();
        item.loaderVersion = profile.value("loaderVersion").toString();
        if (!QDir().rename(directory, store.instancePath(item.id))) return;
        QString error;
        packSaved = store.saveInstance(item, error);
    });
    connect(content, &Content::finished, this, [this](bool success, const QString& key) {
        if (key == "packInstalled" && !packSaved) { notifyError(t("contentFailed")); return; }
        if (!success) notifyError(t(key));
        else addLog(key);
        resetModChecks();
        if (page == "mods" || page == "instances") rebuild();
        if (success && key == "packInstalled") navigate("instances");
        if (success && key == "resourcePackInstalled") {
            QMessageBox info(QMessageBox::Information, t("resourcePacks"), t("resourcePackReady"), QMessageBox::NoButton, this);
            info.addButton(t("ok"), QMessageBox::AcceptRole);
            info.exec();
        }
    });
    connect(updater, &Updater::changed, this, [this] {
        refreshUpdaterWidgets();
    });
    connect(updater, &Updater::progressChanged, this, [this](int percent) {
        if (auto* progress = findChild<QProgressBar*>("launcherUpdateProgress")) {
            progress->setRange(0, percent < 0 ? 0 : 100);
            if (percent >= 0) progress->setValue(percent);
        }
    });
    connect(updater, &Updater::installerReady, this, [this](const QString& path) { installDownloadedUpdate(path); });
    setWindowTitle("AI Launcher");
    resize(1120, 740);
    setMinimumSize(780, 540);
    trn.setLanguage(store.language());
    addLog("logStarted");
    rebuild();
    if (!store.loadError().isEmpty()) notifyError(store.loadError());
    if (dataRoot.isEmpty()) QTimer::singleShot(0, this, [this] { updater->check(store.githubCli()); });
}

void LauncherWindow::rebuild() {
    int scrollPosition = 0;
    if (builtPage == page && centralWidget()) {
        if (auto* old = centralWidget()->findChild<QScrollArea*>("pageScroll"))
            scrollPosition = old->verticalScrollBar()->value();
    }
    builtPage = page;
    auto* central = new QWidget;
    auto* row = new QHBoxLayout(central);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    auto* side = new QFrame;
    side->setObjectName("sidebar");
    side->setFixedWidth(212);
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
    auto* updateBadge = new QPushButton(t("launcherUpdateAvailable"));
    updateBadge->setObjectName("updateBadge");
    updateBadge->setVisible(updater->state() == Updater::Available || updater->state() == Updater::Downloading);
    connect(updateBadge, &QPushButton::clicked, this, [this] { navigate("settings"); });
    nav->addWidget(updateBadge);
    nav->addWidget(label(QString("AI Launcher  ·  %1").arg(APP_VERSION), "muted"));
    row->addWidget(side);
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setObjectName("pageScroll");
    auto* content = new QWidget;
    auto* centering = new QHBoxLayout(content);
    centering->setContentsMargins(0, 0, 0, 0);
    auto* column = new QWidget;
    column->setMaximumWidth(1040);
    centering->addStretch();
    centering->addWidget(column, 1000);
    centering->addStretch();
    body = new QVBoxLayout(column);
    body->setContentsMargins(28, 28, 28, 28);
    body->setSpacing(16);
    scroll->setWidget(content);
    row->addWidget(scroll, 1);
    if (page == "instances") showInstances();
    else if (page == "mods") showMods();
    else if (page == "accounts") showAccounts();
    else if (page == "logs") showLogs();
    else showSettings();
    if (page != "logs") body->addStretch();
    setCentralWidget(central);
    refreshUpdaterWidgets();
    if (scrollPosition > 0)
        QTimer::singleShot(0, scroll, [scroll, scrollPosition] { scroll->verticalScrollBar()->setValue(scrollPosition); });
}
void LauncherWindow::navigate(const QString& destination) {
    if (page == destination) return;
    browserTimer->stop();
    page = destination;
    rebuild();
    if (page == "mods" && browserOpen) searchBrowser();
}
void LauncherWindow::closeEvent(QCloseEvent* event) {
    if (gamePreparing || gameProcess) {
        event->ignore();
        showMinimized();
        return;
    }
    QMainWindow::closeEvent(event);
}
void LauncherWindow::playGame(Instance instance) {
    if (gamePreparing || gameProcess || updater->state() == Updater::Downloading) return;
    const QString username = store.activeAccount();
    if (username.isEmpty()) { navigate("accounts"); notifyError(t("gameAccountRequired")); return; }
    const QString directory = store.instancePath(instance.id);
    if (!QDir().mkpath(directory)) { notifyError(directory); return; }
    gameNatives = std::make_unique<QTemporaryDir>(QDir(directory).filePath("natives-XXXXXX"));
    if (!gameNatives->isValid()) { gameNatives.reset(); notifyError(directory); return; }
    const QString natives = gameNatives->path();
    const QString source = store.minecraftDirectory();
    gamePreparing = true;
    rebuild();
    auto* watcher = new QFutureWatcher<GamePlan>(this);
    connect(watcher, &QFutureWatcher<GamePlan>::finished, this, [this, watcher] {
        const auto plan = watcher->result();
        watcher->deleteLater();
        gamePreparing = false;
        if (!plan.error.isEmpty()) {
            gameNatives.reset();
            if (page == "instances") rebuild();
            showNormal(); raise(); activateWindow();
            notifyError(t(plan.error) + (plan.detail.isEmpty() ? QString() : "\n" + plan.detail));
            return;
        }
        auto* process = new QProcess(this);
        gameProcess = process;
        process->setWorkingDirectory(plan.workingDirectory);
        process->setProcessChannelMode(QProcess::MergedChannels);
        connect(process, &QProcess::readyRead, this, [this, process] {
            const QString output = QString::fromUtf8(process->readAll()).trimmed();
            if (!output.isEmpty()) addLog("logGameOutput", output);
        });
        connect(process, &QProcess::started, this, [this] {
            addLog("logGameStarted");
            if (page == "instances") rebuild();
            refreshUpdaterWidgets();
        });
        connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart && gameProcess == process) {
                notifyError(t("gameStartFailed"));
                finishGame(process);
            }
        });
        connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this, process](int code, QProcess::ExitStatus) {
                addLog("logGameExited", QString::number(code));
                finishGame(process);
            });
        process->start(plan.java, plan.arguments);
    });
    watcher->setFuture(QtConcurrent::run([instance, source, directory, username, natives] {
        return Game::prepare(instance, source, directory, username, natives);
    }));
}
void LauncherWindow::finishGame(QProcess* process) {
    if (gameProcess != process) return;
    gameProcess = nullptr;
    process->deleteLater();
    gameNatives.reset();
    if (page == "instances" || page == "logs") rebuild();
    refreshUpdaterWidgets();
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
        create->setProperty("variant", "primary");
        connect(create, &QPushButton::clicked, this, [this] { editInstance(); });
        text->addWidget(create, 0, Qt::AlignLeft);
        layout->addLayout(text, 1);
        layout->addWidget(new CubeArt, 0, Qt::AlignCenter);
        body->addWidget(card);
        return;
    }
    auto* create = new QPushButton(glyph("plus", Qt::white), t("createInstance"));
    create->setProperty("variant", "primary");
    connect(create, &QPushButton::clicked, this, [this] { editInstance(); });
    body->addWidget(create, 0, Qt::AlignLeft);
    for (const auto& instance : store.instances()) {
        auto* card = panel();
        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(18, 16, 18, 16);
        layout->addWidget(shrinkable(label(instance.name, "section")));
        layout->addWidget(label(QString("%1  ·  %2 %3  ·  %4 MB").arg(instance.minecraft, instance.loader, instance.loaderVersion).arg(instance.ramMb), "muted"));
        auto* actions = new QHBoxLayout;
        auto* play = new QPushButton(t(gamePreparing ? "gamePreparing" : "play"));
        play->setObjectName("playButton");
        play->setProperty("variant", "primary");
        play->setEnabled(!gamePreparing && !gameProcess && updater->state() != Updater::Downloading);
        connect(play, &QPushButton::clicked, this, [this, instance] { playGame(instance); });
        auto* edit = new QPushButton(glyph("edit"), t("edit"));
        auto* remove = new QPushButton(glyph("trash"), t("remove"));
        remove->setProperty("variant", "danger");
        connect(edit, &QPushButton::clicked, this, [this, instance] { editInstance(&instance); });
        connect(remove, &QPushButton::clicked, this, [this, instance] { removeInstance(instance); });
        actions->addWidget(play);
        actions->addWidget(edit);
        actions->addWidget(remove);
        actions->addStretch();
        layout->addLayout(actions);
        body->addWidget(card);
    }
}
void LauncherWindow::showMods() {
    heading(t("mods"), t("modsSubtitle"));
    auto* tabs = new QHBoxLayout;
    for (const bool browse : {false, true}) {
        auto* button = new QPushButton(t(browse ? "browseModrinth" : "installedMods"));
        button->setObjectName("tab");
        button->setCheckable(true);
        button->setChecked(browserOpen == browse);
        button->setEnabled(!content->busy() && downloading.isEmpty());
        connect(button, &QPushButton::clicked, this, [this, browse] {
            if (browserOpen == browse) return;
            browserOpen = browse;
            browserTimer->stop();
            rebuild();
            if (browse) searchBrowser();
        });
        tabs->addWidget(button);
    }
    tabs->addStretch();
    body->addLayout(tabs);
    if (browserOpen) { showBrowser(); return; }
    const auto& instances = store.instances();
    if (instances.isEmpty()) {
        auto* create = new QPushButton(glyph("plus"), t("createInstance"));
        connect(create, &QPushButton::clicked, this, [this] { editInstance(); });
        body->addWidget(label(t("modsNeedInstance"), "muted"));
        body->addWidget(create, 0, Qt::AlignLeft);
        return;
    }
    bool found = false;
    for (const auto& i : instances) if (i.id == modInstance) found = true;
    if (!found) { modInstance = instances.first().id; resetModChecks(); }
    auto* card = panel();
    auto* controls = new QVBoxLayout(card);
    controls->setContentsMargins(18, 18, 18, 18);
    controls->addWidget(label(t("instanceSelect"), "section"));
    auto* selection = new QComboBox;
    for (const auto& i : instances) selection->addItem(i.name + "  ·  " + i.minecraft + "  ·  " + i.loader, i.id);
    selection->setCurrentIndex(selection->findData(modInstance));
    selection->setEnabled(downloading.isEmpty());
    connect(selection, &QComboBox::currentIndexChanged, this, [this, selection](int n) {
        modInstance = selection->itemData(n).toString();
        resetModChecks();
        rebuild();
    });
    controls->addWidget(selection);
    auto* actions = new QGridLayout;
    auto* import = new QPushButton(glyph("plus"), t("importMods"));
    auto* check = new QPushButton(t("checkMods"));
    import->setEnabled(downloading.isEmpty());
    check->setEnabled(downloading.isEmpty() && !checkingMods);
    connect(import, &QPushButton::clicked, this, [this] { importMods(); });
    connect(check, &QPushButton::clicked, this, [this] { checkMods(); });
    actions->addWidget(import, 0, 0);
    actions->addWidget(check, 0, 1);
    auto* optifine = new QPushButton(t("installOptiFine"));
    connect(optifine, &QPushButton::clicked, this, [this] { installOptiFine(); });
    optifine->setEnabled(downloading.isEmpty() && !content->busy());
    actions->addWidget(optifine, 2, 0, 1, 2, Qt::AlignLeft);
    if (!modUpdates.isEmpty()) {
        auto* all = new QPushButton(t("updateAll"));
        all->setProperty("variant", "primary");
        all->setEnabled(downloading.isEmpty() && !checkingMods);
        connect(all, &QPushButton::clicked, this, [this] {
            updateQueue = modUpdates.keys();
            startNextUpdate();
        });
        actions->addWidget(all, 1, 0, 1, 2, Qt::AlignLeft);
    }
    actions->setColumnStretch(1, 1);
    controls->addLayout(actions);
    if (checkingMods) controls->addWidget(label(t("checkingMods"), "muted"));
    if (!downloading.isEmpty()) {
        controls->addWidget(label(t("downloadingMod"), "muted"));
        auto* progress = new QProgressBar;
        progress->setObjectName("modProgress");
        progress->setRange(0, 100);
        progress->setValue(downloadPercent);
        controls->addWidget(progress);
    }
    body->addWidget(card);
    showResourcePacks();
    body->addWidget(label(t("installedMods"), "section"));
    const auto files = QDir(modsDirectory()).entryInfoList({"*.jar", "*.jar.disabled"}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    if (files.isEmpty()) { body->addWidget(label(t("noMods"), "muted")); return; }
    for (const auto& file : files) {
        const QString path = file.absoluteFilePath();
        const bool disabled = file.fileName().endsWith(".disabled", Qt::CaseInsensitive);
        auto* row = panel();
        auto* layout = new QVBoxLayout(row);
        layout->setContentsMargins(16, 13, 16, 13);
        layout->addWidget(shrinkable(label(file.fileName(), "section")));
        QString status = t(disabled ? "modDisabled" : "modEnabled");
        if (modUpdates.contains(path)) status += "  ·  " + t("updateAvailable").arg(modUpdates.value(path).value("version_number").toString());
        else if (checkedMods.contains(path)) status += "  ·  " + t("modNoUpdate");
        layout->addWidget(label(status, "muted"));
        auto* buttons = new QHBoxLayout;
        auto* toggle = new QPushButton(t(disabled ? "enableMod" : "disableMod"));
        auto* remove = new QPushButton(glyph("trash"), t("remove"));
        connect(toggle, &QPushButton::clicked, this, [this, path] { toggleMod(path); });
        connect(remove, &QPushButton::clicked, this, [this, path] { deleteMod(path); });
        toggle->setEnabled(downloading.isEmpty());
        remove->setEnabled(downloading.isEmpty());
        buttons->addWidget(toggle);
        if (modUpdates.contains(path)) {
            auto* update = new QPushButton(t("updateMod"));
            update->setProperty("variant", "primary");
            update->setEnabled(downloading.isEmpty());
            connect(update, &QPushButton::clicked, this, [this, path] { updateMod(path); });
            buttons->addWidget(update);
        }
        buttons->addWidget(remove);
        buttons->addStretch();
        layout->addLayout(buttons);
        body->addWidget(row);
    }
}
void LauncherWindow::showResourcePacks() {
    if (modInstance.isEmpty()) return;
    const QString folder = QDir(store.instancePath(modInstance)).filePath("resourcepacks");
    const auto files = QDir(folder).entryInfoList({"*.zip"}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    body->addWidget(label(t("resourcePacks"), "section"));
    if (files.isEmpty()) {
        body->addWidget(label(t("noResourcePacks"), "muted"));
        return;
    }
    for (const auto& file : files) {
        auto* row = panel();
        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(16, 13, 16, 13);
        layout->addWidget(shrinkable(label(file.fileName(), "section")), 1);
        auto* remove = new QPushButton(glyph("trash"), t("remove"));
        const QString path = file.absoluteFilePath();
        connect(remove, &QPushButton::clicked, this, [this, path] { deleteResourcePack(path); });
        layout->addWidget(remove);
        body->addWidget(row);
    }
}
bool LauncherWindow::confirm(const QString& title, const QString& question) {
    QMessageBox box(QMessageBox::Question, title, question, QMessageBox::NoButton, this);
    box.setTextFormat(Qt::PlainText);
    auto* yes = box.addButton(t("yes"), QMessageBox::AcceptRole);
    auto* no = box.addButton(t("no"), QMessageBox::RejectRole);
    box.setDefaultButton(no);
    box.exec();
    return box.clickedButton() == yes;
}
void LauncherWindow::deleteResourcePack(QString path) {
    if (!confirm(t("remove"), t("removeResourcePack").arg(QFileInfo(path).fileName()))) return;
    if (!QFile::remove(path)) { notifyError(path); return; }
    rebuild();
}
QString LauncherWindow::modsDirectory() const {
    if (modInstance.isEmpty()) return {};
    return QDir(store.instancePath(modInstance)).filePath("mods");
}
void LauncherWindow::resetModChecks() {
    ++modGeneration;
    checkingMods = false;
    modUpdates.clear();
    checkedMods.clear();
}
void LauncherWindow::importMods() {
    if (modsDirectory().isEmpty() || !downloading.isEmpty()) return;
    const auto files = QFileDialog::getOpenFileNames(this, t("importMods"), {}, t("jarFilter"));
    if (files.isEmpty()) return;
    if (!QDir().mkpath(modsDirectory())) { notifyError(modsDirectory()); return; }
    int skipped = 0;
    for (const auto& file : files) {
        const QFileInfo info(file);
        const QString target = QDir(modsDirectory()).filePath(info.fileName());
        if (!info.fileName().endsWith(".jar", Qt::CaseInsensitive) || !QFile::copy(file, target)) ++skipped;
    }
    resetModChecks();
    addLog("logModsImported");
    rebuild();
    if (skipped) notifyError(t("importSkipped").arg(skipped));
}
void LauncherWindow::toggleMod(const QString& path) {
    if (!downloading.isEmpty()) return;
    const QString target = path.endsWith(".disabled", Qt::CaseInsensitive)
        ? path.left(path.size() - 9) : path + ".disabled";
    if (!QFile::rename(path, target)) { notifyError(path); return; }
    resetModChecks();
    rebuild();
}
void LauncherWindow::deleteMod(QString path) {
    if (!downloading.isEmpty()) return;
    if (!confirm(t("remove"), t("removeMod").arg(QFileInfo(path).fileName()))) return;
    if (!QFile::remove(path)) { notifyError(path); return; }
    resetModChecks();
    rebuild();
}
void LauncherWindow::checkMods() {
    if (checkingMods || !downloading.isEmpty() || modsDirectory().isEmpty()) return;
    Instance instance;
    for (const auto& i : store.instances()) if (i.id == modInstance) instance = i;
    if (instance.loader.isEmpty() || instance.loader == "Vanilla" || instance.loader == "OptiFine") { notifyError(t("modLoaderRequired")); return; }
    QStringList paths;
    for (const auto& file : QDir(modsDirectory()).entryInfoList({"*.jar", "*.jar.disabled"}, QDir::Files))
        paths.append(file.absoluteFilePath());
    if (paths.isEmpty()) return;
    resetModChecks();
    const int generation = modGeneration;
    checkingMods = true;
    rebuild();
    using Hashes = QMap<QString, QString>;
    auto* watcher = new QFutureWatcher<Hashes>(this);
    connect(watcher, &QFutureWatcher<Hashes>::finished, this, [this, watcher, generation, instance] {
        const auto hashes = watcher->result();
        watcher->deleteLater();
        if (generation != modGeneration) return;
        QJsonArray ids;
        for (const auto& hash : hashes) if (!hash.isEmpty() && !ids.contains(hash)) ids.append(hash);
        auto fail = [this, generation] {
            if (generation != modGeneration) return;
            checkingMods = false;
            if (page == "mods") { rebuild(); notifyError(t("modCheckFailed")); }
        };
        if (ids.isEmpty()) { fail(); return; }
        catalog->post(QUrl("https://api.modrinth.com/v2/version_files"),
            {{"hashes", ids}, {"algorithm", "sha1"}}, this,
            [this, generation, instance, hashes, ids, fail](const QByteArray& data, int, const QString& error) {
                if (generation != modGeneration) return;
                const auto current = QJsonDocument::fromJson(data).object();
                if (!error.isEmpty()) { fail(); return; }
                QJsonArray known;
                for (const auto& id : ids) if (current.contains(id.toString())) known.append(id);
                if (known.isEmpty()) {
                    for (auto it = hashes.begin(); it != hashes.end(); ++it) if (!it.value().isEmpty()) checkedMods.insert(it.key());
                    checkingMods = false;
                    if (page == "mods") rebuild();
                    return;
                }
                const QJsonObject request{{"hashes", known}, {"algorithm", "sha1"},
                    {"loaders", QJsonArray{instance.loader.toLower()}}, {"game_versions", QJsonArray{instance.minecraft}},
                    {"version_types", QJsonArray{"release"}}};
                catalog->post(QUrl("https://api.modrinth.com/v2/version_files/update"), request, this,
                    [this, generation, hashes, current, fail](const QByteArray& latestData, int, const QString& latestError) {
                        if (generation != modGeneration) return;
                        if (!latestError.isEmpty()) { fail(); return; }
                        const auto latest = QJsonDocument::fromJson(latestData).object();
                        for (auto it = hashes.begin(); it != hashes.end(); ++it) {
                            const QString hash = it.value();
                            if (hash.isEmpty()) continue;
                            checkedMods.insert(it.key());
                            const auto oldVersion = current.value(hash).toObject();
                            const auto newVersion = latest.value(hash).toObject();
                            const auto oldDate = QDateTime::fromString(oldVersion.value("date_published").toString(), Qt::ISODate);
                            const auto newDate = QDateTime::fromString(newVersion.value("date_published").toString(), Qt::ISODate);
                            if (oldDate.isValid() && newDate.isValid() && newDate > oldDate &&
                                oldVersion.value("id") != newVersion.value("id")) modUpdates.insert(it.key(), newVersion);
                        }
                        checkingMods = false;
                        if (page == "mods") rebuild();
                    });
            });
    });
    watcher->setFuture(QtConcurrent::run([paths] {
        Hashes result;
        for (const auto& path : paths) result.insert(path, Catalog::modFileId(path));
        return result;
    }));
}
void LauncherWindow::startNextUpdate() {
    if (updateQueue.isEmpty()) return;
    const QString next = updateQueue.takeFirst();
    updateMod(next);
    if (downloading.isEmpty()) updateQueue.clear();
}
void LauncherWindow::updateMod(const QString& path) {
    if (!downloading.isEmpty() || !modUpdates.contains(path)) return;
    const auto files = modUpdates.value(path).value("files").toArray();
    QJsonObject file;
    for (const auto& value : files) {
        const auto candidate = value.toObject();
        if (!candidate.value("filename").toString().endsWith(".jar", Qt::CaseInsensitive)) continue;
        if (file.isEmpty() || candidate.value("primary").toBool()) file = candidate;
        if (candidate.value("primary").toBool()) break;
    }
    const QString name = file.value("filename").toString();
    const QUrl url(file.value("url").toString());
    if (name.isEmpty() || name.contains('/') || name.contains('\\') || !name.endsWith(".jar", Qt::CaseInsensitive) ||
        !url.isValid() || url.scheme() != "https") { notifyError(t("downloadFailed")); return; }
    const bool disabled = path.endsWith(".disabled", Qt::CaseInsensitive);
    const QString target = QDir(QFileInfo(path).absolutePath()).filePath(name + (disabled ? ".disabled" : ""));
    if (target != path && QFile::exists(target)) { notifyError(t("modFileExists")); return; }
    const qint64 expected = file.value("size").toVariant().toLongLong();
    const auto hashes = file.value("hashes").toObject();
    const auto sha512 = QByteArray::fromHex(hashes.value("sha512").toString().toLatin1());
    const auto sha1 = QByteArray::fromHex(hashes.value("sha1").toString().toLatin1());
    downloading = path;
    downloadPercent = 0;
    if (page == "mods") rebuild();
    auto* reply = catalog->get(url, this, [this, path, target, expected, sha512, sha1](const QByteArray& data, int, const QString& error) {
        downloading.clear();
        if (!error.isEmpty() || data.isEmpty() || (expected > 0 && data.size() != expected) ||
            (sha512.size() == 64 && QCryptographicHash::hash(data, QCryptographicHash::Sha512) != sha512) ||
            (sha1.size() == 20 && QCryptographicHash::hash(data, QCryptographicHash::Sha1) != sha1)) {
            updateQueue.clear();
            if (page == "mods") rebuild();
            notifyError(t("downloadFailed"));
            return;
        }
        QSaveFile output(target);
        if (!output.open(QIODevice::WriteOnly) || output.write(data) != data.size() || !output.commit()) {
            updateQueue.clear();
            if (page == "mods") rebuild();
            notifyError(output.errorString());
            return;
        }
        bool removed = true;
        if (target != path) removed = QFile::remove(path);
        modUpdates.remove(path);
        checkedMods.remove(path);
        checkedMods.insert(target);
        addLog("logModUpdated", QFileInfo(target).fileName());
        if (page == "mods") rebuild();
        if (!removed) notifyError(t("oldModKept").arg(path));
        if (!updateQueue.isEmpty()) QTimer::singleShot(0, this, [this] { startNextUpdate(); });
    });
    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (total > 0) downloadPercent = qBound(0, int(100.0 * received / total), 100);
        if (auto* progress = findChild<QProgressBar*>("modProgress")) progress->setValue(downloadPercent);
    });
}
void LauncherWindow::showAccounts() {
    heading(t("accounts"), t("accountsSubtitle"));
    auto* card = panel();
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->addWidget(label(t("offlineAccounts"), "section"));
    layout->addWidget(label(t("offlineDescription"), "muted"));
    auto* selection = new QComboBox;
    selection->addItems(store.offlineAccounts());
    selection->setCurrentText(store.activeAccount());
    selection->setEnabled(!store.offlineAccounts().isEmpty());
    layout->addWidget(selection);
    connect(selection, &QComboBox::currentTextChanged, this, [this](const QString& name) {
        QString error;
        if (!store.setAccounts(store.offlineAccounts(), name, error)) notifyError(error);
        rebuild();
    });
    auto* actions = new QHBoxLayout;
    auto* add = new QPushButton(glyph("plus"), t("addOffline"));
    connect(add, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString name = QInputDialog::getText(this, t("addOffline"), t("accountName"), QLineEdit::Normal, {}, &ok).trimmed();
        if (!ok) return;
        static const QRegularExpression valid("^[A-Za-z0-9_]{3,16}$");
        auto names = store.offlineAccounts();
        if (!valid.match(name).hasMatch()) { notifyError(t("invalidAccountName")); return; }
        if (names.contains(name, Qt::CaseInsensitive)) { notifyError(t("duplicateAccount")); return; }
        names.append(name);
        QString error;
        if (!store.setAccounts(names, name, error)) { notifyError(error); return; }
        addLog("logAccountAdded", name);
        rebuild();
    });
    auto* remove = new QPushButton(glyph("trash"), t("remove"));
    remove->setEnabled(!store.activeAccount().isEmpty());
    connect(remove, &QPushButton::clicked, this, [this] {
        const QString name = store.activeAccount();
        if (!confirm(t("remove"), t("removeAccount").arg(name))) return;
        auto names = store.offlineAccounts();
        names.removeAll(name);
        QString error;
        if (!store.setAccounts(names, names.isEmpty() ? QString() : names.first(), error)) { notifyError(error); return; }
        rebuild();
    });
    actions->addWidget(add);
    actions->addWidget(remove);
    actions->addStretch();
    layout->addLayout(actions);
    auto* skinRow = new QHBoxLayout;
    auto* preview = new QLabel;
    preview->setFixedSize(72, 72);
    preview->setAlignment(Qt::AlignCenter);
    const QString skinPath = QDir(store.root()).filePath("skins/" + store.activeAccount() + ".png");
    const QImage skin(skinPath);
    if (!store.activeAccount().isEmpty() && skin.width() == 64 && (skin.height() == 64 || skin.height() == 32)) {
        QImage head = skin.copy(8, 8, 8, 8).convertToFormat(QImage::Format_ARGB32);
        QPainter painter(&head);
        painter.drawImage(0, 0, skin.copy(40, 8, 8, 8));
        painter.end();
        preview->setPixmap(QPixmap::fromImage(head.scaled(64, 64, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
    } else preview->setText("◇");
    skinRow->addWidget(preview);
    auto* skinControls = new QVBoxLayout;
    skinControls->addWidget(label(t("customSkin"), "section"));
    skinControls->addWidget(label(t("skinDescription"), "muted"));
    auto* chooseSkin = new QPushButton(t("chooseSkin"));
    chooseSkin->setEnabled(!store.activeAccount().isEmpty());
    connect(chooseSkin, &QPushButton::clicked, this, [this] { setAccountSkin(); });
    skinControls->addWidget(chooseSkin, 0, Qt::AlignLeft);
    auto* installSkin = new QPushButton(t("installSkinPack"));
    installSkin->setEnabled(!store.activeAccount().isEmpty() && QFileInfo::exists(skinPath) && !store.instances().isEmpty());
    connect(installSkin, &QPushButton::clicked, this, [this] { installSkinPack(); });
    skinControls->addWidget(installSkin, 0, Qt::AlignLeft);
    skinRow->addLayout(skinControls, 1);
    layout->addLayout(skinRow);
    body->addWidget(card);
    auto* premium = panel();
    auto* premiumLayout = new QVBoxLayout(premium);
    premiumLayout->setContentsMargins(20, 20, 20, 20);
    premiumLayout->addWidget(label(t("premiumAccounts"), "section"));
    premiumLayout->addWidget(label(t("premiumUnavailable"), "muted"));
    body->addWidget(premium);
}
void LauncherWindow::showLogs() {
    heading(t("logs"), t("logsSubtitle"));
    auto* view = new QPlainTextEdit;
    view->setObjectName("logView");
    view->setReadOnly(true);
    view->setMaximumBlockCount(5000);
    view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    view->setMinimumHeight(320);
    QStringList lines;
    for (const auto& entry : logs) lines.append(logLine(trn, entry));
    view->setPlainText(lines.join('\n'));
    view->moveCursor(QTextCursor::End);
    body->addWidget(view, 1);
    auto* copy = new QPushButton(t("copyLogs"));
    connect(copy, &QPushButton::clicked, this, [view] { QApplication::clipboard()->setText(view->toPlainText()); });
    body->addWidget(copy, 0, Qt::AlignLeft);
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
    storageLayout->addWidget(shrinkable(label(QDir::toNativeSeparators(store.root()), "muted")));
    auto* open = new QPushButton(glyph("folder"), t("openFolder"));
    connect(open, &QPushButton::clicked, this, [this] {
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(store.root()))) notifyError(t("openFailed"));
    });
    storageLayout->addWidget(open, 0, Qt::AlignLeft);
    body->addWidget(storage);
    auto* paths = panel();
    auto* pathLayout = new QVBoxLayout(paths);
    pathLayout->setContentsMargins(20, 20, 20, 20);
    pathLayout->addWidget(label(t("gameFiles"), "section"));
    pathLayout->addWidget(label(t("gameFilesDescription"), "muted"));
    auto addPath = [this, pathLayout](const QString& title, const QString& value, bool directory) {
        pathLayout->addWidget(label(title, "muted"));
        auto* row = new QHBoxLayout;
        auto* input = new QLineEdit(value);
        auto* browse = new QPushButton(t("browse"));
        connect(browse, &QPushButton::clicked, this, [this, input, directory] {
            const QString selected = directory
                ? QFileDialog::getExistingDirectory(this, t("selectGameFolder"), input->text())
                : QFileDialog::getOpenFileName(this, t("selectGithubCli"), input->text());
            if (!selected.isEmpty()) input->setText(selected);
        });
        row->addWidget(input, 1); row->addWidget(browse);
        pathLayout->addLayout(row);
        return input;
    };
    auto* minecraft = addPath(t("minecraftFolder"), store.minecraftDirectory(), true);
    auto* gh = addPath(t("githubCli"), store.githubCli(), false);
    gh->setPlaceholderText(t("githubCliPlaceholder"));
    auto* save = new QPushButton(t("save"));
    connect(save, &QPushButton::clicked, this, [this, minecraft, gh] {
        const QString root = minecraft->text().trimmed();
        if (root.isEmpty()) { notifyError(t("selectGameFolder")); return; }
        QString error;
        if (!store.setPaths(root, gh->text().trimmed(), error)) { notifyError(error); return; }
        addLog("logPathsSaved");
        if (auto* saved = centralWidget()->findChild<QLabel*>("pathsSaved")) saved->setVisible(true);
        updater->check(store.githubCli());
    });
    pathLayout->addWidget(save, 0, Qt::AlignLeft);
    auto* saved = label(t("settingsSaved"), "muted");
    saved->setObjectName("pathsSaved");
    saved->setVisible(false);
    pathLayout->addWidget(saved);
    body->addWidget(paths);
    auto* updates = panel();
    auto* updateLayout = new QVBoxLayout(updates);
    updateLayout->setContentsMargins(20, 20, 20, 20);
    updateLayout->addWidget(label(t("launcherUpdates"), "section"));
    auto* status = label({}, "muted");
    status->setObjectName("launcherUpdateStatus");
    updateLayout->addWidget(status);
    auto* progress = new QProgressBar;
    progress->setObjectName("launcherUpdateProgress");
    updateLayout->addWidget(progress);
    auto* updateActions = new QHBoxLayout;
    auto* check = new QPushButton(t("checkLauncherUpdate"));
    check->setObjectName("launcherUpdateCheck");
    connect(check, &QPushButton::clicked, this, [this] { updater->check(store.githubCli()); });
    auto* install = new QPushButton(t("installLauncherUpdate"));
    install->setObjectName("launcherUpdateInstall");
    install->setProperty("variant", "primary");
    connect(install, &QPushButton::clicked, this, [this] {
        if (!gamePreparing && !gameProcess) updater->download();
    });
    updateActions->addWidget(check);
    updateActions->addWidget(install);
    updateActions->addStretch();
    updateLayout->addLayout(updateActions);
    body->addWidget(updates);
}
void LauncherWindow::refreshUpdaterWidgets() {
    if (!centralWidget()) return;
    auto* root = centralWidget();
    const auto state = updater->state();
    if (auto* badge = root->findChild<QPushButton*>("updateBadge"))
        badge->setVisible(state == Updater::Available || state == Updater::Downloading);
    for (auto* play : root->findChildren<QPushButton*>("playButton"))
        play->setEnabled(!gamePreparing && !gameProcess && state != Updater::Downloading);
    if (auto* status = root->findChild<QLabel*>("launcherUpdateStatus")) {
        const QString key = updater->statusKey();
        status->setText(state == Updater::Available ? t(key).arg(updater->version()) : t(key));
    }
    if (auto* check = root->findChild<QPushButton*>("launcherUpdateCheck"))
        check->setEnabled(state != Updater::Checking && state != Updater::Downloading);
    if (auto* install = root->findChild<QPushButton*>("launcherUpdateInstall")) {
        install->setVisible(state == Updater::Available);
        install->setEnabled(!gamePreparing && !gameProcess);
    }
    if (auto* progress = root->findChild<QProgressBar*>("launcherUpdateProgress")) {
        progress->setVisible(state == Updater::Downloading);
        progress->setRange(0, updater->progress() < 0 ? 0 : 100);
        if (updater->progress() >= 0) progress->setValue(updater->progress());
    }
}
void LauncherWindow::installDownloadedUpdate(const QString& path) {
#ifdef Q_OS_WIN
    if (!QProcess::startDetached(path, {})) { notifyError(t("updateOpenFailed")); return; }
    QApplication::quit();
#elif defined(Q_OS_MACOS)
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) { notifyError(t("updateOpenFailed")); return; }
    QApplication::quit();
#else
    const QString current = qEnvironmentVariable("APPIMAGE");
    if (current.isEmpty() || !path.endsWith(".AppImage")) {
        // Opening a local .deb is unreliable across Ubuntu versions, so show the command and stay open.
        QMessageBox info(QMessageBox::Information, t("launcherUpdates"),
            t("updateDebReady").arg("sudo apt install \"" + path + "\""), QMessageBox::NoButton, this);
        info.setTextFormat(Qt::PlainText);
        info.setTextInteractionFlags(Qt::TextSelectableByMouse);
        info.addButton(t("ok"), QMessageBox::AcceptRole);
        info.exec();
        return;
    }
    const auto executable = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
        QFileDevice::ReadGroup | QFileDevice::ExeGroup | QFileDevice::ReadOther | QFileDevice::ExeOther;
    // Replace the running AppImage atomically; if its folder is read-only, run the download instead.
    QString program = path;
    const QString staged = current + ".new";
    QFile::remove(staged);
    if (QFile::copy(path, staged) && QFile::setPermissions(staged, executable) &&
        std::rename(QFile::encodeName(staged).constData(), QFile::encodeName(current).constData()) == 0) {
        program = current;
        QFile::remove(path);
    } else {
        QFile::remove(staged);
        if (!QFile::setPermissions(path, executable)) { notifyError(t("updateOpenFailed")); return; }
    }
    auto environment = QProcessEnvironment::systemEnvironment();
    // These point into the old AppImage mount, which disappears when this process exits.
    for (const char* name : {"APPDIR", "APPIMAGE", "ARGV0", "OWD", "QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH"})
        environment.remove(name);
    QProcess process;
    process.setProgram(program);
    process.setProcessEnvironment(environment);
    if (!process.startDetached()) { notifyError(t("updateOpenFailed")); return; }
    QApplication::quit();
#endif
}
void LauncherWindow::notifyError(const QString& detail) {
    QMessageBox box(QMessageBox::Warning, t("error"), t("errorDescription") + "\n\n" + detail, QMessageBox::NoButton, this);
    box.setTextFormat(Qt::PlainText);
    box.addButton(t("ok"), QMessageBox::AcceptRole);
    box.exec();
}
void LauncherWindow::addLog(const QString& key, const QString& value) {
    logs.append({key, value});
    if (logs.size() > 1000) logs.removeFirst();
    if (page == "logs" && centralWidget()) {
        if (auto* view = centralWidget()->findChild<QPlainTextEdit*>("logView"))
            view->appendPlainText(logLine(trn, logs.last()));
    }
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
    // macOS and Fusion defaults differ, so alignment is set explicitly.
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->setFormAlignment(Qt::AlignLeft | Qt::AlignTop);
    auto* name = new QLineEdit(item.name);
    auto* minecraft = new QComboBox;
    minecraft->setEditable(true);
    minecraft->setInsertPolicy(QComboBox::NoInsert);
    minecraft->addItems({"1.21.1", "1.20.1", "1.19.4"});
    if (!item.minecraft.isEmpty()) minecraft->setEditText(item.minecraft);
    auto* loader = new QComboBox;
    loader->addItems({"Vanilla", "Fabric", "Forge", "NeoForge", "OptiFine"});
    if (loader->findText(item.loader) >= 0) loader->setCurrentText(item.loader);
    auto* loaderVersion = new QComboBox;
    loaderVersion->setEditable(true);
    loaderVersion->setInsertPolicy(QComboBox::NoInsert);
    loaderVersion->setEditText(item.loaderVersion);
    loaderVersion->setEnabled(loader->currentText() != "Vanilla");
    auto* catalogStatus = label(t("catalogLoading"), "muted");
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
    layout->addWidget(catalogStatus);
    bool minecraftChanged = false;
    int loaderRequest = 0;
    QTimer loaderTimer(&dialog);
    loaderTimer.setSingleShot(true);
    auto loadLoader = [&] {
        const QString kind = loader->currentText();
        const QString game = minecraft->currentText().trimmed();
        const auto urls = Catalog::loaderUrls(kind, game);
        if (urls.isEmpty() || game.isEmpty()) return;
        const int request = loaderRequest;
        catalogStatus->setText(t("catalogLoading"));
        catalog->get(QUrl(urls.first()), &dialog, [&, kind, game, request](const QByteArray& data, int, const QString& error) {
            if (request != loaderRequest) return;
            if (!error.isEmpty()) { catalogStatus->setText(t("catalogOffline")); return; }
            const auto versions = Catalog::loaderVersions(kind, game, data);
            const QString selected = loaderVersion->currentText().trimmed();
            const QSignalBlocker block(loaderVersion);
            loaderVersion->clear();
            loaderVersion->addItems(versions);
            if (!selected.isEmpty()) loaderVersion->setEditText(selected);
            catalogStatus->setText(versions.isEmpty() ? t("noLoaderVersions") : t("catalogReady"));
        }, true);
    };
    auto scheduleLoader = [&] {
        ++loaderRequest;
        loaderVersion->setEnabled(loader->currentText() != "Vanilla");
        {
            const QSignalBlocker block(loaderVersion);
            loaderVersion->clear();
            loaderVersion->setEditText({});
        }
        loaderTimer.stop();
        if (loaderVersion->isEnabled()) loaderTimer.start(400);
        else catalogStatus->setText(t("catalogReady"));
    };
    connect(&loaderTimer, &QTimer::timeout, &dialog, loadLoader);
    connect(loader, &QComboBox::currentTextChanged, &dialog, [&](const QString&) { scheduleLoader(); });
    connect(minecraft, &QComboBox::currentTextChanged, &dialog, [&](const QString&) {
        minecraftChanged = true;
        scheduleLoader();
    });
    catalog->get(QUrl("https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"), &dialog,
        [&](const QByteArray& data, int, const QString& error) {
            const auto versions = Catalog::minecraftVersions(data);
            if (!error.isEmpty() || versions.isEmpty()) { catalogStatus->setText(t("catalogOffline")); return; }
            const QString selected = minecraft->currentText().trimmed();
            {
                const QSignalBlocker block(minecraft);
                minecraft->clear();
                minecraft->addItems(versions);
                if ((editing || minecraftChanged) && !selected.isEmpty()) minecraft->setEditText(selected);
            }
            catalogStatus->setText(t("catalogReady"));
            if (!editing && !minecraftChanged && selected != minecraft->currentText()) scheduleLoader();
        }, true);
    if (loaderVersion->isEnabled()) loaderTimer.start(0);
    auto* buttons = new QDialogButtonBox;
    auto* save = buttons->addButton(t("save"), QDialogButtonBox::AcceptRole);
    save->setProperty("variant", "primary");
    buttons->addButton(t("cancel"), QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (name->text().trimmed().isEmpty() || minecraft->currentText().trimmed().isEmpty() ||
            (loader->currentText() != "Vanilla" && loaderVersion->currentText().trimmed().isEmpty())) {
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
    item.minecraft = minecraft->currentText().trimmed();
    item.loader = loader->currentText();
    item.loaderVersion = item.loader == "Vanilla" ? QString() : loaderVersion->currentText().trimmed();
    item.ramMb = ram->value();
    item.javaPath = java->text().trimmed();
    if (item.loader == "OptiFine") {
        if (item.id.isEmpty()) item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        auto* installer = new OptiFineInstaller(catalog, QDir(store.root()).filePath("cache"), this);
        auto* progress = new QProgressDialog(t("optifineInstalling"), {}, 0, 0, this);
        progress->setCancelButton(nullptr);
        progress->setWindowModality(Qt::WindowModal);
        progress->setWindowFlag(Qt::WindowCloseButtonHint, false);
        progress->setMinimumDuration(0);
        progress->setAutoClose(false);
        progress->setAutoReset(false);
        connect(installer, &OptiFineInstaller::progress, progress, [progress](int percent) {
            progress->setRange(0, percent < 0 ? 0 : 100);
            if (percent >= 0) progress->setValue(percent);
        });
        connect(installer, &OptiFineInstaller::finished, this, [this, installer, progress, item, editing]
                (bool success, const QString& key, const QString& detail) {
            progress->close();
            progress->deleteLater();
            installer->deleteLater();
            if (!success) {
                notifyError(t(key) + (detail.isEmpty() ? QString() : "\n" + detail));
                return;
            }
            QString error;
            if (!store.saveInstance(item, error)) { notifyError(error); return; }
            addLog(editing ? "logEdited" : "logCreated", item.name);
            rebuild();
        });
        progress->show();
        installer->install(item, store.minecraftDirectory(), store.instancePath(item.id));
        return;
    }
    QString error;
    if (!store.saveInstance(item, error)) { notifyError(error); return; }
    addLog(editing ? "logEdited" : "logCreated", item.name);
    rebuild();
}
void LauncherWindow::removeInstance(Instance instance) {
    if (!confirm(t("remove"), t("removeConfirm").arg(instance.name))) return;
    QString error;
    if (!store.removeInstance(instance.id, error)) { notifyError(error); return; }
    addLog("logRemoved", instance.name);
    rebuild();
}

void LauncherWindow::searchBrowser() {
    browserTimer->stop();
    bool selected = false;
    for (const auto& instance : store.instances()) if (instance.id == modInstance) selected = true;
    if (!selected) modInstance = store.instances().isEmpty() ? QString() : store.instances().first().id;
    browserLoading = true;
    browserError.clear();
    const int generation = ++browserGeneration;
    QString minecraft, loader;
    if ((browserType == "mod" || browserType == "resourcepack") && browserCompatible) {
        for (const auto& instance : store.instances()) {
            if (instance.id != modInstance) continue;
            if (browserType == "resourcepack" || (instance.loader != "Vanilla" && instance.loader != "OptiFine")) {
                minecraft = instance.minecraft; loader = instance.loader;
            }
            break;
        }
    }
    const QUrl url = Catalog::searchUrl(browserQuery.trimmed(), browserType, minecraft, loader, browserSort, browserOffset);
    if (page == "mods" && browserOpen) renderBrowserResults();
    catalog->get(url, this, [this, generation](const QByteArray& data, int status, const QString& error) {
        if (generation != browserGeneration) return;
        browserLoading = false;
        const auto result = QJsonDocument::fromJson(data).object();
        if (status == 429) browserError = t("browserRateLimited");
        else if (status >= 400) browserError = t("browserHttpError").arg(status);
        else if (!error.isEmpty()) browserError = t("browserNetworkError") + "\n" + error;
        else if (!result.value("hits").isArray()) browserError = t("browserFailed");
        browserHits = result.value("hits").toArray();
        browserTotal = result.value("total_hits").toInt();
        if (page == "mods" && browserOpen) renderBrowserResults();
    });
}

void LauncherWindow::showBrowser() {
    if (modInstance.isEmpty() && !store.instances().isEmpty()) modInstance = store.instances().first().id;
    auto* card = panel();
    auto* controls = new QVBoxLayout(card);
    controls->setContentsMargins(18, 18, 18, 18);
    auto* types = new QComboBox;
    types->addItem(t("projectMods"), "mod");
    types->addItem(t("projectPacks"), "modpack");
    types->addItem(t("resourcePacks"), "resourcepack");
    types->setCurrentIndex(types->findData(browserType));
    controls->addWidget(types);
    connect(types, &QComboBox::currentIndexChanged, this, [this, types](int index) {
        browserType = types->itemData(index).toString(); browserOffset = 0; rebuild(); searchBrowser();
    });
    if (browserType == "mod" || browserType == "resourcepack") {
        auto* selection = new QComboBox;
        for (const auto& instance : store.instances()) {
            selection->addItem(instance.name + " · " + instance.minecraft + " · " + instance.loader, instance.id);
        }
        selection->setPlaceholderText(t("contentNeedsInstance"));
        selection->setCurrentIndex(selection->findData(modInstance));
        controls->addWidget(selection);
        if (store.instances().isEmpty()) controls->addWidget(label(t("contentNeedsInstance"), "muted"));
        connect(selection, &QComboBox::currentIndexChanged, this, [this, selection](int index) {
            modInstance = selection->itemData(index).toString(); browserOffset = 0;
            resetModChecks(); searchBrowser();
        });
        auto* compatible = new QCheckBox(t("browserCompatible"));
        compatible->setChecked(browserCompatible);
        controls->addWidget(compatible);
        connect(compatible, &QCheckBox::toggled, this, [this](bool checked) {
            browserCompatible = checked; browserOffset = 0; searchBrowser();
        });
    }
    auto* search = new QLineEdit(browserQuery);
    search->setPlaceholderText(t("searchModrinth"));
    controls->addWidget(search);
    connect(search, &QLineEdit::textChanged, this, [this](const QString& value) {
        browserQuery = value; browserTimer->start();
    });
    connect(search, &QLineEdit::returnPressed, this, [this] { browserOffset = 0; searchBrowser(); });
    auto* row = new QHBoxLayout;
    auto* sort = new QComboBox;
    sort->addItem(t("sortRelevance"), "relevance");
    sort->addItem(t("sortDownloads"), "downloads");
    sort->addItem(t("sortUpdated"), "updated");
    sort->setCurrentIndex(sort->findData(browserSort));
    connect(sort, &QComboBox::currentIndexChanged, this, [this, sort](int index) {
        browserSort = sort->itemData(index).toString(); browserOffset = 0; searchBrowser();
    });
    auto* submit = new QPushButton(t("searchModrinth"));
    submit->setProperty("variant", "primary");
    connect(submit, &QPushButton::clicked, this, [this] { browserOffset = 0; searchBrowser(); });
    row->addWidget(sort); row->addWidget(submit); row->addStretch();
    controls->addLayout(row);
    body->addWidget(card);
    auto* results = new QWidget;
    browserResultsWidget = results;
    auto* resultsLayout = new QVBoxLayout(results);
    resultsLayout->setContentsMargins(0, 0, 0, 0);
    resultsLayout->setSpacing(16);
    body->addWidget(results);
    renderBrowserResults();
}

void LauncherWindow::renderBrowserResults() {
    if (!browserResultsWidget) return;
    auto* results = qobject_cast<QVBoxLayout*>(browserResultsWidget->layout());
    if (!results) return;
    auto clear = [](auto&& self, QLayout* layout) -> void {
        while (auto* item = layout->takeAt(0)) {
            if (auto* widget = item->widget()) widget->deleteLater();
            if (auto* child = item->layout()) { self(self, child); delete child; }
            else delete item;
        }
    };
    clear(clear, results);
    bool canInstall = false;
    for (const auto& instance : store.instances())
        if (instance.id == modInstance && (browserType == "resourcepack" ||
            (instance.loader != "Vanilla" && instance.loader != "OptiFine"))) canInstall = true;
    if (content->busy()) {
        auto* bar = new QProgressBar;
        bar->setObjectName("contentProgress");
        bar->setRange(0, content->total()); bar->setValue(content->completed());
        results->addWidget(label(t("contentInstalling"), "muted")); results->addWidget(bar);
    }
    if (browserLoading) { results->addWidget(label(t("browserLoading"), "muted")); return; }
    if (!browserError.isEmpty()) {
        results->addWidget(shrinkable(label(browserError, "muted")));
        auto* retry = new QPushButton(t("browserRetry"));
        connect(retry, &QPushButton::clicked, this, [this] { searchBrowser(); });
        results->addWidget(retry, 0, Qt::AlignLeft);
        return;
    }
    if (browserHits.isEmpty()) {
        results->addWidget(label(t("browserEmpty"), "muted"));
        if (browserType != "modpack" && browserCompatible) results->addWidget(label(t("browserEmptyFiltered"), "muted"));
    }
    for (const auto& value : browserHits) {
        const auto hit = value.toObject();
        auto* result = panel();
        auto* layout = new QVBoxLayout(result);
        layout->setContentsMargins(18, 14, 18, 14);
        auto* top = new QHBoxLayout;
        auto* icon = new QLabel;
        icon->setFixedSize(48, 48);
        icon->setAlignment(Qt::AlignCenter);
        icon->setText("◇");
        top->addWidget(icon);
        const QUrl iconUrl(hit.value("icon_url").toString());
        if (iconUrl.scheme() == "https") {
            catalog->getImage(iconUrl, icon, [icon](const QImage& image) {
                if (!image.isNull()) icon->setPixmap(QPixmap::fromImage(image).scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            });
        }
        auto* details = new QVBoxLayout;
        details->addWidget(shrinkable(label(hit.value("title").toString(), "section")));
        details->addWidget(label(t("browserBy").arg(hit.value("author").toString()) + " · " +
            t("browserDownloads").arg(QLocale().toString(hit.value("downloads").toInt())), "muted"));
        top->addLayout(details, 1);
        layout->addLayout(top);
        layout->addWidget(shrinkable(label(hit.value("description").toString())));
        auto* install = new QPushButton(t("install"));
        install->setProperty("variant", "primary");
        install->setEnabled(!content->busy() && (browserType == "modpack" || canInstall));
        connect(install, &QPushButton::clicked, this, [this, hit] { installBrowserProject(hit); });
        layout->addWidget(install, 0, Qt::AlignLeft);
        results->addWidget(result);
    }
    auto* pages = new QHBoxLayout;
    auto* previous = new QPushButton(t("previousPage"));
    auto* next = new QPushButton(t("nextPage"));
    previous->setEnabled(browserOffset > 0); next->setEnabled(browserOffset + 12 < browserTotal);
    connect(previous, &QPushButton::clicked, this, [this] { browserOffset = qMax(0, browserOffset - 12); searchBrowser(); });
    connect(next, &QPushButton::clicked, this, [this] { browserOffset += 12; searchBrowser(); });
    pages->addWidget(previous); pages->addWidget(next); pages->addStretch(); results->addLayout(pages);
}

void LauncherWindow::installBrowserProject(const QJsonObject& project) {
    if (content->busy()) return;
    const QString id = project.value("project_id").toString();
    if (id.isEmpty()) return;
    if (browserType == "modpack") {
        packSaved = false;
        content->installPack(id, project.value("title").toString());
    } else if (browserType == "resourcepack") {
        for (const auto& instance : store.instances()) if (instance.id == modInstance) {
            content->installResourcePack(id, instance.minecraft, QDir(store.instancePath(instance.id)).filePath("resourcepacks"));
            break;
        }
    } else {
        for (const auto& instance : store.instances()) if (instance.id == modInstance) {
            content->installMod(id, instance.minecraft, instance.loader, modsDirectory());
            break;
        }
    }
    if (page == "mods") rebuild();
}

void LauncherWindow::installOptiFine() {
    const QString file = QFileDialog::getOpenFileName(this, t("selectOptiFine"), {}, t("jarFilter"));
    if (file.isEmpty()) return;
    if (!QFileInfo(file).fileName().startsWith("OptiFine", Qt::CaseInsensitive)) {
        notifyError(t("optifineInvalid")); return;
    }
    QString java;
    for (const auto& instance : store.instances()) if (instance.id == modInstance) java = instance.javaPath;
    if (java.isEmpty()) java = QStandardPaths::findExecutable("java");
    if (java.isEmpty() || !QProcess::startDetached(java, {"-jar", file})) {
        notifyError(t("optifineJava")); return;
    }
}

void LauncherWindow::setAccountSkin() {
    const QString account = store.activeAccount();
    if (account.isEmpty()) return;
    const QString file = QFileDialog::getOpenFileName(this, t("chooseSkin"), {}, "PNG (*.png)");
    if (file.isEmpty()) return;
    QImageReader reader(file);
    const QSize size = reader.size();
    if (reader.format().toLower() != "png" || (size != QSize(64, 64) && size != QSize(64, 32))) {
        notifyError(t("skinInvalid")); return;
    }
    const QImage image = reader.read();
    const QString directory = QDir(store.root()).filePath("skins");
    if (image.isNull() || !QDir().mkpath(directory)) { notifyError(t("skinInvalid")); return; }
    QSaveFile output(QDir(directory).filePath(account + ".png"));
    if (!output.open(QIODevice::WriteOnly) || !image.save(&output, "PNG") || !output.commit()) {
        notifyError(output.errorString()); return;
    }
    addLog("skinSaved", account);
    rebuild();
}

void LauncherWindow::installSkinPack() {
    if (store.activeAccount().isEmpty()) return;
    QStringList choices;
    for (const auto& instance : store.instances())
        choices.append(instance.name + " · " + instance.minecraft + " · " + instance.id.left(8));
    bool accepted = false;
    const QString selected = QInputDialog::getItem(this, t("installSkinPack"), t("instanceSelect"), choices, 0, false, &accepted);
    if (!accepted) return;
    const int index = choices.indexOf(selected);
    if (index < 0 || index >= store.instances().size()) return;
    const auto instance = store.instances().at(index);
    const QString directory = store.instancePath(instance.id);
    const QString target = QDir(directory).filePath("resourcepacks/AI-Launcher-Skin.zip");
    if (QFileInfo::exists(target)) {
        if (!confirm(t("installSkinPack"), t("replaceSkinPack"))) return;
    }
    const QString skin = QDir(store.root()).filePath("skins/" + store.activeAccount() + ".png");
    const QString error = Game::createSkinPack(store.minecraftDirectory(), instance.minecraft, skin, directory);
    if (!error.isEmpty()) { notifyError(t(error)); return; }
    addLog("skinPackInstalled", instance.name);
    QMessageBox info(QMessageBox::Information, t("installSkinPack"), t("skinPackReady"), QMessageBox::NoButton, this);
    info.addButton(t("ok"), QMessageBox::AcceptRole);
    info.exec();
}
