#include "io/DatabaseManager.h"
#include "io/LiveFeedFetcher.h"
#include "model/LeagueRepository.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

class TestWeek3ModelIo : public QObject {
    Q_OBJECT

private slots:
    void validatesExtendedPlayerFieldsAndGoalkeeperRule();
    void computesFiveNormalizedScoresAndOverall();
    void repositoryFiltersSortsByXgAndUpdatesValuations();
    void databaseLoadsExtendedAndFull20ClubXml();
    void liveFeedParsesJsonAndHandlesErrors();
};

void TestWeek3ModelIo::validatesExtendedPlayerFieldsAndGoalkeeperRule() {
    Player gk;
    QVERIFY(gk.setIdChecked(10));
    gk.teamId = 1;
    gk.name = QStringLiteral("David Raya");
    gk.position = QStringLiteral("GK");
    QVERIFY(gk.setRatingChecked(0.0));
    QVERIFY(gk.setRatingChecked(7.44));
    QVERIFY(!gk.setRatingChecked(-0.1));
    QVERIFY(!gk.setRatingChecked(10.5));

    // Честный отказ: у вратаря нельзя выставить > 0 голов через сеттер
    QVERIFY(!gk.setGoalsChecked(1));
    QVERIFY(gk.setGoalsChecked(0));
    QVERIFY(gk.setAssistsChecked(0));
    QVERIFY(gk.setXgChecked(0.0));
    QVERIFY(!gk.setXgChecked(-0.5));
    QVERIFY(!gk.setMinutesChecked(-10));
    QVERIFY(gk.setMinutesChecked(900));
    gk.setScoutNoteChecked(QStringLiteral("  Надёжный вратарь  "));
    QCOMPARE(gk.scoutNote, QStringLiteral("Надёжный вратарь"));
    QVERIFY(gk.isValid());
}

void TestWeek3ModelIo::computesFiveNormalizedScoresAndOverall() {
    Player star;
    star.id = 7;
    star.teamId = 3;
    star.name = QStringLiteral("Haaland");
    star.fullName = QStringLiteral("Erling Braut Haaland");
    star.position = QStringLiteral("FWD");
    star.rating = 8.25;
    star.marketValueM = 200.0;
    star.goals = 9;
    star.assists = 1;
    star.xG = 7.64;
    star.xA = 0.92;
    star.ictIndex = 92.0;
    star.form = 9.8;
    star.minutes = 889;

    QVERIFY(star.attackScore() >= 90 && star.attackScore() <= 100);
    QVERIFY(star.creativityScore() >= 0 && star.creativityScore() <= 100);
    QVERIFY(star.influenceScore() >= 80 && star.influenceScore() <= 100);
    QVERIFY(star.formScore() >= 80 && star.formScore() <= 100);
    QVERIFY(star.availabilityScore() >= 90 && star.availabilityScore() <= 100);
    QVERIFY(star.overallIndexStub() >= 75 && star.overallIndexStub() <= 100);
    QCOMPARE(star.displayFullName(), QStringLiteral("Erling Braut Haaland"));
}

void TestWeek3ModelIo::repositoryFiltersSortsByXgAndUpdatesValuations() {
    LeagueRepository repo;
    Team t1{1, 3, QStringLiteral("Arsenal"), QStringLiteral("ARS"), 2};
    Team t2{2, 14, QStringLiteral("Liverpool"), QStringLiteral("LIV"), 1};

    Player p1{1, 0, QStringLiteral("Saka"), 1, QStringLiteral("MID"), 7.8, 150.0, 5, 4, false};
    p1.xG = 4.20;
    Player p2{2, 0, QStringLiteral("Salah"), 2, QStringLiteral("MID"), 8.1, 55.0, 8, 6, true};
    p2.fullName = QStringLiteral("Mohamed Salah Ghaly");
    p2.xG = 6.85;

    QVERIFY(repo.setData({t1, t2}, {p1, p2}));

    const auto sortedTeams = repo.sortedTeamsByPosition();
    QCOMPARE(sortedTeams.size(), std::size_t(2));
    QCOMPARE(sortedTeams[0].shortName, QStringLiteral("LIV"));
    QCOMPARE(repo.playerCountForTeam(1), 1);

    repo.setSortField(PlayerSortField::XgDesc);
    const auto byXg = repo.filteredAndSortedPlayers();
    QCOMPARE(byXg.size(), std::size_t(2));
    QCOMPARE(byXg[0].name, QStringLiteral("Salah"));

    QVERIFY(repo.findPlayerByName(QStringLiteral("Ghaly")) != nullptr);
    QVERIFY(repo.toggleFavorite(1));
    QCOMPARE(repo.favoriteCount(), 2);

    QVERIFY(!repo.updatePlayerValuation(1, 12.0, 50.0, QStringLiteral("Bad rating")));
    QVERIFY(repo.updatePlayerValuation(1, 8.35, 155.0, QStringLiteral("Лидер атаки")));
    const Player* updated = repo.findPlayerById(1);
    QVERIFY(updated != nullptr);
    QCOMPARE(updated->rating, 8.35);
    QCOMPARE(updated->scoutNote, QStringLiteral("Лидер атаки"));
}

void TestWeek3ModelIo::databaseLoadsExtendedAndFull20ClubXml() {
    LeagueRepository repo;
    QString err;
    QVERIFY2(DatabaseManager::loadFromFile(QStringLiteral("data/league.xml"), repo, &err), qPrintable(err));
    QCOMPARE(repo.teams().size(), std::size_t(8));
    QCOMPARE(repo.players().size(), std::size_t(14));

    const Player* salah = repo.findPlayerById(4);
    QVERIFY(salah != nullptr);
    QCOMPARE(salah->fullName, QStringLiteral("Mohamed Salah"));
    QVERIFY(salah->xG > 6.0);
    QVERIFY(salah->minutes > 800);
    QVERIFY(!salah->scoutNote.isEmpty());

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString roundtripPath = tmp.filePath(QStringLiteral("extended.xml"));
    QVERIFY2(DatabaseManager::saveToFile(roundtripPath, repo, &err), qPrintable(err));

    LeagueRepository restored;
    QVERIFY2(DatabaseManager::loadFromFile(roundtripPath, restored, &err), qPrintable(err));
    const Player* restoredSalah = restored.findPlayerById(4);
    QVERIFY(restoredSalah != nullptr);
    QCOMPARE(restoredSalah->xG, salah->xG);
    QCOMPARE(restoredSalah->minutes, salah->minutes);
    QCOMPARE(restoredSalah->scoutNote, salah->scoutNote);

    LeagueRepository fullRepo;
    QVERIFY2(DatabaseManager::loadFromFile(QStringLiteral("data/premier_league_20.xml"), fullRepo, &err), qPrintable(err));
    QCOMPARE(fullRepo.teams().size(), std::size_t(20));
    QVERIFY(fullRepo.players().size() >= 250);
}

void TestWeek3ModelIo::liveFeedParsesJsonAndHandlesErrors() {
    const QByteArray sampleJson = R"json({
        "teams": [
            {"id": 1, "code": 3, "name": "Arsenal", "short_name": "ARS", "position": 1},
            {"id": 2, "code": 14, "name": "Liverpool", "short_name": "LIV", "position": 2}
        ],
        "elements": [
            {"id": 10, "code": 154561, "web_name": "Raya", "first_name": "David", "second_name": "Raya",
             "team": 1, "element_type": 1, "goals_scored": 0, "assists": 0, "minutes": 900,
             "clean_sheets": 7, "yellow_cards": 1, "red_cards": 0,
             "expected_goals": "0.00", "expected_assists": "0.01", "ict_index": "19.7",
             "form": "6.0", "now_cost": 55, "total_points": 50},
            {"id": 20, "code": 118748, "web_name": "Salah", "first_name": "Mohamed", "second_name": "Salah",
             "team": 2, "element_type": 3, "goals_scored": 8, "assists": 6, "minutes": 890,
             "clean_sheets": 5, "yellow_cards": 0, "red_cards": 0,
             "expected_goals": "6.85", "expected_assists": "4.40", "ict_index": "98.4",
             "form": "9.5", "now_cost": 130, "total_points": 92}
        ]
    })json";

    std::vector<Team> teams;
    std::vector<Player> players;
    QString err;
    QVERIFY2(LiveFeedFetcher::parsePremierLeagueJson(sampleJson, teams, players, &err), qPrintable(err));
    QCOMPARE(teams.size(), std::size_t(2));
    QCOMPARE(players.size(), std::size_t(2));
    QCOMPARE(players[1].fullName, QStringLiteral("Mohamed Salah"));
    QCOMPARE(players[1].position, QStringLiteral("MID"));
    QCOMPARE(players[1].marketValueM, 55.0);
    QVERIFY(players[1].rating >= 7.5 && players[1].rating <= 9.2);

    std::vector<Team> badTeams;
    std::vector<Player> badPlayers;
    QVERIFY(!LiveFeedFetcher::parsePremierLeagueJson(QByteArray("{"), badTeams, badPlayers, &err));
    QVERIFY(!err.isEmpty());
}

QTEST_GUILESS_MAIN(TestWeek3ModelIo)
#include "TestModelAndIoWeek3.moc"
