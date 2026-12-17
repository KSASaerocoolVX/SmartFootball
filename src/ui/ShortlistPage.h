#pragma once

#include "model/Player.h"
#include "model/Team.h"

#include <QWidget>
#include <map>
#include <vector>

class QLabel;
class QTableWidget;

/**
 * @brief Страница «Shortlist»: игроки, отмеченные звёздочкой (избранное).
 *
 * Сверху сводка (сколько игроков, общая стоимость, средний рейтинг),
 * ниже таблица. Клик по ★ убирает игрока из шорт-листа,
 * двойной клик по строке открывает полный профиль.
 */
class ShortlistPage : public QWidget {
    Q_OBJECT

public:
    ShortlistPage(const std::vector<Team>& teams,
                  const std::vector<Player>& players,
                  QWidget* parent = nullptr);

    // Перестраивает таблицу: показываются только игроки с isFavorite.
    void setData(const std::vector<Team>& teams, const std::vector<Player>& players);

signals:
    void playerActivated(unsigned int playerId);
    void favoriteToggled(unsigned int playerId);

private:
    enum Column { ColPosition, ColName, ColTeam, ColRating, ColValue, ColGoals, ColAssists,
                  ColXG, ColMinutes, ColNote, ColStar, ColumnCount };

    unsigned int playerIdAt(int row) const;

    std::map<unsigned int, QString> m_teamNames;
    QLabel* m_summaryLabel = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QTableWidget* m_table = nullptr;
};
