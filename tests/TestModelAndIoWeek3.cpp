#include "io/DatabaseManager.h"
#include "io/LiveFeedFetcher.h"
#include "model/LeagueRepository.h"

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
    void liveFeedLoadsConfigAndSwitchesUrlsWithFallback();
    void mergesEspnStandingsStatisticsAndTransfermarktValues();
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

void TestWeek3ModelIo::liveFeedLoadsConfigAndSwitchesUrlsWithFallback() {
    LiveFeedFetcher fetcher;
    QVERIFY(fetcher.endpoints().leagueFeedUrl.contains(QStringLiteral("premierleague.com")));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    const QString localJsonPath = tmp.filePath(QStringLiteral("custom_feed.json"));
    QFile jsonFile(localJsonPath);
    QVERIFY(jsonFile.open(QIODevice::WriteOnly));
    jsonFile.write(R"json({
        "teams": [{"id": 1, "code": 3, "name": "Arsenal", "short_name": "ARS", "position": 1}],
        "elements": [{
            "id": 12, "code": 223340, "web_name": "Saka", "first_name": "Bukayo", "second_name": "Saka",
            "team": 1, "element_type": 3, "goals_scored": 5, "assists": 4, "minutes": 860,
            "clean_sheets": 6, "yellow_cards": 1, "red_cards": 0,
            "expected_goals": "4.20", "expected_assists": "3.10", "ict_index": "84.5",
            "form": "8.2", "now_cost": 100, "total_points": 70
        }]
    })json");
    jsonFile.close();

    const QString cfgPath = tmp.filePath(QStringLiteral("feeds_custom.json"));
    QFile cfgFile(cfgPath);
    QVERIFY(cfgFile.open(QIODevice::WriteOnly));
    const QByteArray cfgPayload = QString(
        "{\"leagueName\":\"Custom League\",\"leagueFeedUrl\":\"%1\",\"fallbackFeedUrls\":[\"%2\"]}")
        .arg(tmp.filePath(QStringLiteral("missing_primary.json")), localJsonPath)
        .toUtf8();
    cfgFile.write(cfgPayload);
    cfgFile.close();

    QString err;
    QVERIFY2(fetcher.loadEndpointsFromFile(cfgPath, &err), qPrintable(err));
    QCOMPARE(fetcher.endpoints().leagueName, QStringLiteral("Custom League"));

    qRegisterMetaType<std::vector<Team>>("std::vector<Team>");
    qRegisterMetaType<std::vector<Player>>("std::vector<Player>");
    QSignalSpy readySpy(&fetcher, &LiveFeedFetcher::leagueDataReady);
    QSignalSpy errSpy(&fetcher, &LiveFeedFetcher::fetchError);

    fetcher.fetchLiveLeagueData();
    QVERIFY2(readySpy.wait(3000), errSpy.isEmpty() ? "Timeout" : qPrintable(errSpy.first().first().toString()));
    QCOMPARE(readySpy.count(), 1);
    QCOMPARE(errSpy.count(), 0);
    QCOMPARE(readySpy.first().at(0).toString(), QStringLiteral("Custom League"));

    const auto gotTeams = readySpy.first().at(1).value<std::vector<Team>>();
    const auto gotPlayers = readySpy.first().at(2).value<std::vector<Player>>();
    QCOMPARE(gotTeams.size(), std::size_t(1));
    QCOMPARE(gotPlayers.size(), std::size_t(1));
    QCOMPARE(gotPlayers.front().name, QStringLiteral("Saka"));

    QVERIFY(!fetcher.loadEndpointsFromFile(tmp.filePath(QStringLiteral("absent_cfg.json")), &err));
}

void TestWeek3ModelIo::mergesEspnStandingsStatisticsAndTransfermarktValues() {
    LiveFeedFetcher fetcher;
    QString err;
    QVERIFY2(fetcher.loadEndpointsFromFile(QStringLiteral("data/feeds.json"), &err), qPrintable(err));
    QCOMPARE(fetcher.endpoints().leagueKey, QStringLiteral("epl"));
    QVERIFY(fetcher.availableLeagues().contains(QStringLiteral("laliga")));

    QVERIFY(fetcher.selectLeague(QStringLiteral("laliga"), &err));
    QCOMPARE(fetcher.endpoints().transfermarktComp, QStringLiteral("ES1"));
    QVERIFY(fetcher.endpoints().espnStandingsUrl.contains(QStringLiteral("esp.1")));
    QVERIFY(fetcher.endpoints().espnRosterUrlTemplate.contains(QStringLiteral("esp.1/teams/%1/roster")));
    QVERIFY(!fetcher.selectLeague(QStringLiteral("unknown_league"), &err));
    QVERIFY(fetcher.selectLeague(QStringLiteral("epl"), &err));

    const QByteArray espnStandings = R"json({"children":[{"standings":{"entries":[
        {"team":{"id":"359","displayName":"Arsenal","shortDisplayName":"Arsenal","abbreviation":"ARS"},"stats":[{"name":"rank","value":1}]},
        {"team":{"id":"382","displayName":"Manchester City","shortDisplayName":"Man City","abbreviation":"MCI"},"stats":[{"name":"rank","value":2}]}
    ]}}]})json";
    std::vector<Team> eplTeams = {
        Team{1, 3, QStringLiteral("Arsenal"), QStringLiteral("ARS"), 5},
        Team{2, 43, QStringLiteral("Man City"), QStringLiteral("MCI"), 6}
    };
    QCOMPARE(LiveFeedFetcher::mergeEspnStandings(espnStandings, eplTeams), 2);
    QCOMPARE(eplTeams[0].leaguePosition, 1u);
    QCOMPARE(eplTeams[1].leaguePosition, 2u);

    std::vector<Team> newLeagueTeams;
    QCOMPARE(LiveFeedFetcher::mergeEspnStandings(espnStandings, newLeagueTeams), 2);
    QCOMPARE(newLeagueTeams.size(), std::size_t(2));

    Player haaland{7, 0, QStringLiteral("Haaland"), 2, QStringLiteral("FWD"), 8.1, 180.0, 9, 1, false};
    haaland.fullName = QStringLiteral("Erling Haaland");
    Player saka{12, 0, QStringLiteral("Saka"), 1, QStringLiteral("MID"), 7.9, 140.0, 5, 4, false};
    saka.fullName = QStringLiteral("Bukayo Saka");
    Player raya{1, 0, QStringLiteral("Raya"), 1, QStringLiteral("GK"), 7.4, 40.0, 0, 0, false};
    raya.fullName = QStringLiteral("David Raya");
    std::vector<Player> players = {haaland, saka, raya};

    const QByteArray espnStats = R"json({"stats":[
        {"name":"goalsLeaders","leaders":[{"athlete":{"displayName":"Erling Haaland"},"value":12},{"athlete":{"displayName":"David Raya"},"value":1}]},
        {"name":"assistsLeaders","leaders":[{"athlete":{"displayName":"Bukayo Saka"},"value":7}]}
    ]})json";
    QCOMPARE(LiveFeedFetcher::mergeEspnLeaders(espnStats, players), 3);
    QCOMPARE(players[0].goals, static_cast<unsigned short>(12));
    QCOMPARE(players[1].assists, static_cast<unsigned short>(7));
    QCOMPARE(players[2].goals, static_cast<unsigned short>(0));

    const QByteArray tmSquad = R"json({"players":[
        {"id":"418560","name":"Erling Haaland","imageUrl":"https://img.a.transfermarkt.technology/portrait/big/418560-1.jpg","position":"Centre-Forward","marketValue":200000000},
        {"id":"999999","name":"Youth GK","position":"Goalkeeper","marketValue":null}
    ]})json";
    QHash<unsigned int, QString> portraitUrls;
    QCOMPARE(LiveFeedFetcher::mergeTransfermarktSquad(tmSquad, 2, players, &portraitUrls), 1);
    QCOMPARE(players[0].marketValueM, 200.0);
    QCOMPARE(players[0].photoCode, 418560u);
    QVERIFY(portraitUrls.value(418560u).contains(QStringLiteral("418560")));

    std::vector<Player> tmBuilt;
    QCOMPARE(LiveFeedFetcher::mergeTransfermarktSquad(tmSquad, 1, tmBuilt), 2);
    QCOMPARE(tmBuilt[0].position, QStringLiteral("FWD"));
    QCOMPARE(tmBuilt[1].position, QStringLiteral("GK"));

    const QByteArray tmSearch = R"json({"results":[
        {"id":"418560","name":"Erling Haaland","marketValue":220000000}
    ]})json";
    QCOMPARE(LiveFeedFetcher::parseTransfermarktPrice(tmSearch, QStringLiteral("Erling Haaland")), 220.0);

    // Проверка разбора полного состава клуба из ESPN Roster (включая правило GK -> 0 голов)
    const QByteArray espnRosterJson = R"json({"athletes":[
        {"id":"134283","lastName":"Courtois","displayName":"Thibaut Courtois","position":{"abbreviation":"G","name":"Goalkeeper"},
         "statistics":{"splits":{"categories":[{"stats":[
             {"name":"appearances","value":12},{"name":"subIns","value":0},{"name":"totalGoals","value":1},{"name":"saves","value":32}
         ]}]}}},
        {"id":"235818","lastName":"Valverde","displayName":"Federico Valverde","position":{"abbreviation":"M","name":"Midfielder"},
         "statistics":{"splits":{"categories":[{"stats":[
             {"name":"appearances","value":16},{"name":"subIns","value":1},{"name":"yellowCards","value":2},
             {"name":"goalAssists","value":3},{"name":"totalShots","value":18},{"name":"shotsOnTarget","value":4},{"name":"totalGoals","value":5}
         ]}]}}},
        {"id":"300001","lastName":"Mbappé","displayName":"Kylian Mbappé","position":{"abbreviation":"F","name":"Forward"},
         "statistics":{"splits":{"categories":[{"stats":[
             {"name":"appearances","value":15},{"name":"subIns","value":0},{"name":"totalGoals","value":11},{"name":"goalAssists","value":2}
         ]}]}}}
    ]})json";
    std::vector<Player> espnRosterPlayers;
    QCOMPARE(LiveFeedFetcher::mergeEspnRoster(espnRosterJson, 1, espnRosterPlayers), 3);
    QCOMPARE(espnRosterPlayers[0].fullName, QStringLiteral("Federico Valverde"));
    QCOMPARE(espnRosterPlayers[0].position, QStringLiteral("MID"));
    QCOMPARE(espnRosterPlayers[0].goals, static_cast<unsigned short>(5));
    QCOMPARE(espnRosterPlayers[0].assists, static_cast<unsigned short>(3));
    QCOMPARE(espnRosterPlayers[0].yellowCards, 2);
    QVERIFY(espnRosterPlayers[0].minutes > 1000);
    QCOMPARE(espnRosterPlayers[1].position, QStringLiteral("FWD"));
    QCOMPARE(espnRosterPlayers[2].position, QStringLiteral("GK"));
    QCOMPARE(espnRosterPlayers[2].goals, static_cast<unsigned short>(0));
}

QTEST_GUILESS_MAIN(TestWeek3ModelIo)
#include "TestModelAndIoWeek3.moc"
