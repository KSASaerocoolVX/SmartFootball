#include "logic/ScoutController.h"

#include "logic/commands/FilterCommand.h"
#include "logic/commands/FindCommand.h"

#include <stdexcept>
#include <algorithm>
#include <utility>

ScoutController::ScoutController(std::vector<Player> players)
    : m_originalPlayers(std::move(players)), m_players(m_originalPlayers) {
}

void ScoutController::setPlayers(std::vector<Player> players) {
    auto currentPlayers = players;
    m_originalPlayers = std::move(players);
    m_players = std::move(currentPlayers);
}

const std::vector<Player>& ScoutController::players() const {
    return m_players;
}

const std::vector<Player>& ScoutController::execute(const ICommand& command) {
    m_players = command.execute(m_players);
    return m_players;
}

const std::vector<Player>& ScoutController::find(const QString& query) {
    return execute(FindCommand(query));
}

const std::vector<Player>& ScoutController::filter(std::optional<long long> teamId,
                                                   const QString& position) {
    return execute(FilterCommand(teamId, position));
}

const std::vector<Player>& ScoutController::sort(SortField field, SortOrder order) {
    return execute(SortCommand(field, order));
}

const std::vector<Player>& ScoutController::reset() {
    m_players = m_originalPlayers;
    return m_players;
}

bool ScoutController::updatePlayerRating(long long playerId, double rating) {
    if (!Player::isValidId(playerId) || !Player::isValidRating(rating)) {
        return false;
    }

    const auto update = [playerId, rating](std::vector<Player>& players) {
        const auto it = std::find_if(players.begin(), players.end(), [playerId](const Player& player) {
            return player.id == static_cast<unsigned int>(playerId);
        });
        if (it == players.end()) {
            return false;
        }
        it->rating = rating;
        return true;
    };

    if (!update(m_originalPlayers)) {
        return false;
    }
    update(m_players);
    return true;
}

CommandParseResult ScoutController::executeText(const QString& input) {
    auto result = CommandParser::parse(input);
    const auto* command = std::get_if<ParsedCommand>(&result);
    if (!command) {
        return result;
    }

    try {
        if (const auto* findRequest = std::get_if<FindRequest>(command)) {
            m_players = FindCommand(findRequest->query).execute(m_originalPlayers);
        } else if (const auto* filterRequest = std::get_if<FilterRequest>(command)) {
            m_players = FilterCommand(filterRequest->teamId, filterRequest->position).execute(m_originalPlayers);
        } else if (const auto* sortRequest = std::get_if<SortRequest>(command)) {
            sort(sortRequest->field, sortRequest->order);
        } else {
            reset();
        }
    } catch (const std::invalid_argument&) {
        return QStringLiteral("Не удалось выполнить команду: проверьте параметры.");
    }
    return result;
}

PlayerComparisonResult ScoutController::comparePlayers(long long firstId, long long secondId) const {
    return comparePlayersById(m_originalPlayers, firstId, secondId);
}
