#include "ui/ShortlistPage.h"

#include "ui/FmStyle.h"

#include <QAbstractItemView>
#include <QColor>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

static QTableWidgetItem* makeItem(const QString& text, Qt::Alignment alignment = Qt::AlignCenter) {
    auto* item = new QTableWidgetItem(text);
    item->setTextAlignment(alignment | Qt::AlignVCenter);
    return item;
}

ShortlistPage::ShortlistPage(const std::vector<Team>& teams,
                             const std::vector<Player>& players,
                             QWidget* parent)
    : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);

    auto* card = new QFrame(this);
    card->setObjectName("card");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(22, 20, 22, 20);
    cardLayout->setSpacing(10);

    auto* title = new QLabel("Shortlist", card);
    title->setObjectName("pageTitle");
    m_summaryLabel = new QLabel(card);
    m_summaryLabel->setObjectName("sectionTitle");
    auto* hint = new QLabel("Клик по ★ убирает игрока из шорт-листа · двойной клик открывает полный профиль", card);
    hint->setObjectName("mutedLabel");

    m_table = new QTableWidget(0, ColumnCount, card);
    m_table->setHorizontalHeaderLabels({"Поз.", "Игрок", "Клуб", "Рейтинг", "Стоимость", "Голы",
                                        "Ассисты", "xG", "Минуты", "Заметка скаута", "★"});
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(34);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(ColNote, QHeaderView::Stretch);

    m_emptyLabel = new QLabel("Шорт-лист пуст. Отметьте ★ в карточке игрока на странице Scouting "
                              "или в полном профиле.", card);
    m_emptyLabel->setObjectName("pageBody");
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);

    cardLayout->addWidget(title);
    cardLayout->addWidget(m_summaryLabel);
    cardLayout->addWidget(hint);
    cardLayout->addWidget(m_table, 1);
    cardLayout->addWidget(m_emptyLabel, 1);
    layout->addWidget(card, 1);

    // Отложенный вызов: окно перестроит таблицу уже после обработки клика.
    connect(m_table, &QTableWidget::cellClicked, this, [this](int row, int column) {
        if (column == ColStar) {
            emit favoriteToggled(playerIdAt(row));
        }
    }, Qt::QueuedConnection);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int column) {
        if (column != ColStar) {
            emit playerActivated(playerIdAt(row));
        }
    });

    setData(teams, players);
}

void ShortlistPage::setData(const std::vector<Team>& teams, const std::vector<Player>& players) {
    m_teamNames.clear();
    for (const Team& team : teams) {
        m_teamNames[team.id] = team.name;
    }

    std::vector<Player> favorites;
    double totalValue = 0.0;
    double ratingSum = 0.0;
    for (const Player& player : players) {
        if (player.isFavorite) {
            favorites.push_back(player);
            totalValue += player.marketValueM;
            ratingSum += player.rating;
        }
    }
    // Сначала самые сильные цели: по рейтингу, затем по стоимости.
    std::sort(favorites.begin(), favorites.end(), [](const Player& a, const Player& b) {
        return a.rating != b.rating ? a.rating > b.rating : a.marketValueM > b.marketValueM;
    });

    const int count = static_cast<int>(favorites.size());
    const double averageRating = count > 0 ? ratingSum / count : 0.0;
    m_summaryLabel->setText(QString("Игроков в шорт-листе: %1  •  Общая стоимость: €%2M  •  Средний рейтинг: %3")
                                .arg(count)
                                .arg(totalValue, 0, 'f', 1)
                                .arg(averageRating, 0, 'f', 2));

    m_table->setRowCount(count);
    for (int row = 0; row < count; ++row) {
        const Player& player = favorites[row];
        const auto team = m_teamNames.find(player.teamId);

        auto* positionItem = makeItem(player.position);
        positionItem->setForeground(FmStyle::positionColor(player.position));
        auto* nameItem = makeItem(player.displayFullName(), Qt::AlignLeft);
        nameItem->setData(Qt::UserRole, player.id);
        auto* ratingItem = makeItem(QString::number(player.rating, 'f', 2));
        ratingItem->setForeground(FmStyle::ratingColor(player.rating));
        auto* valueItem = makeItem(player.formattedMarketValue());
        valueItem->setForeground(QColor("#fbbf24"));
        auto* noteItem = makeItem(player.scoutNote.isEmpty() ? QString("—") : player.scoutNote, Qt::AlignLeft);
        noteItem->setToolTip(player.scoutNote);
        auto* starItem = makeItem("★");
        starItem->setForeground(QColor("#fbbf24"));
        starItem->setToolTip("Убрать из шорт-листа");

        m_table->setItem(row, ColPosition, positionItem);
        m_table->setItem(row, ColName, nameItem);
        m_table->setItem(row, ColTeam, makeItem(team == m_teamNames.end() ? QString("—") : team->second,
                                                Qt::AlignLeft));
        m_table->setItem(row, ColRating, ratingItem);
        m_table->setItem(row, ColValue, valueItem);
        m_table->setItem(row, ColGoals, makeItem(QString::number(player.goals)));
        m_table->setItem(row, ColAssists, makeItem(QString::number(player.assists)));
        m_table->setItem(row, ColXG, makeItem(QString::number(player.xG, 'f', 2)));
        m_table->setItem(row, ColMinutes, makeItem(QString::number(player.minutes)));
        m_table->setItem(row, ColNote, noteItem);
        m_table->setItem(row, ColStar, starItem);
    }

    m_table->setVisible(count > 0);
    m_emptyLabel->setVisible(count == 0);
}

unsigned int ShortlistPage::playerIdAt(int row) const {
    const QTableWidgetItem* item = m_table->item(row, ColName);
    return item ? item->data(Qt::UserRole).toUInt() : 0;
}
