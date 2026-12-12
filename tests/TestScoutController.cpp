#include "logic/ScoutController.h"

#include <QtTest>

#include <limits>
#include <stdexcept>

namespace {

std::vector<Player> samplePlayers() {
    return {
        {1, 0, QStringLiteral("Mohamed Salah"), 2, QStringLiteral("MID"), 8.5, 65.0, 10, 4, false, 3.0, 4.0},
        {2, 0, QStringLiteral("Bukayo Saka"), 1, QStringLiteral("MID"), 8.0, 120.0, 7, 9, false, 2.0, 5.0},
        {3, 0, QStringLiteral("William Saliba"), 1, QStringLiteral("DEF"), 7.5, 80.0, 2, 1, false, 1.0, 1.0},
        {4, 0, QStringLiteral("Александр Исак"), 3, QStringLiteral("FWD"), 9.0, 95.0, 15, 2, false, 4.0, 2.0}
    };
}

QList<unsigned int> playerIds(const ScoutController& controller) {
    QList<unsigned int> result;
    for (const Player& player : controller.players()) {
        result.append(player.id);
    }
    return result;
}

}  // namespace

class TestScoutController : public QObject {
    Q_OBJECT

private slots:
    void searchesNameFragmentWithoutCase();
    void appliesGraphicalFiltersAndResets();
    void sortsByAllFields_data();
    void sortsByAllFields();
    void updatesRatingAndKeepsItAfterReset();
    void preservesTiesAndPlacesNanLast();
    void executesTextSequenceFromOriginal();
    void preservesResultOnInvalidCommand();
    void preservesOriginalCollection();
    void comparesPlayersOutsideFilter();
};

void TestScoutController::searchesNameFragmentWithoutCase() {
    ScoutController controller(samplePlayers());
    controller.find(QStringLiteral("  САНДР ис  "));
    QCOMPARE(playerIds(controller), QList<unsigned int>({4}));
    controller.reset();
    controller.find(QStringLiteral("   "));
    QCOMPARE(playerIds(controller), QList<unsigned int>({1, 2, 3, 4}));
}

void TestScoutController::appliesGraphicalFiltersAndResets() {
    ScoutController controller(samplePlayers());
    controller.filter(1);
    QCOMPARE(playerIds(controller), QList<unsigned int>({2, 3}));
    controller.filter(std::nullopt, QStringLiteral(" mid "));
    QCOMPARE(playerIds(controller), QList<unsigned int>({2}));
    controller.reset();
    controller.filter(1, QStringLiteral("DEF"));
    QCOMPARE(playerIds(controller), QList<unsigned int>({3}));
    controller.filter(2);
    QVERIFY(controller.players().empty());
    controller.reset();
    QCOMPARE(playerIds(controller), QList<unsigned int>({1, 2, 3, 4}));
}

void TestScoutController::sortsByAllFields_data() {
    QTest::addColumn<QString>("field");
    QTest::addColumn<QString>("direction");
    QTest::addColumn<QList<unsigned int>>("expected");

    QTest::newRow("name-asc") << QStringLiteral("name") << QStringLiteral("asc") << QList<unsigned int>({2, 1, 3, 4});
    QTest::newRow("name-desc") << QStringLiteral("name") << QStringLiteral("desc") << QList<unsigned int>({4, 3, 1, 2});
    QTest::newRow("rating-asc") << QStringLiteral("rating") << QStringLiteral("asc") << QList<unsigned int>({3, 2, 1, 4});
    QTest::newRow("rating-desc") << QStringLiteral("rating") << QStringLiteral("desc") << QList<unsigned int>({4, 1, 2, 3});
    QTest::newRow("value-asc") << QStringLiteral("marketValue") << QStringLiteral("asc") << QList<unsigned int>({1, 3, 4, 2});
    QTest::newRow("value-desc") << QStringLiteral("marketValue") << QStringLiteral("desc") << QList<unsigned int>({2, 4, 3, 1});
    QTest::newRow("goals-asc") << QStringLiteral("goals") << QStringLiteral("asc") << QList<unsigned int>({3, 2, 1, 4});
    QTest::newRow("goals-desc") << QStringLiteral("goals") << QStringLiteral("desc") << QList<unsigned int>({4, 1, 2, 3});
    QTest::newRow("assists-asc") << QStringLiteral("assists") << QStringLiteral("asc") << QList<unsigned int>({3, 4, 1, 2});
    QTest::newRow("assists-desc") << QStringLiteral("assists") << QStringLiteral("desc") << QList<unsigned int>({2, 1, 4, 3});
    QTest::newRow("xg-asc") << QStringLiteral("xg") << QStringLiteral("asc") << QList<unsigned int>({3, 2, 1, 4});
}

void TestScoutController::sortsByAllFields() {
    QFETCH(QString, field);
    QFETCH(QString, direction);
    QFETCH(QList<unsigned int>, expected);
    ScoutController controller(samplePlayers());
    const auto result = controller.executeText(QStringLiteral("sort field=%1 order=%2").arg(field, direction));
    QVERIFY(std::holds_alternative<ParsedCommand>(result));
    QCOMPARE(playerIds(controller), expected);
}

void TestScoutController::updatesRatingAndKeepsItAfterReset() {
    ScoutController controller(samplePlayers());
    QVERIFY(controller.updatePlayerRating(2, 9.4));
    QCOMPARE(controller.players()[1].rating, 9.4);
    controller.filter(1);
    controller.reset();
    QCOMPARE(controller.players()[1].rating, 9.4);
    QVERIFY(!controller.updatePlayerRating(999, 8.0));
    QVERIFY(!controller.updatePlayerRating(2, -1.0));
}

void TestScoutController::preservesTiesAndPlacesNanLast() {
    auto players = samplePlayers();
    players[0].rating = players[1].rating;
    players[2].rating = std::numeric_limits<double>::quiet_NaN();

    ScoutController controller(players);
    controller.sort(SortField::Rating, SortOrder::Ascending);
    QCOMPARE(playerIds(controller), QList<unsigned int>({1, 2, 4, 3}));
    controller.sort(SortField::Rating, SortOrder::Descending);
    QCOMPARE(playerIds(controller), QList<unsigned int>({4, 1, 2, 3}));
}

void TestScoutController::executesTextSequenceFromOriginal() {
    ScoutController controller(samplePlayers());
    QVERIFY(std::holds_alternative<ParsedCommand>(controller.executeText(QStringLiteral("find \"mohamed salah\""))));
    QCOMPARE(playerIds(controller), QList<unsigned int>({1}));
    QVERIFY(std::holds_alternative<ParsedCommand>(controller.executeText(QStringLiteral("filter team=1"))));
    QCOMPARE(playerIds(controller), QList<unsigned int>({2, 3}));
    QVERIFY(std::holds_alternative<ParsedCommand>(controller.executeText(QStringLiteral("filter position=MID"))));
    QCOMPARE(playerIds(controller), QList<unsigned int>({1, 2}));
    QVERIFY(std::holds_alternative<ParsedCommand>(controller.executeText(QStringLiteral("sort field=goals order=asc"))));
    QCOMPARE(playerIds(controller), QList<unsigned int>({2, 1}));
    QVERIFY(std::holds_alternative<ParsedCommand>(controller.executeText(QStringLiteral("filter team=999"))));
    QVERIFY(controller.players().empty());
    QVERIFY(std::holds_alternative<ParsedCommand>(controller.executeText(QStringLiteral("find Saliba"))));
    QCOMPARE(playerIds(controller), QList<unsigned int>({3}));
    QVERIFY(std::holds_alternative<ParsedCommand>(controller.executeText(QStringLiteral("reset"))));
    QCOMPARE(playerIds(controller), QList<unsigned int>({1, 2, 3, 4}));
}

void TestScoutController::preservesResultOnInvalidCommand() {
    ScoutController controller(samplePlayers());
    controller.filter(1);
    const auto result = controller.executeText(QStringLiteral("filter team=2 position=INVALID"));
    QVERIFY(std::holds_alternative<QString>(result));
    QCOMPARE(playerIds(controller), QList<unsigned int>({2, 3}));
    QVERIFY_EXCEPTION_THROWN(controller.filter(-1), std::invalid_argument);
    QVERIFY_EXCEPTION_THROWN(controller.sort(static_cast<SortField>(-1)), std::invalid_argument);
    QCOMPARE(playerIds(controller), QList<unsigned int>({2, 3}));
}

void TestScoutController::preservesOriginalCollection() {
    auto original = samplePlayers();
    ScoutController controller(original);
    original[0].name = QStringLiteral("Изменённое имя");
    controller.sort(SortField::Assists, SortOrder::Descending);
    controller.filter(1);
    controller.reset();
    QCOMPARE(playerIds(controller), QList<unsigned int>({1, 2, 3, 4}));
    QCOMPARE(controller.players()[0].name, QStringLiteral("Mohamed Salah"));
    QCOMPARE(controller.players()[0].goals, 10);

    controller.setPlayers({original[0]});
    controller.find(QStringLiteral("Salah"));
    QVERIFY(controller.players().empty());
    controller.reset();
    QCOMPARE(playerIds(controller), QList<unsigned int>({1}));
    QCOMPARE(controller.players()[0].name, original[0].name);
}

void TestScoutController::comparesPlayersOutsideFilter() {
    ScoutController controller(samplePlayers());
    controller.filter(1);
    const auto result = controller.comparePlayers(1, 4);
    QVERIFY(std::holds_alternative<PlayerComparison>(result));
    QCOMPARE(playerIds(controller), QList<unsigned int>({2, 3}));
}

QTEST_APPLESS_MAIN(TestScoutController)
#include "TestScoutController.moc"
