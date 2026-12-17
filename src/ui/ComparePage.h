#pragma once

#include "logic/ScoutController.h"
#include "model/Team.h"

#include <QWidget>
#include <map>
#include <vector>

class QLabel;
class QComboBox;
class QTableWidget;

/**
 * @brief Минимальная рабочая страница сравнения двух игроков.
 */
class ComparePage : public QWidget {
    Q_OBJECT

public:
    ComparePage(const std::vector<Team>& teams,
                const std::vector<Player>& players,
                QWidget* parent = nullptr);

    // Полностью обновляет список игроков и клубов для сравнения.
    void setData(const std::vector<Team>& teams, const std::vector<Player>& players);

private slots:
    void refreshComparison();

private:
    QString teamName(unsigned int teamId) const;
    void showError(const QString& message);

    ScoutController m_scout;
    std::map<unsigned int, QString> m_teamNames;
    QComboBox* m_firstBox = nullptr;
    QComboBox* m_secondBox = nullptr;
    QLabel* m_statusLabel = nullptr;
    QTableWidget* m_table = nullptr;
};
