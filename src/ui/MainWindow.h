#pragma once

#include "model/LeagueRepository.h"

#include <QMainWindow>
#include <vector>

class ComparePage;
class LeaguePage;
class LiveFeedFetcher;
class PlayerProfilePage;
class PlayerProfileWidget;
class QButtonGroup;
class QComboBox;
class QLabel;
class QPushButton;
class QStackedWidget;
class ScoutingPage;
class ShortlistPage;

/**
 * @brief Главное окно SmartFootball: левая навигация в стиле Football Manager и страницы.
 *
 * Окно хранит базу лиги (LeagueRepository) и выбранного игрока, страницы получают
 * данные от окна и сообщают о действиях сигналами.
 * Все разделы (League, Scouting, Player Profile, Compare, Shortlist)
 * подключены к общей модели.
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
    void syncLiveLeague();
    void loadDatabase();
    void saveDatabase();
    void applyRepositoryData(const QString& statusText, const QString& tooltip = QString());

    void selectPlayer(unsigned int playerId);
    void comparePlayer(unsigned int playerId);
    void toggleFavorite(unsigned int playerId);
    void saveValuation(unsigned int playerId, double rating, double marketValueM, const QString& note);
    void refreshPlayerViews();
    void refreshShortlist();
    QString teamName(unsigned int teamId) const;

    LeagueRepository m_repository;
    LiveFeedFetcher* m_fetcher = nullptr;
    unsigned int m_selectedPlayerId = 0;  // 0 — игрок не выбран

    QButtonGroup* m_navGroup = nullptr;
    QStackedWidget* m_pages = nullptr;
    LeaguePage* m_leaguePage = nullptr;
    ScoutingPage* m_scoutingPage = nullptr;
    PlayerProfileWidget* m_quickInspect = nullptr;
    QPushButton* m_openProfileButton = nullptr;
    QPushButton* m_compareButton = nullptr;
    PlayerProfilePage* m_profilePage = nullptr;
    ComparePage* m_comparePage = nullptr;
    ShortlistPage* m_shortlistPage = nullptr;
    QPushButton* m_shortlistNavButton = nullptr;
    QComboBox* m_leagueBox = nullptr;
    QPushButton* m_syncButton = nullptr;
    QLabel* m_statusLabel = nullptr;
};
