#include "logic/ScoutController.h"

#include "logic/commands/FilterCommand.h"
#include "logic/commands/FindCommand.h"

#include <stdexcept>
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
