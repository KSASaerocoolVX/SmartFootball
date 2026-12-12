#pragma once

#include "model/LeagueRepository.h"

#include <QMainWindow>
#include <vector>

class PlayerProfilePage;
class PlayerProfileWidget;
class QButtonGroup;
class QPushButton;
class QStackedWidget;
class ScoutingPage;

/**
 * @brief Главное окно SmartFootball: левая навигация в стиле Football Manager и страницы.
 *
 * Окно хранит базу лиги (LeagueRepository) и выбранного игрока, страницы получают
 * данные от окна и сообщают о действиях сигналами.
 * League, Scouting, Player Profile и Compare подключены к общей модели;
 * Shortlist остаётся отдельным разделом приложения.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    enum Page { PageLeague = 0, PageScouting, PageProfile, PageCompare, PageShortlist };

    void setupUi();
    QWidget* createScoutingArea(const std::vector<Team>& teams, const std::vector<Player>& players);
    void applyTheme();
    void openPage(int index);
    void saveDatabase();

    void selectPlayer(unsigned int playerId);
    void toggleFavorite(unsigned int playerId);
    void saveValuation(unsigned int playerId, double rating, double marketValueM, const QString& note);
    void refreshPlayerViews();
    QString teamName(unsigned int teamId) const;

    LeagueRepository m_repository;
    unsigned int m_selectedPlayerId = 0;  // 0 — игрок не выбран

    QButtonGroup* m_navGroup = nullptr;
    QStackedWidget* m_pages = nullptr;
    ScoutingPage* m_scoutingPage = nullptr;
    PlayerProfileWidget* m_quickInspect = nullptr;
    QPushButton* m_openProfileButton = nullptr;
    PlayerProfilePage* m_profilePage = nullptr;
};
