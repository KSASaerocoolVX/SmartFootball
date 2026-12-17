#include "ui/ComparePage.h"

#include "ui/FmAnalyticsWidget.h"

#include <QAbstractItemView>
#include <QColor>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <variant>

static QTableWidgetItem* makeItem(const QString& text, Qt::Alignment alignment = Qt::AlignCenter) {
    auto* result = new QTableWidgetItem(text);
    result->setTextAlignment(alignment | Qt::AlignVCenter);
    return result;
}

ComparePage::ComparePage(const std::vector<Team>& teams,
                         const std::vector<Player>& players,
                         QWidget* parent)
    : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    // --- Выбор игроков A и B ---
    auto* selectCard = new QFrame(this);
    selectCard->setObjectName("card");
    auto* selectBox = new QVBoxLayout(selectCard);
    selectBox->setContentsMargins(22, 16, 22, 16);
    selectBox->setSpacing(10);

    auto* title = new QLabel("Compare", selectCard);
    title->setObjectName("pageTitle");

    auto* firstTag = new QLabel("Игрок A:", selectCard);
    firstTag->setObjectName("playerATag");
    m_firstBox = new QComboBox(selectCard);
    m_firstBox->setObjectName("compareFirstPlayer");
    m_firstBox->setAccessibleName("Первый игрок для сравнения");
    m_firstBox->setMaxVisibleItems(20);

    m_swapButton = new QPushButton("⇄ Поменять", selectCard);
    m_swapButton->setObjectName("secondaryButton");
    m_swapButton->setCursor(Qt::PointingHandCursor);

    auto* secondTag = new QLabel("Игрок B:", selectCard);
    secondTag->setObjectName("playerBTag");
    m_secondBox = new QComboBox(selectCard);
    m_secondBox->setObjectName("compareSecondPlayer");
    m_secondBox->setAccessibleName("Второй игрок для сравнения");
    m_secondBox->setMaxVisibleItems(20);

    auto* selectRow = new QHBoxLayout();
    selectRow->setSpacing(10);
    selectRow->addWidget(firstTag);
    selectRow->addWidget(m_firstBox, 1);
    selectRow->addWidget(m_swapButton);
    selectRow->addWidget(secondTag);
    selectRow->addWidget(m_secondBox, 1);

    m_statusLabel = new QLabel(selectCard);
    m_statusLabel->setObjectName("pageBody");
    m_statusLabel->setWordWrap(true);

    selectBox->addWidget(title);
    selectBox->addLayout(selectRow);
    selectBox->addWidget(m_statusLabel);
    layout->addWidget(selectCard);

    // --- Слева: карточки «A против B» и радар атрибутов ---
    auto* vsCard = new QFrame(this);
    vsCard->setObjectName("card");
    auto* vsRow = new QHBoxLayout(vsCard);
    vsRow->setContentsMargins(14, 10, 14, 10);
    vsRow->setSpacing(12);
    vsRow->addLayout(createPlayerHeader(m_firstPortrait, m_firstName, m_firstMeta, "portraitA", vsCard), 1);
    auto* vsPill = new QLabel("VS", vsCard);
    vsPill->setObjectName("vsPill");
    vsPill->setAlignment(Qt::AlignCenter);
    vsPill->setFixedSize(36, 26);
    vsRow->addWidget(vsPill);
    vsRow->addLayout(createPlayerHeader(m_secondPortrait, m_secondName, m_secondMeta, "portraitB", vsCard), 1);

    m_analytics = new FmAnalyticsWidget(this);
    m_analytics->setShowPitch(false);

    auto* leftColumn = new QVBoxLayout();
    leftColumn->setSpacing(12);
    leftColumn->addWidget(vsCard);
    leftColumn->addWidget(m_analytics, 1);

    // --- Справа: таблица показателей с преимуществом ---
    auto* tableCard = new QFrame(this);
    tableCard->setObjectName("card");
    auto* tableBox = new QVBoxLayout(tableCard);
    tableBox->setContentsMargins(16, 14, 16, 14);
    tableBox->setSpacing(10);

    auto* tableTitle = new QLabel("ПОКАЗАТЕЛИ СЕЗОНА", tableCard);
    tableTitle->setObjectName("sectionTitle");

    m_table = new QTableWidget(0, 4, tableCard);
    m_table->setObjectName("comparisonTable");
    m_table->setHorizontalHeaderLabels({"Показатель", "Игрок A", "Игрок B", "Преимущество"});
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(34);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setFocusPolicy(Qt::NoFocus);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);

    tableBox->addWidget(tableTitle);
    tableBox->addWidget(m_table, 1);

    auto* body = new QHBoxLayout();
    body->setSpacing(12);
    body->addLayout(leftColumn, 5);
    body->addWidget(tableCard, 5);
    layout->addLayout(body, 1);

    connect(m_firstBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ComparePage::refreshComparison);
    connect(m_secondBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ComparePage::refreshComparison);
    connect(m_swapButton, &QPushButton::clicked, this, &ComparePage::swapPlayers);

    setData(teams, players);
}

QHBoxLayout* ComparePage::createPlayerHeader(QLabel*& portrait, QLabel*& name, QLabel*& meta,
                                             const QString& portraitStyle, QWidget* parent) {
    portrait = new QLabel(parent);
    portrait->setObjectName(portraitStyle);
    portrait->setFixedSize(52, 64);
    portrait->setAlignment(Qt::AlignCenter);

    name = new QLabel(parent);
    name->setObjectName("compareName");
    name->setWordWrap(true);
    meta = new QLabel(parent);
    meta->setObjectName("mutedLabel");
    meta->setWordWrap(true);

    auto* textColumn = new QVBoxLayout();
    textColumn->setSpacing(2);
    textColumn->addWidget(name);
    textColumn->addWidget(meta);
    textColumn->addStretch(1);

    auto* row = new QHBoxLayout();
    row->setSpacing(10);
    row->addWidget(portrait);
    row->addLayout(textColumn, 1);
    return row;
}

void ComparePage::setData(const std::vector<Team>& teams, const std::vector<Player>& players) {
    // Запоминаем пару, чтобы после правки оценки или загрузки XML она не сбрасывалась.
    const unsigned int firstId = m_firstBox->currentData().toUInt();
    const unsigned int secondId = m_secondBox->currentData().toUInt();

    m_teamNames.clear();
    for (const Team& team : teams) {
        m_teamNames[team.id] = team.name;
    }
    m_scout.setPlayers(players);

    // В списках выбора сначала игроки с самым высоким рейтингом.
    std::vector<Player> sorted = players;
    std::sort(sorted.begin(), sorted.end(), [](const Player& a, const Player& b) {
        return a.rating != b.rating ? a.rating > b.rating : a.name < b.name;
    });

    {
        const QSignalBlocker firstBlocker(m_firstBox);
        const QSignalBlocker secondBlocker(m_secondBox);
        m_firstBox->clear();
        m_secondBox->clear();
        for (const Player& player : sorted) {
            const QString label = QString("%1 · %2 · %3")
                                      .arg(player.name, teamName(player.teamId), player.position);
            m_firstBox->addItem(label, player.id);
            m_secondBox->addItem(label, player.id);
        }
    }
    selectPair(firstId, secondId);
}

void ComparePage::comparePlayer(unsigned int playerId) {
    selectPair(playerId, m_secondBox->currentData().toUInt());
}

void ComparePage::swapPlayers() {
    selectPair(m_secondBox->currentData().toUInt(), m_firstBox->currentData().toUInt());
}

void ComparePage::selectPair(unsigned int firstId, unsigned int secondId) {
    {
        const QSignalBlocker firstBlocker(m_firstBox);
        const QSignalBlocker secondBlocker(m_secondBox);

        int firstIndex = m_firstBox->findData(firstId);
        if (firstIndex < 0) {
            firstIndex = 0;
        }
        m_firstBox->setCurrentIndex(firstIndex);

        // Списки A и B одинаковые, поэтому совпадение индексов — это один и тот же игрок.
        int secondIndex = m_secondBox->findData(secondId);
        if (secondIndex < 0 || secondIndex == firstIndex) {
            secondIndex = firstIndex == 0 ? 1 : 0;
        }
        if (secondIndex < m_secondBox->count()) {
            m_secondBox->setCurrentIndex(secondIndex);
        }
    }
    refreshComparison();
}

void ComparePage::setPortrait(unsigned int photoCode, const QPixmap& portrait) {
    if (photoCode == 0 || portrait.isNull()) {
        return;
    }
    const QPixmap scaled = portrait.scaled(48, 60, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (photoCode == m_firstPhotoCode) {
        m_firstPortrait->setPixmap(scaled);
    }
    if (photoCode == m_secondPhotoCode) {
        m_secondPortrait->setPixmap(scaled);
    }
}

void ComparePage::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    requestPortraits();
}

void ComparePage::requestPortraits() {
    if (m_firstPhotoCode > 0) {
        emit portraitRequested(m_firstPhotoCode);
    }
    if (m_secondPhotoCode > 0 && m_secondPhotoCode != m_firstPhotoCode) {
        emit portraitRequested(m_secondPhotoCode);
    }
}

QString ComparePage::teamName(unsigned int teamId) const {
    const auto it = m_teamNames.find(teamId);
    return it == m_teamNames.end() ? QString("Клуб не найден") : it->second;
}

void ComparePage::showPlayerHeader(const Player& player, QLabel* portrait, QLabel* name, QLabel* meta) {
    portrait->setPixmap(QPixmap());
    portrait->setText(player.position);
    name->setText(player.displayFullName());
    meta->setText(QString("%1 · %2 · %3 · %4")
                      .arg(teamName(player.teamId), player.position,
                           QString::number(player.rating, 'f', 2), player.formattedMarketValue()));
}

void ComparePage::clearPlayerHeaders() {
    m_firstPhotoCode = 0;
    m_secondPhotoCode = 0;
    for (QLabel* portrait : {m_firstPortrait, m_secondPortrait}) {
        portrait->setPixmap(QPixmap());
        portrait->setText("?");
    }
    m_firstName->setText("—");
    m_secondName->setText("—");
    m_firstMeta->setText("Выберите игрока выше");
    m_secondMeta->setText("Выберите игрока выше");
}

void ComparePage::showError(const QString& message) {
    m_statusLabel->setText(QString("Ошибка сравнения: %1").arg(message));
    m_table->setRowCount(0);
    m_table->setEnabled(false);
    m_swapButton->setEnabled(false);
    clearPlayerHeaders();
    m_analytics->setPlayers(nullptr);
}

void ComparePage::refreshComparison() {
    if (m_firstBox->currentIndex() < 0 || m_secondBox->currentIndex() < 0) {
        showError("В базе нет игроков для сравнения.");
        return;
    }

    const auto result = m_scout.comparePlayers(m_firstBox->currentData().toLongLong(),
                                               m_secondBox->currentData().toLongLong());
    const auto* comparison = std::get_if<PlayerComparison>(&result);
    if (comparison == nullptr) {
        showError(std::get<QString>(result));
        return;
    }

    const Player& first = comparison->first;
    const Player& second = comparison->second;
    showPlayerHeader(first, m_firstPortrait, m_firstName, m_firstMeta);
    showPlayerHeader(second, m_secondPortrait, m_secondName, m_secondMeta);
    m_firstPhotoCode = first.photoCode;
    m_secondPhotoCode = second.photoCode;
    if (isVisible()) {
        requestPortraits();  // скрытая страница запросит портреты при показе
    }
    m_analytics->setPlayers(&first, &second);
    m_swapButton->setEnabled(true);

    // Первые семь разниц считает ScoutController, остальные — простая разность A − B.
    struct Row {
        QString label;
        double first;
        double second;
        double difference;
        int decimals;
    };
    const std::vector<Row> rows = {
        {"Рейтинг", first.rating, second.rating, comparison->ratingDifference, 2},
        {"Стоимость, €M", first.marketValueM, second.marketValueM, comparison->marketValueDifferenceM, 1},
        {"Голы", static_cast<double>(first.goals), static_cast<double>(second.goals),
         static_cast<double>(comparison->goalsDifference), 0},
        {"Ассисты", static_cast<double>(first.assists), static_cast<double>(second.assists),
         static_cast<double>(comparison->assistsDifference), 0},
        {"xG", first.xG, second.xG, comparison->xGDifference, 2},
        {"xA", first.xA, second.xA, comparison->xADifference, 2},
        {"Г+А", static_cast<double>(first.goalContributions()), static_cast<double>(second.goalContributions()),
         static_cast<double>(comparison->goalContributionsDifference), 0},
        {"Минуты", static_cast<double>(first.minutes), static_cast<double>(second.minutes),
         static_cast<double>(first.minutes - second.minutes), 0},
        {"Сухие матчи", static_cast<double>(first.cleanSheets), static_cast<double>(second.cleanSheets),
         static_cast<double>(first.cleanSheets - second.cleanSheets), 0},
        {"Форма", first.form, second.form, first.form - second.form, 1},
        {"ICT", first.ictIndex, second.ictIndex, first.ictIndex - second.ictIndex, 1},
    };

    m_table->setEnabled(true);
    m_table->setHorizontalHeaderLabels({"Показатель", first.name, second.name, "Преимущество"});
    m_table->setRowCount(static_cast<int>(rows.size()));
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const Row& row = rows[i];
        auto* firstItem = makeItem(QString::number(row.first, 'f', row.decimals));
        auto* secondItem = makeItem(QString::number(row.second, 'f', row.decimals));
        auto* edgeItem = makeItem("Равно");
        edgeItem->setForeground(QColor("#64748b"));

        if (std::abs(row.difference) > 1e-6) {
            // Синим — преимущество игрока A, жёлтым — игрока B; лучшее значение зелёное.
            const bool firstAhead = row.difference > 0;
            edgeItem->setText(QString("▲ %1  +%2")
                                  .arg(firstAhead ? first.name : second.name,
                                       QString::number(std::abs(row.difference), 'f', row.decimals)));
            edgeItem->setForeground(QColor(firstAhead ? "#38bdf8" : "#f59e0b"));
            (firstAhead ? firstItem : secondItem)->setForeground(QColor("#22c55e"));
        }

        m_table->setItem(i, 0, makeItem(row.label, Qt::AlignLeft));
        m_table->setItem(i, 1, firstItem);
        m_table->setItem(i, 2, secondItem);
        m_table->setItem(i, 3, edgeItem);
    }

    m_statusLabel->setText(QString("Зелёным выделено лучшее значение. Клубы: %1 / %2.")
                               .arg(teamName(first.teamId), teamName(second.teamId)));
}
