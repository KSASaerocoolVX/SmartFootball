#pragma once

#include "model/Player.h"
#include "model/Team.h"

#include <QString>
#include <vector>

enum class PlayerSortField {
    RatingDesc,
    MarketValueDesc,
    GoalsDesc,
    AssistsDesc,
    XgDesc
};

struct PlayerFilter {
    unsigned int teamId = 0;  // 0 = все клубы
    QString position;         // Пусто = все позиции
    bool favoritesOnly = false;
    QString searchQuery;
};

// Хранилище клубов и игроков (STL)
class LeagueRepository {
public:
    const QString& leagueName() const { return m_leagueName; }
    void setLeagueName(const QString& name);

    const std::vector<Team>& teams() const { return m_teams; }
    std::vector<Team>& teams() { return m_teams; }

    const std::vector<Player>& players() const { return m_players; }
    std::vector<Player>& players() { return m_players; }

    bool setData(std::vector<Team> teams, std::vector<Player> players, QString* errorMsg = nullptr);
    void clear();

    const PlayerFilter& filter() const { return m_filter; }
    PlayerFilter& filter() { return m_filter; }
    void resetFilter();

    PlayerSortField sortField() const { return m_sortField; }
    void setSortField(PlayerSortField field) { m_sortField = field; }

    const Team* findTeamById(unsigned int teamId) const;
    Team* findTeamById(unsigned int teamId);
    const Team* findTeamByShortName(const QString& shortName) const;
    std::vector<Team> sortedTeamsByPosition() const;

    const Player* findPlayerById(unsigned int playerId) const;
    Player* findPlayerById(unsigned int playerId);
    const Player* findPlayerByName(const QString& query) const;

    std::vector<Player> filteredPlayers() const;
    std::vector<Player> filteredAndSortedPlayers() const;

    bool toggleFavorite(unsigned int playerId);
    bool updatePlayerValuation(unsigned int playerId,
                               double rating,
                               double marketValueM,
                               const QString& note);

    int playerCountForTeam(unsigned int teamId) const;
    int favoriteCount() const;
    double totalSquadMarketValue(unsigned int teamId = 0) const;
    double averageRating(unsigned int teamId = 0) const;
    const Player* topScorer(unsigned int teamId = 0) const;

private:
    QString m_leagueName = "Premier League";
    std::vector<Team> m_teams;
    std::vector<Player> m_players;
    PlayerFilter m_filter;
    PlayerSortField m_sortField = PlayerSortField::RatingDesc;
};
