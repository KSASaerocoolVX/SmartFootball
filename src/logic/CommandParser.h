#pragma once

#include "logic/commands/SortCommand.h"

#include <optional>
#include <variant>

struct FindRequest {
    QString query;
};

struct FilterRequest {
    std::optional<long long> teamId;
    QString position;
};

struct SortRequest {
    SortField field;
    SortOrder order;
};

struct ResetRequest {};

using ParsedCommand = std::variant<FindRequest, FilterRequest, SortRequest, ResetRequest>;
using CommandParseResult = std::variant<ParsedCommand, QString>;

class CommandParser {
public:
    static CommandParseResult parse(const QString& input);
};
