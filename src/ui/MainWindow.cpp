#include "ui/MainWindow.h"

#include "io/DatabaseManager.h"
#include "io/LiveFeedFetcher.h"
#include "ui/ComparePage.h"
#include "ui/DemoData.h"
#include "ui/LeaguePage.h"
#include "ui/PlayerProfilePage.h"
#include "ui/PlayerProfileWidget.h"
#include "ui/ScoutingPage.h"

#include <QAbstractItemView>
#include <QButtonGroup>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QMetaType>
#include <QPixmap>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <vector>

namespace {

QString leagueDisplayLabel(const QString& key) {
    const QString k = key.trimmed().toLower();
    if (k == QStringLiteral("epl")) return QStringLiteral("Premier League");
    if (k == QStringLiteral("laliga")) return QStringLiteral("La Liga");
    if (k == QStringLiteral("bundesliga")) return QStringLiteral("Bundesliga");
    if (k == QStringLiteral("seriea")) return QStringLiteral("Serie A");
    return key;
}

QTableWidgetItem* shortlistItem(const QString& text, Qt::Alignment align = Qt::AlignCenter) {
    auto* item = new QTableWidgetItem(text);
    item->setTextAlignment(align | Qt::AlignVCenter);
    return item;
}

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setupUi();
    applyTheme();
}

void MainWindow::setupUi() {
    qRegisterMetaType<std::vector<Team>>("std::vector<Team>");
    qRegisterMetaType<std::vector<Player>>("std::vector<Player>");

    setWindowTitle("SmartFootball");
    resize(1280, 760);
    setMinimumSize(1100, 660);

    m_fetcher = new LiveFeedFetcher(this);

    auto* central = new QWidget(this);
    auto* outerHBox = new QHBoxLayout(central);
    outerHBox->setContentsMargins(0, 0, 0, 0);
    outerHBox->setSpacing(0);

    // Left Navigation Rail
    auto* rail = new QFrame(central);
    rail->setObjectName("navRail");
    rail->setFixedWidth(186);
    auto* railVBox = new QVBoxLayout(rail);
    railVBox->setContentsMargins(0, 14, 0, 14);
    railVBox->setSpacing(4);

    auto* brandTitle = new QLabel("SMARTFOOTBALL", rail);
    brandTitle->setObjectName("brandTitle");
    brandTitle->setContentsMargins(16, 0, 16, 0);
    auto* brandSub = new QLabel("FOOTBALL STATS", rail);
    brandSub->setObjectName("brandSub");
    brandSub->setContentsMargins(16, 0, 16, 12);
    railVBox->addWidget(brandTitle);
    railVBox->addWidget(brandSub);

    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);

    m_pages = new QStackedWidget(central);

    const QString databasePath = DatabaseManager::resolveDefaultDatabasePath();
    QString loadError;
    const bool databaseLoaded = DatabaseManager::loadFromFile(databasePath, m_repository, &loadError);
    if (!databaseLoaded) {
        // Без XML работаем на демо-данных, чтобы профиль и избранное тоже были живыми.
        m_repository.setData(DemoData::teams(), DemoData::players());
    }
    const auto teams = m_repository.teams();
    const auto players = m_repository.players();

    m_leaguePage = new LeaguePage(teams, players, m_pages);
    m_profilePage = new PlayerProfilePage(m_pages);
    QWidget* scoutingArea = createScoutingArea(teams, players);
    m_comparePage = new ComparePage(teams, players, m_pages);

    struct NavSection {
        QString label;
        QWidget* page;
    };
    const std::vector<NavSection> sections = {
        {"League", m_leaguePage},
        {"Scouting", scoutingArea},
        {"Player Profile", m_profilePage},
        {"Compare", m_comparePage},
        {"Shortlist", createShortlistPage()}
    };

    for (int i = 0; i < static_cast<int>(sections.size()); ++i) {
        auto* btn = new QPushButton(sections[i].label, rail);
        btn->setObjectName("navItem");
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        m_navGroup->addButton(btn, i);
        railVBox->addWidget(btn);
        if (i == 0) {
            btn->setChecked(true);
        }

        m_pages->addWidget(sections[i].page);
    }
    railVBox->addStretch(1);

    // Двойной клик по клубу в League -> его игроки в Scouting.
    connect(m_leaguePage, &LeaguePage::teamActivated, this, [this](unsigned int teamId) {
        m_scoutingPage->showTeam(teamId);
        openPage(PageScouting);
    });

    // Двойной клик по игроку в Scouting -> его полный профиль.
    connect(m_scoutingPage, &ScoutingPage::playerActivated, this, [this](unsigned int playerId) {
        selectPlayer(playerId);
        openPage(PageProfile);
    });
    connect(m_profilePage, &PlayerProfilePage::favoriteToggled, this, &MainWindow::toggleFavorite);
    connect(m_profilePage, &PlayerProfilePage::valuationSaved, this, &MainWindow::saveValuation);

#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    connect(m_navGroup, &QButtonGroup::idClicked, m_pages, &QStackedWidget::setCurrentIndex);
#else
    connect(m_navGroup, QOverload<int>::of(&QButtonGroup::buttonClicked),
            m_pages, &QStackedWidget::setCurrentIndex);
#endif

    // Right Main Area: Top Header + Pages + Bottom Status Bar
    auto* mainCol = new QVBoxLayout();
    mainCol->setContentsMargins(0, 0, 0, 0);
    mainCol->setSpacing(0);

    auto* topBar = new QFrame(central);
    topBar->setObjectName("topBar");
    topBar->setFixedHeight(52);
    auto* topHBox = new QHBoxLayout(topBar);
    topHBox->setContentsMargins(18, 8, 18, 8);
    topHBox->setSpacing(10);
    auto* headerTitle = new QLabel("SmartFootball", topBar);
    headerTitle->setObjectName("headerTitle");

    m_leagueBox = new QComboBox(topBar);
    m_leagueBox->setMinimumWidth(150);
    for (const QString& key : m_fetcher->availableLeagues()) {
        m_leagueBox->addItem(leagueDisplayLabel(key), key);
    }
    const int activeLeagueIdx = m_leagueBox->findData(m_fetcher->endpoints().leagueKey);
    if (activeLeagueIdx >= 0) {
        m_leagueBox->setCurrentIndex(activeLeagueIdx);
    }

    m_syncButton = new QPushButton(QStringLiteral("Обновить из сети"), topBar);
    m_syncButton->setObjectName("accentButton");
    m_syncButton->setCursor(Qt::PointingHandCursor);
    connect(m_syncButton, &QPushButton::clicked, this, &MainWindow::syncLiveLeague);

    auto* weekBadge = new QLabel("Live + XML", topBar);
    weekBadge->setObjectName("weekBadge");
    topHBox->addWidget(headerTitle);
    topHBox->addStretch(1);
    topHBox->addWidget(m_leagueBox);
    topHBox->addWidget(m_syncButton);
    topHBox->addWidget(weekBadge);

    auto* statusBar = new QFrame(central);
    statusBar->setObjectName("footerBar");
    auto* statusHBox = new QHBoxLayout(statusBar);
    statusHBox->setContentsMargins(16, 4, 16, 4);
    statusHBox->setSpacing(8);
    const QString databaseStatus = databaseLoaded
        ? QStringLiteral("XML-база загружена")
        : QStringLiteral("Не удалось загрузить XML. Показаны демо-данные");
    m_statusLabel = new QLabel(QStringLiteral("%1 · Клубов %2 · Игроков %3")
                                   .arg(databaseStatus)
                                   .arg(static_cast<int>(teams.size()))
                                   .arg(static_cast<int>(players.size())), statusBar);
    m_statusLabel->setObjectName("footerText");
    m_statusLabel->setToolTip(databaseLoaded ? databasePath : loadError);
    statusHBox->addWidget(m_statusLabel);
    statusHBox->addStretch(1);

    auto* loadButton = new QPushButton(QStringLiteral("Загрузить XML…"), statusBar);
    loadButton->setObjectName("secondaryButton");
    loadButton->setCursor(Qt::PointingHandCursor);
    connect(loadButton, &QPushButton::clicked, this, &MainWindow::loadDatabase);
    statusHBox->addWidget(loadButton);

    auto* saveButton = new QPushButton(QStringLiteral("Сохранить XML…"), statusBar);
    saveButton->setObjectName("secondaryButton");
    saveButton->setCursor(Qt::PointingHandCursor);
    connect(saveButton, &QPushButton::clicked, this, &MainWindow::saveDatabase);
    statusHBox->addWidget(saveButton);

    connect(m_fetcher, &LiveFeedFetcher::leagueDataReady, this,
            [this](const QString& leagueName, const std::vector<Team>& newTeams, const std::vector<Player>& newPlayers) {
                m_syncButton->setEnabled(true);
                m_syncButton->setText(QStringLiteral("Обновить из сети"));
                if (!m_repository.setData(newTeams, newPlayers)) {
                    const QString err = QStringLiteral("Получены некорректные данные от источника.");
                    m_statusLabel->setText(err);
                    QMessageBox::warning(this, QStringLiteral("Обновление из сети"), err);
                    return;
                }
                applyRepositoryData(QStringLiteral("Обновлено из сети (%1)").arg(leagueName));
            });

    connect(m_fetcher, &LiveFeedFetcher::fetchError, this, [this](const QString& error) {
        m_syncButton->setEnabled(true);
        m_syncButton->setText(QStringLiteral("Обновить из сети"));
        m_statusLabel->setText(QStringLiteral("Ошибка загрузки: %1").arg(error));
        QMessageBox::warning(this, QStringLiteral("Обновление из сети"), error);
    });

    connect(m_fetcher, &LiveFeedFetcher::portraitReady, this, [this](unsigned int photoCode, const QString& filePath) {
        const Player* player = m_repository.findPlayerById(m_selectedPlayerId);
        if (!player || player->photoCode != photoCode) {
            return;
        }
        const QPixmap pix(filePath);
        if (!pix.isNull()) {
            m_quickInspect->setPortrait(pix);
            m_profilePage->setPortrait(pix);
        }
    });

    connect(m_fetcher, &LiveFeedFetcher::badgeReady, this, [this](unsigned int badgeCode, const QString& filePath) {
        const Player* player = m_repository.findPlayerById(m_selectedPlayerId);
        const Team* team = player ? m_repository.findTeamById(player->teamId) : nullptr;
        if (!team || team->badgeCode != badgeCode) {
            return;
        }
        const QPixmap pix(filePath);
        if (!pix.isNull()) {
            m_quickInspect->setClubBadge(pix);
        }
    });

    mainCol->addWidget(topBar);
    mainCol->addWidget(m_pages, 1);
    mainCol->addWidget(statusBar);

    outerHBox->addWidget(rail);
    outerHBox->addLayout(mainCol, 1);
    setCentralWidget(central);

    if (m_selectedPlayerId == 0 && !players.empty()) {
        m_selectedPlayerId = players.front().id;
    }
    refreshShortlist();
    refreshPlayerViews();
}

QWidget* MainWindow::createScoutingArea(const std::vector<Team>& teams, const std::vector<Player>& players) {
    auto* area = new QWidget(m_pages);
    auto* row = new QHBoxLayout(area);
    row->setContentsMargins(0, 0, 20, 0);
    row->setSpacing(0);

    m_scoutingPage = new ScoutingPage(teams, players, area);
    row->addWidget(m_scoutingPage, 1);

    // Справа — карточка быстрого отчёта по выбранному игроку.
    auto* inspectColumn = new QVBoxLayout();
    inspectColumn->setContentsMargins(0, 18, 0, 18);
    inspectColumn->setSpacing(10);
    m_quickInspect = new PlayerProfileWidget(area);
    m_quickInspect->setFixedWidth(345);
    m_openProfileButton = new QPushButton("Открыть полный профиль", area);
    m_openProfileButton->setObjectName("accentButton");
    m_openProfileButton->setCursor(Qt::PointingHandCursor);
    inspectColumn->addWidget(m_quickInspect, 1);
    inspectColumn->addWidget(m_openProfileButton);
    row->addLayout(inspectColumn);

    connect(m_scoutingPage, &ScoutingPage::playerSelected, this, &MainWindow::selectPlayer);
    connect(m_quickInspect, &PlayerProfileWidget::favoriteToggled, this, &MainWindow::toggleFavorite);
    connect(m_openProfileButton, &QPushButton::clicked, this, [this]() { openPage(PageProfile); });
    return area;
}

void MainWindow::selectPlayer(unsigned int playerId) {
    m_selectedPlayerId = playerId;
    refreshPlayerViews();
}

QWidget* MainWindow::createShortlistPage() {
    auto* page = new QWidget(m_pages);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);

    auto* card = new QFrame(page);
    card->setObjectName("card");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(22, 20, 22, 20);
    cardLayout->setSpacing(10);

    auto* title = new QLabel(QStringLiteral("Shortlist"), card);
    title->setObjectName("pageTitle");
    m_shortlistHint = new QLabel(card);
    m_shortlistHint->setObjectName("pageBody");

    m_shortlistTable = new QTableWidget(0, 6, card);
    m_shortlistTable->setHorizontalHeaderLabels(
        {QStringLiteral("Игрок"), QStringLiteral("Клуб"), QStringLiteral("Поз."),
         QStringLiteral("Рейтинг"), QStringLiteral("Стоимость"), QStringLiteral("Заметка")});
    m_shortlistTable->verticalHeader()->setVisible(false);
    m_shortlistTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_shortlistTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_shortlistTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_shortlistTable->setAlternatingRowColors(true);
    m_shortlistTable->setShowGrid(false);
    m_shortlistTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_shortlistTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Stretch);

    connect(m_shortlistTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        const QTableWidgetItem* item = m_shortlistTable->item(row, 0);
        if (item != nullptr) {
            selectPlayer(item->data(Qt::UserRole).toUInt());
            openPage(PageProfile);
        }
    });

    cardLayout->addWidget(title);
    cardLayout->addWidget(m_shortlistHint);
    cardLayout->addWidget(m_shortlistTable, 1);
    layout->addWidget(card, 1);
    return page;
}

void MainWindow::toggleFavorite(unsigned int playerId) {
    if (m_repository.toggleFavorite(playerId)) {
        refreshShortlist();
        refreshPlayerViews();
    }
}

void MainWindow::saveValuation(unsigned int playerId, double rating, double marketValueM, const QString& note) {
    if (!m_repository.updatePlayerValuation(playerId, rating, marketValueM, note)) {
        QMessageBox::warning(this, QStringLiteral("Скаутский отчёт"),
                             QStringLiteral("Не удалось сохранить: рейтинг должен быть от 0 до 10, "
                                            "стоимость — не меньше 0."));
        return;
    }
    // Обновляем таблицы League, Scouting, Compare и Shortlist после правки оценки.
    m_leaguePage->setData(m_repository.teams(), m_repository.players());
    m_scoutingPage->setPlayers(m_repository.players());
    m_comparePage->setData(m_repository.teams(), m_repository.players());
    refreshShortlist();
    refreshPlayerViews();
}

void MainWindow::refreshPlayerViews() {
    const Player* player = m_repository.findPlayerById(m_selectedPlayerId);
    const QString club = player ? teamName(player->teamId) : QString();
    m_quickInspect->setPortrait(QPixmap());
    m_quickInspect->setClubBadge(QPixmap());
    m_profilePage->setPortrait(QPixmap());

    m_quickInspect->setPlayer(player, club);
    m_openProfileButton->setEnabled(player != nullptr);
    m_profilePage->setPlayer(player, club);

    if (player && m_fetcher) {
        if (player->photoCode > 0) {
            m_fetcher->requestPortrait(player->photoCode);
        }
        if (const Team* team = m_repository.findTeamById(player->teamId); team && team->badgeCode > 0) {
            m_fetcher->requestTeamBadge(team->badgeCode);
        }
    }
}

void MainWindow::refreshShortlist() {
    if (!m_shortlistTable) {
        return;
    }
    std::vector<Player> favs;
    for (const Player& player : m_repository.players()) {
        if (player.isFavorite) {
            favs.push_back(player);
        }
    }

    m_shortlistTable->setRowCount(static_cast<int>(favs.size()));
    for (int row = 0; row < static_cast<int>(favs.size()); ++row) {
        const Player& player = favs[row];
        auto* nameItem = shortlistItem(player.displayFullName(), Qt::AlignLeft);
        nameItem->setData(Qt::UserRole, player.id);

        m_shortlistTable->setItem(row, 0, nameItem);
        m_shortlistTable->setItem(row, 1, shortlistItem(teamName(player.teamId), Qt::AlignLeft));
        m_shortlistTable->setItem(row, 2, shortlistItem(player.position));
        m_shortlistTable->setItem(row, 3, shortlistItem(QString::number(player.rating, 'f', 2)));
        m_shortlistTable->setItem(row, 4, shortlistItem(player.formattedMarketValue()));
        m_shortlistTable->setItem(row, 5, shortlistItem(player.scoutNote.isEmpty() ? QStringLiteral("—") : player.scoutNote, Qt::AlignLeft));
    }

    m_shortlistHint->setText(favs.empty()
        ? QStringLiteral("Список избранного пуст. Отметьте звёздочку в карточке игрока.")
        : QStringLiteral("В шорт-листе игроков: %1. Двойной клик открывает полный профиль.").arg(static_cast<int>(favs.size())));
}

QString MainWindow::teamName(unsigned int teamId) const {
    const Team* team = m_repository.findTeamById(teamId);
    return team ? team->name : QStringLiteral("—");
}

void MainWindow::syncLiveLeague() {
    if (!m_fetcher || m_fetcher->isSyncing()) {
        return;
    }
    QString err;
    const QString leagueKey = m_leagueBox->currentData().toString();
    if (!m_fetcher->selectLeague(leagueKey, &err)) {
        QMessageBox::warning(this, QStringLiteral("Выбор лиги"), err);
        return;
    }
    m_syncButton->setEnabled(false);
    m_syncButton->setText(QStringLiteral("Загрузка…"));
    m_statusLabel->setText(QStringLiteral("Загрузка %1 из сети…").arg(m_leagueBox->currentText()));
    m_fetcher->fetchLiveLeagueData();
}

void MainWindow::loadDatabase() {
    const QString startDir = QDir(QStringLiteral("data")).exists() ? QStringLiteral("data") : QString();
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Загрузить базу лиги"),
                                                      startDir, QStringLiteral("Файлы XML (*.xml)"));
    if (path.isEmpty()) {
        return;
    }
    LeagueRepository loaded;
    QString error;
    if (!DatabaseManager::loadFromFile(path, loaded, &error)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка загрузки XML"), error);
        return;
    }
    m_repository = loaded;
    applyRepositoryData(QStringLiteral("Загружено из XML (%1)").arg(QFileInfo(path).fileName()), path);
}

void MainWindow::applyRepositoryData(const QString& statusText, const QString& tooltip) {
    const auto& teams = m_repository.teams();
    const auto& players = m_repository.players();

    m_leaguePage->setData(teams, players);
    m_scoutingPage->setData(teams, players);
    m_comparePage->setData(teams, players);

    if (m_repository.findPlayerById(m_selectedPlayerId) == nullptr) {
        m_selectedPlayerId = players.empty() ? 0 : players.front().id;
    }
    m_statusLabel->setText(QStringLiteral("%1 · Клубов %2 · Игроков %3")
                               .arg(statusText)
                               .arg(static_cast<int>(teams.size()))
                               .arg(static_cast<int>(players.size())));
    m_statusLabel->setToolTip(tooltip);
    refreshShortlist();
    refreshPlayerViews();
}

void MainWindow::saveDatabase() {
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Сохранить базу лиги"),
                                                     QStringLiteral("league-copy.xml"),
                                                     QStringLiteral("Файлы XML (*.xml)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!DatabaseManager::saveToFile(path, m_repository, &error)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка сохранения XML"), error);
        return;
    }
    QMessageBox::information(this, QStringLiteral("База лиги"), QStringLiteral("База сохранена."));
}

void MainWindow::openPage(int index) {
    if (QAbstractButton* btn = m_navGroup->button(index)) {
        btn->setChecked(true);
    }
    m_pages->setCurrentIndex(index);
}

void MainWindow::applyTheme() {
    setStyleSheet(
        "QMainWindow, QWidget { background-color: #14121f; color: #e2e8f0; font-family: 'Segoe UI', sans-serif; font-size: 9pt; }"
        "QLabel { background-color: transparent; }"
        "QFrame#navRail { background-color: #1b1829; border-right: 1px solid #312c4a; }"
        "QFrame#topBar { background-color: #1b1829; border-bottom: 1px solid #312c4a; }"
        "QFrame#footerBar { background-color: #110f1a; border-top: 1px solid #2a2540; }"
        "QFrame#card { background-color: #1f1c2e; border: 1px solid #312c4a; border-radius: 8px; }"

        "QLabel#brandTitle { color: #f8fafc; font-size: 12pt; font-weight: bold; letter-spacing: 1px; }"
        "QLabel#brandSub { color: #a78bfa; font-size: 8pt; font-weight: bold; letter-spacing: 1px; }"
        "QLabel#headerTitle { color: #f8fafc; font-size: 11.5pt; font-weight: bold; }"
        "QLabel#weekBadge { background-color: #7c3aed; color: #ffffff; border-radius: 5px; padding: 4px 10px; font-weight: bold; font-size: 8.5pt; }"
        "QLabel#pageTitle { color: #f8fafc; font-size: 15pt; font-weight: bold; }"
        "QLabel#pageSubtitle { color: #a78bfa; font-size: 10pt; font-weight: bold; }"
        "QLabel#pageBody { color: #cbd5e1; font-size: 9.5pt; }"
        "QLabel#footerText { color: #94a3b8; font-size: 8.5pt; }"

        "QPushButton#navItem { background-color: transparent; border: none; border-left: 3px solid transparent; border-radius: 0px; text-align: left; padding: 11px 16px; color: #94a3b8; font-size: 9.5pt; font-weight: bold; }"
        "QPushButton#navItem:hover { background-color: #231f36; color: #f8fafc; }"
        "QPushButton#navItem:checked { background-color: #2c2447; color: #ffffff; border-left: 3px solid #a78bfa; }"

        // Week 2: поля фильтров, кнопка сброса и таблицы
        "QLineEdit, QComboBox { background-color: #14121f; border: 1px solid #312c4a; border-radius: 5px; padding: 5px 8px; color: #e2e8f0; min-height: 18px; }"
        "QLineEdit:focus, QComboBox:focus { border: 1px solid #a78bfa; }"
        "QComboBox::drop-down { border: none; width: 18px; }"
        "QComboBox QAbstractItemView { background-color: #1f1c2e; border: 1px solid #312c4a; selection-background-color: #2c2447; color: #e2e8f0; }"
        "QPushButton#secondaryButton { background-color: #2c2447; border: 1px solid #4c3d7a; border-radius: 5px; padding: 6px 14px; color: #e2e8f0; font-weight: bold; }"
        "QPushButton#secondaryButton:hover { background-color: #3b2f63; }"
        "QPushButton#accentButton { background-color: #7c3aed; border: 1px solid #8b5cf6; border-radius: 5px; padding: 7px 14px; color: #ffffff; font-weight: bold; }"
        "QPushButton#accentButton:hover { background-color: #6d28d9; }"
        "QPushButton#accentButton:disabled, QPushButton#secondaryButton:disabled { background-color: #171424; border-color: #242038; color: #475569; }"
        "QTableWidget { background-color: #1b1829; alternate-background-color: #211d33; border: 1px solid #312c4a; border-radius: 6px; selection-background-color: #4c1d95; selection-color: #ffffff; }"
        "QHeaderView::section { background-color: #1b1829; color: #a78bfa; padding: 6px 4px; border: none; border-bottom: 1px solid #312c4a; font-weight: bold; }"
        "QTableCornerButton::section { background-color: #1b1829; border: none; }"
        // Week 3: профиль игрока в стиле FootScout
        "PlayerProfileWidget, FmAnalyticsWidget { background-color: transparent; }"
        "QFrame#innerTile { background-color: #161425; border: 1px solid #2c2745; border-radius: 6px; }"
        "QFrame#metricBox { background-color: #161425; border: 1px solid #312c4a; border-radius: 7px; }"
        "QLabel#sectionTitle { color: #c4b5fd; font-size: 8.5pt; font-weight: bold; letter-spacing: 0.5px; }"
        "QLabel#mutedLabel { color: #94a3b8; font-size: 8.5pt; }"
        "QLabel#kpiValue { color: #f8fafc; font-size: 14pt; font-weight: bold; }"
        "QLabel#playerHeroName { color: #f8fafc; font-size: 16pt; font-weight: bold; }"
        "QLabel#fmStarsLabel { color: #fbbf24; font-size: 9.5pt; font-weight: bold; }"
        "QLabel#heroRating { color: #22c55e; font-size: 17pt; font-weight: bold; }"
        "QLabel#heroValue { color: #fbbf24; font-size: 16pt; font-weight: bold; }"
        "QLabel#portraitBox { background-color: #14121f; border: 1px solid #312c4a; border-radius: 8px; color: #64748b; font-weight: bold; }"
        "QDoubleSpinBox, QPlainTextEdit { background-color: #14121f; border: 1px solid #312c4a; border-radius: 5px; padding: 5px 8px; color: #e2e8f0; }"
        "QDoubleSpinBox:focus, QPlainTextEdit:focus { border: 1px solid #a78bfa; }"
        "QScrollBar:vertical { background: #1b1829; width: 10px; margin: 0px; }"
        "QScrollBar::handle:vertical { background: #3b2f63; border-radius: 4px; min-height: 24px; }"
        "QScrollBar::handle:vertical:hover { background: #a78bfa; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }"
        "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }"
        "QScrollBar:horizontal { background: #1b1829; height: 10px; margin: 0px; }"
        "QScrollBar::handle:horizontal { background: #3b2f63; border-radius: 4px; min-width: 24px; }"
        "QScrollBar::handle:horizontal:hover { background: #a78bfa; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; }"
        "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: none; }"
    );
}
