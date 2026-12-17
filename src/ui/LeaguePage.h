#pragma once

#include "model/Player.h"
#include "model/Team.h"

#include <QWidget>
#include <vector>

class QTableWidget;

/**
 * @brief Страница «League»: таблица клубов лиги с короткой сводкой по составу.
 *
 * Двойной клик по клубу отправляет сигнал teamActivated, и окно открывает
 * игроков этого клуба на странице Scouting.
 */
class LeaguePage : public QWidget {
    Q_OBJECT

public:
    LeaguePage(const std::vector<Team>& teams,
               const std::vector<Player>& players,
               QWidget* parent = nullptr);

    // Обновляет таблицу клубов при смене лиги или загрузке XML.
    void setData(const std::vector<Team>& teams, const std::vector<Player>& players);

signals:
    void teamActivated(unsigned int teamId);

private:
    QTableWidget* m_table = nullptr;
};
