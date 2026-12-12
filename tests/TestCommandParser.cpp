#include "logic/CommandParser.h"

#include <QtTest>

class TestCommandParser : public QObject {
    Q_OBJECT

private slots:
    void find_data();
    void find();
    void filter_data();
    void filter();
    void sort();
    void sortExpectedGoalsAndAssists();
    void reset();
    void rejectsInvalidInput_data();
    void rejectsInvalidInput();
};

void TestCommandParser::find_data() {
    QTest::addColumn<QString>("input");
    QTest::addColumn<QString>("query");

    QTest::newRow("single-word") << QStringLiteral("find Salah") << QStringLiteral("Salah");
    QTest::newRow("quoted") << QStringLiteral("  find\t\"Mohamed Salah\"  ") << QStringLiteral("Mohamed Salah");
    QTest::newRow("unquoted") << QStringLiteral("find  Bruno\tFernandes") << QStringLiteral("Bruno Fernandes");
    QTest::newRow("escaped-quote") << QStringLiteral("find \"Иван \\\"Ваня\\\" Иванов\"")
                                   << QStringLiteral("Иван \"Ваня\" Иванов");
}

void TestCommandParser::find() {
    QFETCH(QString, input);
    QFETCH(QString, query);
    const auto result = CommandParser::parse(input);
    QVERIFY(std::holds_alternative<ParsedCommand>(result));
    const auto* request = std::get_if<FindRequest>(&std::get<ParsedCommand>(result));
    QVERIFY(request);
    QCOMPARE(request->query, query);
}

void TestCommandParser::filter_data() {
    QTest::addColumn<QString>("input");
    QTest::addColumn<qlonglong>("teamId");
    QTest::addColumn<QString>("position");

    QTest::newRow("combined") << QStringLiteral("filter team=1 position=MID") << 1LL << QStringLiteral("MID");
    QTest::newRow("team-only") << QStringLiteral("filter team=4294967294") << 4294967294LL << QString();
    QTest::newRow("position-only") << QStringLiteral("filter position=\"def\"") << 0LL << QStringLiteral("DEF");
    QTest::newRow("reverse-key-order") << QStringLiteral("filter position=GK team=2") << 2LL << QStringLiteral("GK");
}

void TestCommandParser::filter() {
    QFETCH(QString, input);
    QFETCH(qlonglong, teamId);
    QFETCH(QString, position);
    const auto result = CommandParser::parse(input);
    QVERIFY(std::holds_alternative<ParsedCommand>(result));
    const auto* request = std::get_if<FilterRequest>(&std::get<ParsedCommand>(result));
    QVERIFY(request);
    QCOMPARE(request->teamId.has_value(), teamId != 0);
    QCOMPARE(request->teamId.value_or(0), teamId);
    QCOMPARE(request->position, position);
}

void TestCommandParser::sort() {
    const auto result = CommandParser::parse(QStringLiteral("sort field=marketValue order=desc"));
    QVERIFY(std::holds_alternative<ParsedCommand>(result));
    const auto* request = std::get_if<SortRequest>(&std::get<ParsedCommand>(result));
    QVERIFY(request);
    QCOMPARE(request->field, SortField::MarketValue);
    QCOMPARE(request->order, SortOrder::Descending);
}

void TestCommandParser::sortExpectedGoalsAndAssists() {
    const auto xg = CommandParser::parse(QStringLiteral("sort field=xg order=asc"));
    QVERIFY(std::holds_alternative<ParsedCommand>(xg));
    const auto* xgRequest = std::get_if<SortRequest>(&std::get<ParsedCommand>(xg));
    QVERIFY(xgRequest);
    QCOMPARE(xgRequest->field, SortField::XG);
    QCOMPARE(xgRequest->order, SortOrder::Ascending);

    const auto xa = CommandParser::parse(QStringLiteral("sort field=xA order=desc"));
    QVERIFY(std::holds_alternative<ParsedCommand>(xa));
    const auto* xaRequest = std::get_if<SortRequest>(&std::get<ParsedCommand>(xa));
    QVERIFY(xaRequest);
    QCOMPARE(xaRequest->field, SortField::XA);
    QCOMPARE(xaRequest->order, SortOrder::Descending);
}

void TestCommandParser::reset() {
    const auto result = CommandParser::parse(QStringLiteral("reset"));
    QVERIFY(std::holds_alternative<ParsedCommand>(result));
    QVERIFY(std::holds_alternative<ResetRequest>(std::get<ParsedCommand>(result)));
}

void TestCommandParser::rejectsInvalidInput_data() {
    QTest::addColumn<QString>("input");
    QTest::addColumn<QString>("messagePart");

    QTest::newRow("empty") << QStringLiteral("  ") << QStringLiteral("Введите команду");
    QTest::newRow("unknown-command") << QStringLiteral("collect") << QStringLiteral("Неизвестная команда");
    QTest::newRow("missing-query") << QStringLiteral("find") << QStringLiteral("Укажите имя");
    QTest::newRow("empty-quoted-query") << QStringLiteral("find \"  \"") << QStringLiteral("Укажите имя");
    QTest::newRow("unclosed-quote") << QStringLiteral("find \"Van Dijk") << QStringLiteral("незакрытые кавычки");
    QTest::newRow("quote-suffix") << QStringLiteral("find \"Van\"Dijk") << QStringLiteral("нужен пробел");
    QTest::newRow("missing-filter") << QStringLiteral("filter") << QStringLiteral("укажите team");
    QTest::newRow("unknown-key") << QStringLiteral("filter club=1") << QStringLiteral("Неизвестный параметр");
    QTest::newRow("duplicate-key") << QStringLiteral("filter team=1 team=2") << QStringLiteral("несколько раз");
    QTest::newRow("missing-equals") << QStringLiteral("filter team") << QStringLiteral("ключ=значение");
    QTest::newRow("empty-value") << QStringLiteral("filter team=\"\"") << QStringLiteral("Укажите значение");
    QTest::newRow("invalid-position") << QStringLiteral("filter position=ATT") << QStringLiteral("Допустимые позиции");
    QTest::newRow("invalid-team-id") << QStringLiteral("filter team=abc") << QStringLiteral("ID клуба");
    QTest::newRow("negative-team-id") << QStringLiteral("filter team=-1") << QStringLiteral("ID клуба");
    QTest::newRow("zero-team-id") << QStringLiteral("filter team=0") << QStringLiteral("ID клуба");
    QTest::newRow("out-of-range-team-id") << QStringLiteral("filter team=4294967295") << QStringLiteral("ID клуба");
    QTest::newRow("invalid-field") << QStringLiteral("sort field=salary order=asc") << QStringLiteral("Допустимые поля");
    QTest::newRow("invalid-order") << QStringLiteral("sort field=name order=down") << QStringLiteral("asc или desc");
    QTest::newRow("missing-field") << QStringLiteral("sort order=asc") << QStringLiteral("укажите field");
    QTest::newRow("missing-order") << QStringLiteral("sort field=name") << QStringLiteral("и order");
    QTest::newRow("reset-argument") << QStringLiteral("reset now") << QStringLiteral("не принимает аргументы");
}

void TestCommandParser::rejectsInvalidInput() {
    QFETCH(QString, input);
    QFETCH(QString, messagePart);
    const auto result = CommandParser::parse(input);
    const auto* error = std::get_if<QString>(&result);
    QVERIFY(error);
    QVERIFY2(error->contains(messagePart), qPrintable(*error));
}

QTEST_APPLESS_MAIN(TestCommandParser)
#include "TestCommandParser.moc"
