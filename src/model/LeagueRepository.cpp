#include "model/LeagueRepository.h"

#include <algorithm>
#include <set>

void LeagueRepository::setLeagueName(const QString& name) {
    const QString trimmed = name.trimmed();
    if (!trimmed.isEmpty()) {
        m_leagueName = trimmed;
    }
}

bool LeagueRepository::setData(std::vector<Team> teams, std::vector<Player> players, QString* errorMsg) {
    std::set<unsigned int> seenTeams;
    for (Team& t : teams) {
        t.normalize();
        if (!t.isValid() || !seenTeams.insert(t.id).second) {
            if (errorMsg) {
                *errorMsg = QString("Некорректный или дублирующийся клуб (id=%1).").arg(t.id);
            }
            return false;
        }
    }

    std::set<unsigned int> seenPlayers;
    for (Player& p : players) {
        p.position = p.position.trimmed().toUpper();
        p.resetGoalkeeperGoals();
        if (!p.isValid() || !seenPlayers.insert(p.id).second) {
            if (errorMsg) {
                *errorMsg = QString("Некорректный или дублирующийся игрок (id=%1).").arg(p.id);
            }
            return false;
        }
        if (seenTeams.find(p.teamId) == seenTeams.end()) {
            if (errorMsg) {
                *errorMsg = QString("Игрок '%1' ссылается на несуществующий teamId=%2.").arg(p.name).arg(p.teamId);
            }
            return false;
        }
    }

    m_teams = std::move(teams);
    m_players = std::move(players);
    return true;
}

void LeagueRepository::clear() {
    m_teams.clear();
    m_players.clear();
    resetFilter();
}

void LeagueRepository::resetFilter() {
    m_filter = PlayerFilter{};
}

const Team* LeagueRepository::findTeamById(unsigned int teamId) const {
    auto it = std::find_if(m_teams.cbegin(), m_teams.cend(),
                           [teamId](const Team& t) { return t.id == teamId; });
    return (it != m_teams.cend()) ? &(*it) : nullptr;
}

Team* LeagueRepository::findTeamById(unsigned int teamId) {
    return const_cast<Team*>(static_cast<const LeagueRepository*>(this)->findTeamById(teamId));
}

const Team* LeagueRepository::findTeamByShortName(const QString& shortName) const {
    const QString target = shortName.trimmed().toUpper();
    if (target.isEmpty()) {
        return nullptr;
    }
    auto it = std::find_if(m_teams.cbegin(), m_teams.cend(),
                           [&target](const Team& t) { return t.shortName.toUpper() == target; });
    return (it != m_teams.cend()) ? &(*it) : nullptr;
}

std::vector<Team> LeagueRepository::sortedTeamsByPosition() const {
    std::vector<Team> sorted = m_teams;
    std::sort(sorted.begin(), sorted.end(), [](const Team& a, const Team& b) {
        return a.leaguePosition != b.leaguePosition ? a.leaguePosition < b.leaguePosition : a.id < b.id;
    });
    return sorted;
}

const Player* LeagueRepository::findPlayerById(unsigned int playerId) const {
    auto it = std::find_if(m_players.cbegin(), m_players.cend(),
                           [playerId](const Player& p) { return p.id == playerId; });
    return (it != m_players.cend()) ? &(*it) : nullptr;
}

Player* LeagueRepository::findPlayerById(unsigned int playerId) {
    return const_cast<Player*>(static_cast<const LeagueRepository*>(this)->findPlayerById(playerId));
}

const Player* LeagueRepository::findPlayerByName(const QString& query) const {
    const QString needle = query.trimmed();
    if (needle.isEmpty()) {
        return nullptr;
    }
    auto it = std::find_if(m_players.cbegin(), m_players.cend(), [&needle](const Player& p) {
        return p.name.contains(needle, Qt::CaseInsensitive) || p.fullName.contains(needle, Qt::CaseInsensitive);
    });
    return (it != m_players.cend()) ? &(*it) : nullptr;
}

std::vector<Player> LeagueRepository::filteredPlayers() const {
    std::vector<Player> result;
    const QString pos = m_filter.position.trimmed().toUpper();
    const QString q = m_filter.searchQuery.trimmed();

    for (const Player& p : m_players) {
        if (m_filter.teamId > 0 && p.teamId != m_filter.teamId) {
            continue;
        }
        if (!pos.isEmpty() && p.position.toUpper() != pos) {
            continue;
        }
        if (m_filter.favoritesOnly && !p.isFavorite) {
            continue;
        }
        if (!q.isEmpty()) {
            const Team* t = findTeamById(p.teamId);
            const bool nameMatch = p.name.contains(q, Qt::CaseInsensitive) ||
                                   p.fullName.contains(q, Qt::CaseInsensitive);
            const bool clubMatch = t && (t->name.contains(q, Qt::CaseInsensitive) ||
                                         t->shortName.contains(q, Qt::CaseInsensitive));
            if (!nameMatch && !clubMatch) {
                continue;
            }
        }
        result.push_back(p);
    }
    return result;
}

std::vector<Player> LeagueRepository::filteredAndSortedPlayers() const {
    std::vector<Player> result = filteredPlayers();
    std::sort(result.begin(), result.end(), [this](const Player& a, const Player& b) {
        switch (m_sortField) {
            case PlayerSortField::MarketValueDesc:
                return a.marketValueM != b.marketValueM ? a.marketValueM > b.marketValueM : a.rating > b.rating;
            case PlayerSortField::GoalsDesc:
                return a.goals != b.goals ? a.goals > b.goals : a.rating > b.rating;
            case PlayerSortField::AssistsDesc:
                return a.assists != b.assists ? a.assists > b.assists : a.rating > b.rating;
            case PlayerSortField::XgDesc:
                return a.xG != b.xG ? a.xG > b.xG : a.rating > b.rating;
            case PlayerSortField::RatingDesc:
            default:
                return a.rating != b.rating ? a.rating > b.rating : a.marketValueM > b.marketValueM;
        }
    });
    return result;
}

bool LeagueRepository::toggleFavorite(unsigned int playerId) {
    Player* player = findPlayerById(playerId);
    if (!player) {
        return false;
    }
    player->isFavorite = !player->isFavorite;
    return true;
}

bool LeagueRepository::updatePlayerValuation(unsigned int playerId,
                                             double rating,
                                             double marketValueM,
                                             const QString& note) {
    Player* player = findPlayerById(playerId);
    if (!player || !Player::isValidRating(rating) || !Player::isValidMarketValue(marketValueM)) {
        return false;
    }
    player->rating = rating;
    player->marketValueM = marketValueM;
    player->setScoutNoteChecked(note);
    return true;
}

int LeagueRepository::playerCountForTeam(unsigned int teamId) const {
    return static_cast<int>(std::count_if(m_players.cbegin(), m_players.cend(),
                                          [teamId](const Player& p) { return teamId == 0 || p.teamId == teamId; }));
}

int LeagueRepository::favoriteCount() const {
    return static_cast<int>(std::count_if(m_players.cbegin(), m_players.cend(),
                                          [](const Player& p) { return p.isFavorite; }));
}

double LeagueRepository::totalSquadMarketValue(unsigned int teamId) const {
    double total = 0.0;
    for (const Player& p : m_players) {
        if (teamId == 0 || p.teamId == teamId) {
            total += p.marketValueM;
        }
    }
    return total;
}

double LeagueRepository::averageRating(unsigned int teamId) const {
    int count = 0;
    double sum = 0.0;
    for (const Player& p : m_players) {
        if (teamId == 0 || p.teamId == teamId) {
            sum += p.rating;
            ++count;
        }
    }
    return count > 0 ? (sum / count) : 0.0;
}

const Player* LeagueRepository::topScorer(unsigned int teamId) const {
    const Player* best = nullptr;
    for (const Player& p : m_players) {
        if (teamId != 0 && p.teamId != teamId) {
            continue;
        }
        if (!best || p.goals > best->goals || (p.goals == best->goals && p.rating > best->rating)) {
            best = &p;
        }
    }
    return best;
}
