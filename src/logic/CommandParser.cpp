#include "logic/CommandParser.h"

#include "model/Team.h"

#include <QMap>
#include <QStringList>

namespace {

QString tokenize(const QString& input, QStringList& tokens) {
    int index = 0;
    while (index < input.size()) {
        if (input.at(index).isSpace()) {
            ++index;
            continue;
        }

        QString token;
        while (index < input.size() && !input.at(index).isSpace() && input.at(index) != '"') {
            token += input.at(index++);
        }
        if (index < input.size() && input.at(index) == '"') {
            if (!token.isEmpty() && !token.endsWith('=')) {
                return QStringLiteral("Кавычки допустимы в начале аргумента или после '='.");
            }
            ++index;
            while (index < input.size() && input.at(index) != '"') {
                if (input.at(index) == '\\' && index + 1 < input.size() &&
                    (input.at(index + 1) == '"' || input.at(index + 1) == '\\')) {
                    ++index;
                }
                token += input.at(index++);
            }
            if (index == input.size()) {
                return QStringLiteral("В команде есть незакрытые кавычки.");
            }
            ++index;
            if (index < input.size() && !input.at(index).isSpace()) {
                return QStringLiteral("После закрывающих кавычек нужен пробел или конец команды.");
            }
        }
        tokens.append(token);
    }
    return {};
}

using Parameters = QMap<QString, QString>;

QString readParameters(const QStringList& arguments, const QStringList& allowed, Parameters& parameters) {
    for (const QString& argument : arguments) {
        const int equals = argument.indexOf('=');
        if (equals <= 0) {
            return QStringLiteral("Ожидается параметр в формате ключ=значение: «%1».").arg(argument);
        }
        const QString key = argument.left(equals);
        if (!allowed.contains(key)) {
            return QStringLiteral("Неизвестный параметр «%1».").arg(key);
        }
        if (parameters.contains(key)) {
            return QStringLiteral("Параметр «%1» указан несколько раз.").arg(key);
        }
        const QString value = argument.mid(equals + 1).trimmed();
        if (value.isEmpty()) {
            return QStringLiteral("Укажите значение параметра «%1».").arg(key);
        }
        parameters.insert(key, value);
    }
    return {};
}

CommandParseResult parseFilter(const QStringList& arguments) {
    const auto team = QStringLiteral("team");
    const auto position = QStringLiteral("position");
    Parameters parameters;
    const QString error = readParameters(arguments, {team, position}, parameters);
    if (!error.isEmpty()) {
        return error;
    }
    if (parameters.isEmpty()) {
        return QStringLiteral("Для filter укажите team и/или position.");
    }

    FilterRequest request;
    if (parameters.contains(team)) {
        bool ok = false;
        const long long id = parameters.value(team).toLongLong(&ok);
        if (!ok || !Team::isValidId(id)) {
            return QStringLiteral("Параметр team должен содержать допустимый положительный ID клуба.");
        }
        request.teamId = id;
    }
    if (parameters.contains(position)) {
        request.position = parameters.value(position).toUpper();
        if (!Player::isValidPosition(request.position)) {
            return QStringLiteral("Допустимые позиции: GK, DEF, MID и FWD.");
        }
    }
    return ParsedCommand{request};
}

CommandParseResult parseSort(const QStringList& arguments) {
    const auto field = QStringLiteral("field");
    const auto order = QStringLiteral("order");
    Parameters parameters;
    const QString error = readParameters(arguments, {field, order}, parameters);
    if (!error.isEmpty()) {
        return error;
    }
    if (!parameters.contains(field) || !parameters.contains(order)) {
        return QStringLiteral("Для sort укажите field и order.");
    }

    static const QMap<QString, SortField> fields = {
        {QStringLiteral("name"), SortField::Name},
        {QStringLiteral("rating"), SortField::Rating},
        {QStringLiteral("marketValue"), SortField::MarketValue},
        {QStringLiteral("goals"), SortField::Goals},
        {QStringLiteral("assists"), SortField::Assists},
        {QStringLiteral("xG"), SortField::XG},
        {QStringLiteral("xg"), SortField::XG},
        {QStringLiteral("xA"), SortField::XA},
        {QStringLiteral("xa"), SortField::XA}
    };
    const auto selectedField = fields.constFind(parameters.value(field));
    if (selectedField == fields.cend()) {
        return QStringLiteral("Допустимые поля сортировки: name, rating, marketValue, goals, assists, xG и xA.");
    }
    const QString direction = parameters.value(order);
    if (direction != QStringLiteral("asc") && direction != QStringLiteral("desc")) {
        return QStringLiteral("Направление сортировки должно быть asc или desc.");
    }
    return ParsedCommand{SortRequest{selectedField.value(), direction == QStringLiteral("asc")
        ? SortOrder::Ascending : SortOrder::Descending}};
}

}  // namespace

CommandParseResult CommandParser::parse(const QString& input) {
    if (input.trimmed().isEmpty()) {
        return QStringLiteral("Введите команду: find, filter, sort или reset.");
    }

    QStringList tokens;
    const QString error = tokenize(input, tokens);
    if (!error.isEmpty()) {
        return error;
    }
    const QString command = tokens.takeFirst();
    if (command == QStringLiteral("find")) {
        const QString query = tokens.join(' ').trimmed();
        if (query.isEmpty()) {
            return QStringLiteral("Укажите имя или часть имени игрока после find.");
        }
        return ParsedCommand{FindRequest{query}};
    }
    if (command == QStringLiteral("filter")) {
        return parseFilter(tokens);
    }
    if (command == QStringLiteral("sort")) {
        return parseSort(tokens);
    }
    if (command == QStringLiteral("reset")) {
        if (!tokens.isEmpty()) {
            return QStringLiteral("Команда reset не принимает аргументы.");
        }
        return ParsedCommand{ResetRequest{}};
    }
    return QStringLiteral("Неизвестная команда «%1». Доступны find, filter, sort и reset.").arg(command);
}
