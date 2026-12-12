#include "logic/PlayerComparison.h"

#include <QtTest>

#include <limits>

namespace {

const Player first{1, 21, QStringLiteral("Saka"), 1, QStringLiteral("MID"), 8.0, 150.0, 5, 4, true, 6.25, 4.75};
const Player second{2, 22, QStringLiteral("Haaland"), 3, QStringLiteral("FWD"), 8.5, 200.0, 9, 1, false, 8.10, 1.35};

}  // namespace

class TestPlayerComparison : public QObject {
    Q_OBJECT

private slots:
    void returnsBothPlayersAndSignedDifferences();
    void handlesEqualStatistics();
    void rejectsInvalidSelections_data();
    void rejectsInvalidSelections();
    void rejectsEmptyCollection();
    void leavesSourceObjectsIntact();
};

void TestPlayerComparison::returnsBothPlayersAndSignedDifferences() {
    const auto result = comparePlayersById({first, second}, first.id, second.id);
    const auto* comparison = std::get_if<PlayerComparison>(&result);
    QVERIFY(comparison);
    QCOMPARE(comparison->first.id, 1u);
    QCOMPARE(comparison->first.name, QStringLiteral("Saka"));
    QCOMPARE(comparison->first.teamId, 1u);
    QCOMPARE(comparison->first.position, QStringLiteral("MID"));
    QCOMPARE(comparison->first.goalContributions(), 9u);
    QCOMPARE(comparison->second.id, 2u);
    QCOMPARE(comparison->second.name, QStringLiteral("Haaland"));
    QCOMPARE(comparison->second.teamId, 3u);
    QCOMPARE(comparison->second.position, QStringLiteral("FWD"));
    QCOMPARE(comparison->second.goalContributions(), 10u);

    QCOMPARE(comparison->ratingDifference, -0.5);
    QCOMPARE(comparison->marketValueDifferenceM, -50.0);
    QCOMPARE(comparison->goalsDifference, -4);
    QCOMPARE(comparison->assistsDifference, 3);
    QCOMPARE(comparison->goalContributionsDifference, -1);
    QCOMPARE(comparison->xGDifference, -1.85);
    QCOMPARE(comparison->xADifference, 3.4);

    const auto reversed = comparePlayersById({first, second}, second.id, first.id);
    QVERIFY(std::holds_alternative<PlayerComparison>(reversed));
    QCOMPARE(std::get<PlayerComparison>(reversed).goalContributionsDifference, 1);
}

void TestPlayerComparison::handlesEqualStatistics() {
    Player sameStats = first;
    sameStats.id = second.id;
    const auto result = comparePlayersById({first, sameStats}, first.id, sameStats.id);
    const auto* comparison = std::get_if<PlayerComparison>(&result);
    QVERIFY(comparison);
    QCOMPARE(comparison->ratingDifference, 0.0);
    QCOMPARE(comparison->marketValueDifferenceM, 0.0);
    QCOMPARE(comparison->goalsDifference, 0);
    QCOMPARE(comparison->assistsDifference, 0);
    QCOMPARE(comparison->goalContributionsDifference, 0);
}

void TestPlayerComparison::rejectsInvalidSelections_data() {
    QTest::addColumn<qlonglong>("firstId");
    QTest::addColumn<qlonglong>("secondId");
    QTest::addColumn<QString>("expectedPart");

    QTest::newRow("same-id") << 1LL << 1LL << QStringLiteral("разных игроков");
    QTest::newRow("first-missing") << 9LL << 2LL << QStringLiteral("ID 9 не найден");
    QTest::newRow("second-missing") << 1LL << 8LL << QStringLiteral("ID 8 не найден");
    QTest::newRow("zero-id") << 0LL << 1LL << QStringLiteral("положительных ID");
    QTest::newRow("negative-id") << 1LL << -2LL << QStringLiteral("положительных ID");
    QTest::newRow("out-of-range-id") << static_cast<qlonglong>(std::numeric_limits<unsigned int>::max())
                                    << 2LL << QStringLiteral("положительных ID");
}

void TestPlayerComparison::rejectsInvalidSelections() {
    QFETCH(qlonglong, firstId);
    QFETCH(qlonglong, secondId);
    QFETCH(QString, expectedPart);
    const auto result = comparePlayersById({first, second}, firstId, secondId);
    const auto* error = std::get_if<QString>(&result);
    QVERIFY(error);
    QVERIFY2(error->contains(expectedPart), qPrintable(*error));
}

void TestPlayerComparison::rejectsEmptyCollection() {
    const auto result = comparePlayersById({}, 1, 2);
    QVERIFY(std::holds_alternative<QString>(result));
    QVERIFY(std::get<QString>(result).contains(QStringLiteral("ID 1 не найден")));
}

void TestPlayerComparison::leavesSourceObjectsIntact() {
    std::vector<Player> players{first, second};
    auto result = comparePlayersById(players, first.id, second.id);
    auto* comparison = std::get_if<PlayerComparison>(&result);
    QVERIFY(comparison);
    comparison->first.name.clear();
    comparison->second.goals = 0;
    QCOMPARE(players[0].name, first.name);
    QCOMPARE(players[0].rating, first.rating);
    QCOMPARE(players[0].isFavorite, first.isFavorite);
    QCOMPARE(players[1].goals, second.goals);
    QCOMPARE(players[1].marketValueM, second.marketValueM);
}

QTEST_APPLESS_MAIN(TestPlayerComparison)
#include "TestPlayerComparison.moc"
