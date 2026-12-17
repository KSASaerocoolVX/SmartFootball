#pragma once

#include "logic/ScoutController.h"
#include "model/Team.h"

#include <QWidget>
#include <map>
#include <vector>

class QComboBox;
class QLabel;
class QLineEdit;
class QTableWidget;

/**
 * @brief Страница «Scouting»: список игроков с поиском, фильтрами и сортировкой.
 *
 * Саму выборку делает ScoutController (src/logic), страница только
 * собирает параметры из полей и показывает результат в таблице.
 */
class ScoutingPage : public QWidget {
    Q_OBJECT

public:
    ScoutingPage(const std::vector<Team>& teams,
                 const std::vector<Player>& players,
                 QWidget* parent = nullptr);

    // Сбросить фильтры и показать игроков одного клуба.
    void showTeam(unsigned int teamId);

    // Обновить данные игроков (например, после правки оценки), сохранив фильтры.
    void setPlayers(const std::vector<Player>& players);

    // Полностью заменяет клубы и игроков (при загрузке из сети или XML).
    void setData(const std::vector<Team>& teams, const std::vector<Player>& players);

signals:
    // Выбрана строка игрока (окно показывает быстрый отчёт справа).
    void playerSelected(unsigned int playerId);
    // Двойной клик по строке игрока (окно открывает полный профиль).
    void playerActivated(unsigned int playerId);

private:
    void applyFilters();
    void resetFilters();
    void submitCommand();
    void sortByColumn(int column);
    void updateSortIndicator();
    void fillTable();
    unsigned int playerIdAt(int row) const;

    ScoutController m_scout;
    std::map<unsigned int, QString> m_teamNames;
    int m_totalPlayers = 0;

    QLineEdit* m_search = nullptr;
    QLineEdit* m_commandInput = nullptr;
    QComboBox* m_teamBox = nullptr;
    QComboBox* m_positionBox = nullptr;
    QComboBox* m_sortFieldBox = nullptr;
    QComboBox* m_sortOrderBox = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_countLabel = nullptr;
};
