#include "ui/MainWindow.h"

#include "io/DatabaseManager.h"
#include "ui/ComparePage.h"
#include "ui/DemoData.h"
#include "ui/LeaguePage.h"
#include "ui/PlayerProfilePage.h"
#include "ui/PlayerProfileWidget.h"
#include "ui/ScoutingPage.h"

#include <QButtonGroup>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <vector>

namespace {

QWidget* createSectionPage(const QString& title,
                           const QString& placeholderText,
                           QWidget* parent) {
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(20, 18, 20, 18);

    auto* card = new QFrame(page);
    card->setObjectName("card");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(22, 20, 22, 20);
    cardLayout->setSpacing(10);

    auto* heading = new QLabel(title, card);
    heading->setObjectName("pageTitle");

    auto* body = new QLabel(placeholderText, card);
    body->setObjectName("pageBody");
    body->setWordWrap(true);

    cardLayout->addWidget(heading);
    cardLayout->addWidget(body);
    cardLayout->addStretch(1);

    layout->addWidget(card, 1);
    return page;
}

}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setupUi();
    applyTheme();
}

void MainWindow::setupUi() {
    setWindowTitle("SmartFootball");
    resize(1280, 760);
    setMinimumSize(1100, 660);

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

    auto* leaguePage = new LeaguePage(teams, players, m_pages);
    m_profilePage = new PlayerProfilePage(m_pages);
    QWidget* scoutingArea = createScoutingArea(teams, players);
    auto* comparePage = new ComparePage(teams, players, m_pages);

    struct NavSection {
        QString label;
        QWidget* page;
    };
    const std::vector<NavSection> sections = {
        {"League", leaguePage},
        {"Scouting", scoutingArea},
        {"Player Profile", m_profilePage},
        {"Compare", comparePage},
        {"Shortlist", createSectionPage("Shortlist", "Планируется список избранного.", m_pages)}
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
    connect(leaguePage, &LeaguePage::teamActivated, this, [this](unsigned int teamId) {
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
    auto* headerTitle = new QLabel("SmartFootball", topBar);
    headerTitle->setObjectName("headerTitle");
    auto* weekBadge = new QLabel("Week 4 Integration", topBar);
    weekBadge->setObjectName("weekBadge");
    topHBox->addWidget(headerTitle);
    topHBox->addStretch(1);
    topHBox->addWidget(weekBadge);

    auto* statusBar = new QFrame(central);
    statusBar->setObjectName("footerBar");
    auto* statusHBox = new QHBoxLayout(statusBar);
    statusHBox->setContentsMargins(16, 4, 16, 4);
    const QString databaseStatus = databaseLoaded
        ? QStringLiteral("XML-база загружена")
        : QStringLiteral("Не удалось загрузить XML. Показаны демо-данные");
    auto* statusLbl = new QLabel(QStringLiteral("%1 · Клубов %2 · Игроков %3")
                                    .arg(databaseStatus)
                                    .arg(static_cast<int>(teams.size()))
                                    .arg(static_cast<int>(players.size())), statusBar);
    statusLbl->setObjectName("footerText");
    statusLbl->setToolTip(databaseLoaded ? databasePath : loadError);
    statusHBox->addWidget(statusLbl);
    statusHBox->addStretch(1);
    if (databaseLoaded) {
        auto* saveButton = new QPushButton(QStringLiteral("Сохранить XML…"), statusBar);
        saveButton->setObjectName("secondaryButton");
        connect(saveButton, &QPushButton::clicked, this, &MainWindow::saveDatabase);
        statusHBox->addWidget(saveButton);
    }

    mainCol->addWidget(topBar);
    mainCol->addWidget(m_pages, 1);
    mainCol->addWidget(statusBar);

    outerHBox->addWidget(rail);
    outerHBox->addLayout(mainCol, 1);
    setCentralWidget(central);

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

void MainWindow::toggleFavorite(unsigned int playerId) {
    if (m_repository.toggleFavorite(playerId)) {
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
    // Таблица Scouting должна показать новый рейтинг и стоимость.
    m_scoutingPage->setPlayers(m_repository.players());
    refreshPlayerViews();
}

void MainWindow::refreshPlayerViews() {
    const Player* player = m_repository.findPlayerById(m_selectedPlayerId);
    const QString club = player ? teamName(player->teamId) : QString();
    m_quickInspect->setPlayer(player, club);
    m_openProfileButton->setEnabled(player != nullptr);
    m_profilePage->setPlayer(player, club);
}

QString MainWindow::teamName(unsigned int teamId) const {
    const Team* team = m_repository.findTeamById(teamId);
    return team ? team->name : QStringLiteral("—");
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
