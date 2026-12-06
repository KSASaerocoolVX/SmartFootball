#pragma once

#include "model/Player.h"
#include "model/Team.h"

#include <QByteArray>
#include <QObject>
#include <QSet>
#include <QString>
#include <QThread>
#include <atomic>
#include <deque>
#include <memory>
#include <vector>

// Загрузчик фида, эмблем и портретов (WinINET)
class LiveFeedFetcher : public QObject {
    Q_OBJECT

public:
    explicit LiveFeedFetcher(QObject* parent = nullptr);
    ~LiveFeedFetcher() override;

    static bool parsePremierLeagueJson(const QByteArray& jsonBytes,
                                       std::vector<Team>& outTeams,
                                       std::vector<Player>& outPlayers,
                                       QString* errorMsg = nullptr);

    bool isSyncing() const { return m_isSyncing; }
    void fetchLiveLeagueData();
    void requestTeamBadge(unsigned int badgeCode);
    void requestPortrait(unsigned int photoCode);

signals:
    void leagueDataReady(const QString& leagueName,
                         const std::vector<Team>& teams,
                         const std::vector<Player>& players);
    void fetchError(const QString& error);
    void badgeReady(unsigned int badgeCode, const QString& filePath);
    void portraitReady(unsigned int photoCode, const QString& filePath);

private:
    struct DownloadTask {
        bool isBadge = false;
        unsigned int code = 0;
        QString key;
        QString url;
        QString fallbackUrl;
        QString destPath;
    };

    QString cacheDir() const;
    void enqueueDownload(const DownloadTask& task);
    void pumpDownloadQueue();
    void trackWorker(QThread* worker);

    std::shared_ptr<std::atomic<bool>> m_cancelFlag = std::make_shared<std::atomic<bool>>(false);
    bool m_isSyncing = false;
    std::deque<DownloadTask> m_downloadQueue;
    QSet<QString> m_inFlightKeys;
    QSet<QString> m_failedKeys;
    QSet<QThread*> m_activeThreads;
    int m_activeDownloads = 0;
};
