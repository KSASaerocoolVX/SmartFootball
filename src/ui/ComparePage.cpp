#include "ui/ComparePage.h"

#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStringList>
#include <QAbstractItemView>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {

QTableWidgetItem* item(const QString& text, Qt::Alignment alignment = Qt::AlignCenter) {
    auto* result = new QTableWidgetItem(text);
    result->setTextAlignment(alignment | Qt::AlignVCenter);
    return result;
}

QString number(double value) {
    return QString::number(value, 'f', 2);
}

}  // namespace

ComparePage::ComparePage(const std::vector<Team>& teams,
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

    auto* title = new QLabel(QStringLiteral("Compare"), card);
    title->setObjectName("pageTitle");
    auto* hint = new QLabel(QStringLiteral("Выберите двух игроков и сравните основные показатели."), card);
    hint->setObjectName("pageBody");

    auto* selection = new QGridLayout();
    auto* firstLabel = new QLabel(QStringLiteral("Игрок A"), card);
    auto* secondLabel = new QLabel(QStringLiteral("Игрок B"), card);
    m_firstBox = new QComboBox(card);
    m_firstBox->setObjectName("compareFirstPlayer");
    m_firstBox->setAccessibleName(QStringLiteral("Первый игрок для сравнения"));
    m_secondBox = new QComboBox(card);
    m_secondBox->setObjectName("compareSecondPlayer");
    m_secondBox->setAccessibleName(QStringLiteral("Второй игрок для сравнения"));

    auto* compareButton = new QPushButton(QStringLiteral("Сравнить"), card);
    compareButton->setObjectName("secondaryButton");
    compareButton->setCursor(Qt::PointingHandCursor);
    selection->addWidget(firstLabel, 0, 0);
    selection->addWidget(m_firstBox, 1, 0);
    selection->addWidget(secondLabel, 0, 1);
    selection->addWidget(m_secondBox, 1, 1);
    selection->addWidget(compareButton, 1, 2);
    selection->setColumnStretch(0, 1);
    selection->setColumnStretch(1, 1);

    m_statusLabel = new QLabel(card);
    m_statusLabel->setObjectName("pageBody");
    m_statusLabel->setWordWrap(true);

    m_table = new QTableWidget(7, 4, card);
    m_table->setObjectName("comparisonTable");
    m_table->setHorizontalHeaderLabels({QStringLiteral("Показатель"), QStringLiteral("Игрок A"),
                                        QStringLiteral("Игрок B"), QStringLiteral("Разница")});
    m_table->setVerticalHeaderLabels({QStringLiteral("Рейтинг"), QStringLiteral("Стоимость, €M"),
                                      QStringLiteral("Голы"), QStringLiteral("Ассисты"),
                                      QStringLiteral("xG"), QStringLiteral("xA"), QStringLiteral("Г+А")});
    m_table->verticalHeader()->setVisible(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);

    cardLayout->addWidget(title);
    cardLayout->addWidget(hint);
    cardLayout->addLayout(selection);
    cardLayout->addWidget(m_statusLabel);
    cardLayout->addWidget(m_table, 1);
    layout->addWidget(card, 1);

    connect(compareButton, &QPushButton::clicked, this, &ComparePage::refreshComparison);
    connect(m_firstBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ComparePage::refreshComparison);
    connect(m_secondBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ComparePage::refreshComparison);

    setData(teams, players);
}

void ComparePage::setData(const std::vector<Team>& teams, const std::vector<Player>& players) {
    m_teamNames.clear();
    for (const Team& team : teams) {
        m_teamNames.insert({team.id, team.name});
    }
    m_scout.setPlayers(players);

    {
        const QSignalBlocker firstBlocker(m_firstBox);
        const QSignalBlocker secondBlocker(m_secondBox);
        m_firstBox->clear();
        m_secondBox->clear();
        for (const Player& player : players) {
            const QString label = QStringLiteral("%1 · %2").arg(player.name, teamName(player.teamId));
            m_firstBox->addItem(label, player.id);
            m_secondBox->addItem(label, player.id);
        }
        if (m_firstBox->count() > 0) {
            m_firstBox->setCurrentIndex(0);
        }
        if (m_secondBox->count() > 1) {
            m_secondBox->setCurrentIndex(1);
        }
    }

    refreshComparison();
}

QString ComparePage::teamName(unsigned int teamId) const {
    const auto it = m_teamNames.find(teamId);
    return it == m_teamNames.end() ? QStringLiteral("Клуб не найден") : it->second;
}

void ComparePage::showError(const QString& message) {
    m_statusLabel->setText(QStringLiteral("Ошибка сравнения: %1").arg(message));
    m_table->clearContents();
    m_table->setEnabled(false);
}

void ComparePage::refreshComparison() {
    if (m_firstBox->currentIndex() < 0 || m_secondBox->currentIndex() < 0) {
        showError(QStringLiteral("В базе нет игроков для сравнения."));
        return;
    }

    const long long firstId = m_firstBox->currentData().toLongLong();
    const long long secondId = m_secondBox->currentData().toLongLong();
    const auto result = m_scout.comparePlayers(firstId, secondId);
    const auto* comparison = std::get_if<PlayerComparison>(&result);
    if (comparison == nullptr) {
        showError(std::get<QString>(result));
        return;
    }

    const auto& first = comparison->first;
    const auto& second = comparison->second;
    const QString firstName = first.name;
    const QString secondName = second.name;
    m_table->horizontalHeaderItem(1)->setText(firstName);
    m_table->horizontalHeaderItem(2)->setText(secondName);
    m_table->setEnabled(true);

    const QStringList firstValues = {number(first.rating), number(first.marketValueM),
                                     QString::number(first.goals), QString::number(first.assists),
                                     number(first.xG), number(first.xA), QString::number(first.goalContributions())};
    const QStringList secondValues = {number(second.rating), number(second.marketValueM),
                                      QString::number(second.goals), QString::number(second.assists),
                                      number(second.xG), number(second.xA), QString::number(second.goalContributions())};
    const QStringList differences = {number(comparison->ratingDifference), number(comparison->marketValueDifferenceM),
                                     QString::number(comparison->goalsDifference), QString::number(comparison->assistsDifference),
                                     number(comparison->xGDifference), number(comparison->xADifference),
                                     QString::number(comparison->goalContributionsDifference)};

    for (int row = 0; row < firstValues.size(); ++row) {
        m_table->setItem(row, 0, item(m_table->verticalHeaderItem(row)->text(), Qt::AlignLeft));
        m_table->setItem(row, 1, item(firstValues[row]));
        m_table->setItem(row, 2, item(secondValues[row]));
        m_table->setItem(row, 3, item(differences[row]));
    }
    m_statusLabel->setText(QStringLiteral("Разница считается как «Игрок A − Игрок B». Клубы: %1 / %2.")
                           .arg(teamName(first.teamId), teamName(second.teamId)));
}
