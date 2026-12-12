#include "io/LiveFeedFetcher.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wininet.h>
#endif

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <map>

namespace {

double jsonDbl(const QJsonValue& v) { return v.isDouble() ? v.toDouble() : (v.isString() ? v.toString().toDouble() : 0.0); }

QString normText(QString s) {
    s.replace(QChar(0x00F8), 'o').replace(QChar(0x00D8), 'o').replace(QChar(0x0142), 'l').replace(QChar(0x0141), 'l').replace(QChar(0x00DF), "ss");
    QString out;
    for (const QChar& c : s.normalized(QString::NormalizationForm_KD))
        if (c.category() != QChar::Mark_NonSpacing) out.append(c.isLetterOrNumber() ? c.toLower() : QLatin1Char(' '));
    return out.simplified();
}

QString clubKey(const QString& raw) {
    QStringList t = normText(raw).split(' ', Qt::SkipEmptyParts);
    t.erase(std::remove_if(t.begin(), t.end(), [](const QString& w) { return w == "fc" || w == "afc" || w == "cf" || w == "sc"; }), t.end());
    static const QHash<QString, QString> aliases = {
        {"man city", "manchester city"}, {"man utd", "manchester united"}, {"man united", "manchester united"},
        {"spurs", "tottenham"}, {"tottenham hotspur", "tottenham"}, {"wolves", "wolverhampton"},
        {"wolverhampton wanderers", "wolverhampton"}, {"nottm forest", "nottingham forest"}, {"nott m forest", "nottingham forest"},
        {"brighton hove albion", "brighton"}, {"brighton and hove albion", "brighton"},
        {"west ham united", "west ham"}, {"newcastle united", "newcastle"}, {"leeds united", "leeds"}, {"ipswich town", "ipswich"}
    };
    return aliases.value(t.join(' '), t.join(' '));
}

bool samePlayer(const Player& p, const QString& extRaw, bool sameClub) {
    const QString ext = normText(extRaw), full = normText(p.fullName), web = normText(p.name);
    if (ext.isEmpty()) return false;
    if ((!full.isEmpty() && ext == full) || (sameClub && ext == web)) return true;
    const QStringList et = ext.split(' ', Qt::SkipEmptyParts), ft = full.split(' ', Qt::SkipEmptyParts);
    if (et.size() >= 2 && ft.size() >= 2 && et.first() == ft.first() &&
        (et.last() == ft.last() || full.contains(et.last()) || ext.contains(ft.last()))) return true;
    if (et.size() >= 2 && !ft.isEmpty() && !web.isEmpty() && et.last() == web && et.first().startsWith(ft.first().left(1))) return true;
    return sameClub ? (!web.isEmpty() && et.contains(web)) : (et.size() == 1 && ext.size() >= 5 && ext == web);
}

double eurToM(const QJsonValue& v) {
    if (!v.isDouble() || !std::isfinite(v.toDouble()) || v.toDouble() <= 0.0) return -1.0;
    const double d = v.toDouble();
    return std::round(((d >= 10000.0) ? (d / 1000000.0) : d) * 10.0) / 10.0;
}

QString mapPos(const QString& tmPos, int elem = 0) {
    if (elem > 0) return elem == 1 ? "GK" : (elem == 2 ? "DEF" : (elem == 4 ? "FWD" : "MID"));
    const QString s = tmPos.toLower();
    if (s.contains("goalkeeper")) return "GK";
    if (s.contains("back") || s.contains("defender")) return "DEF";
    return (s.contains("forward") || s.contains("striker") || s.contains("winger")) ? "FWD" : "MID";
}

bool isValidImg(const QByteArray& b) {
    return b.size() >= 12 && (b.startsWith("\x89PNG\r\n\x1a\n") || (b.startsWith("RIFF") && b.mid(8, 4) == "WEBP") ||
           (static_cast<unsigned char>(b[0]) == 0xFF && static_cast<unsigned char>(b[1]) == 0xD8 && static_cast<unsigned char>(b[2]) == 0xFF));
}

bool writeCache(const QString& path, const QByteArray& bytes) {
    if (path.isEmpty() || bytes.isEmpty()) return false;
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
}

const QHash<QString, double>& curatedValues() {
    static const QHash<QString, double> v = {
        {"Haaland", 200.0}, {"Saka", 150.0}, {"Palmer", 130.0}, {"Foden", 140.0}, {"Rice", 120.0}, {"Rodri", 130.0},
        {"Saliba", 80.0}, {"Odegaard", 110.0}, {"Isak", 100.0}, {"Wirtz", 140.0}, {"Salah", 55.0}, {"Van Dijk", 28.0},
        {"Bruno Fernandes", 55.0}, {"Son", 38.0}, {"Watkins", 55.0}, {"Gabriel", 75.0}, {"Raya", 40.0}, {"Alisson", 25.0}
    };
    return v;
}

#ifdef Q_OS_WIN
struct NetH { HINTERNET h = nullptr; ~NetH() { if (h) InternetCloseHandle(h); } };
#endif

bool downloadHttp(const QString& url, const std::atomic<bool>& cancel, QByteArray& out, QString* err) {
#ifdef Q_OS_WIN
    out.clear();
    NetH ses{InternetOpenW(L"SmartFootball/1.0", INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0)};
    if (!ses.h) { if (err) *err = QString("WinINET open (%1)").arg(GetLastError()); return false; }
    DWORD ms = 12000;
    InternetSetOptionW(ses.h, INTERNET_OPTION_CONNECT_TIMEOUT, &ms, sizeof(ms));
    InternetSetOptionW(ses.h, INTERNET_OPTION_RECEIVE_TIMEOUT, &ms, sizeof(ms));
    const DWORD flags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | (url.startsWith("https://", Qt::CaseInsensitive) ? INTERNET_FLAG_SECURE : 0);
    NetH req{InternetOpenUrlW(ses.h, url.toStdWString().c_str(), nullptr, 0, flags, 0)};
    if (!req.h) { if (err) *err = QString("WinINET %1: %2").arg(GetLastError()).arg(url); return false; }
    DWORD st = 0, sz = sizeof(st), n = 0;
    if (HttpQueryInfoW(req.h, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &st, &sz, nullptr) && st != 200) { if (err) *err = QString("HTTP %1").arg(st); return false; }
    char buf[16384];
    while (!cancel.load(std::memory_order_relaxed) && InternetReadFile(req.h, buf, sizeof(buf), &n) && n > 0) out.append(buf, static_cast<int>(n));
    return !out.isEmpty();
#else
    Q_UNUSED(url) Q_UNUSED(cancel) Q_UNUSED(out)
    if (err) *err = QStringLiteral("WinINET только для Windows."); return false;
#endif
}

bool fetchBytes(const QString& src, const std::atomic<bool>& cancel, QByteArray& out, QString* err) {
    const QString t = src.trimmed();
    if (t.isEmpty()) { if (err) *err = QStringLiteral("Пустая ссылка."); return false; }
    if (t.startsWith("http://", Qt::CaseInsensitive) || t.startsWith("https://", Qt::CaseInsensitive)) return downloadHttp(t, cancel, out, err);
    QString path = t.startsWith("file://", Qt::CaseInsensitive) ? QUrl(t).toLocalFile() : t;
    if (QFileInfo(path).isRelative() && !QFile::exists(path)) {
        const QString rel = QDir(QCoreApplication::applicationDirPath()).filePath(path);
        if (QFile::exists(rel)) path = rel;
    }
    QFile f(path);
    return f.open(QIODevice::ReadOnly) && !(out = f.readAll()).isEmpty();
}

QByteArray fetchJsonArrayCached(const QString& url, const QString& cachePath, const char* key,
                                const std::atomic<bool>& cancel, bool allowNet, bool& madeLive, QJsonArray& arr) {
    QByteArray b;
    if (fetchBytes(cachePath, cancel, b, nullptr)) {
        arr = QJsonDocument::fromJson(b).object().value(key).toArray();
        if (!arr.isEmpty()) return b;
    }
    if (!allowNet || url.isEmpty() || cancel.load(std::memory_order_relaxed)) return {};
    if (madeLive) QThread::msleep(1650);
    madeLive = true;
    if (fetchBytes(url, cancel, b, nullptr)) {
        arr = QJsonDocument::fromJson(b).object().value(key).toArray();
        if (!arr.isEmpty()) writeCache(cachePath, b);
    }
    return b;
}

}  // namespace

LiveFeedFetcher::LiveFeedFetcher(QObject* parent) : QObject(parent) {
    if (QFile::exists(resolveDefaultConfigPath())) loadEndpointsFromFile(resolveDefaultConfigPath());
    if (m_leagues.isEmpty()) m_leagues.insert(m_endpoints.leagueKey, m_endpoints);
}
LiveFeedFetcher::~LiveFeedFetcher() {
    m_cancelFlag->store(true, std::memory_order_relaxed);
    for (QThread* t : QSet<QThread*>(m_activeThreads)) if (t) { t->disconnect(this); t->wait(2000); }
}
QString LiveFeedFetcher::resolveDefaultConfigPath() {
    for (const QString& root : {QCoreApplication::applicationDirPath(), QDir::currentPath()}) {
        QDir d(root);
        for (int i = 0; i < 4; ++i, d.cdUp()) if (QFile::exists(d.filePath("data/feeds.json"))) return QDir::cleanPath(d.filePath("data/feeds.json"));
    }
    return QDir(QCoreApplication::applicationDirPath()).filePath("data/feeds.json");
}
void LiveFeedFetcher::setEndpoints(const FeedEndpoints& endpoints) { m_endpoints = endpoints; m_failedKeys.clear(); }
QStringList LiveFeedFetcher::availableLeagues() const { return m_leagues.isEmpty() ? QStringList{m_endpoints.leagueKey} : m_leagues.keys(); }
bool LiveFeedFetcher::selectLeague(const QString& leagueKey, QString* errorMsg) {
    const QString k = leagueKey.trimmed().toLower();
    if (m_leagues.contains(k)) { setEndpoints(m_leagues.value(k)); return true; }
    if (errorMsg) *errorMsg = QString("Неизвестная лига: %1").arg(leagueKey);
    return false;
}

bool LiveFeedFetcher::loadEndpointsFromFile(const QString& filePath, QString* errorMsg) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) { if (errorMsg) *errorMsg = QString("Конфиг: %1").arg(file.errorString()); return false; }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) { if (errorMsg) *errorMsg = QString("JSON: %1").arg(err.errorString()); return false; }
    const QJsonObject obj = doc.object();
    auto apply = [](const QJsonObject& o, FeedEndpoints ep) {
        auto s = [&](const char* k, QString& dst) { if (o.contains(k)) dst = o.value(k).toString().trimmed(); };
        if (!o.value("leagueName").toString().trimmed().isEmpty()) ep.leagueName = o.value("leagueName").toString().trimmed();
        s("leagueFeedUrl", ep.leagueFeedUrl); s("espnStandingsUrl", ep.espnStandingsUrl); s("espnStatsUrl", ep.espnStatsUrl);
        s("transfermarktUrl", ep.transfermarktUrl); s("transfermarktComp", ep.transfermarktComp);
        s("badgeUrlTemplate", ep.badgeUrlTemplate); s("portraitUrlTemplate", ep.portraitUrlTemplate); s("portraitFallbackTemplate", ep.portraitFallbackTemplate);
        if (o.contains("fallbackFeedUrls")) {
            ep.fallbackFeedUrls.clear();
            for (const QJsonValue& v : o.value("fallbackFeedUrls").toArray()) if (!v.toString().trimmed().isEmpty()) ep.fallbackFeedUrls.append(v.toString().trimmed());
        }
        return ep;
    };

    if (obj.value("leagues").isObject()) {
        const QString baseTm = obj.value("transfermarktUrl").toString("https://transfermarkt-api.fly.dev").trimmed();
        const QJsonObject leaguesObj = obj.value("leagues").toObject();
        QMap<QString, FeedEndpoints> parsed;
        for (auto it = leaguesObj.constBegin(); it != leaguesObj.constEnd(); ++it) {
            if (!it.value().isObject()) continue;
            FeedEndpoints base{it.key().trimmed().toLower(), it.key(), {}, {}, {}, {}, baseTm, {}, {}, {}, {}};
            parsed.insert(base.leagueKey, apply(it.value().toObject(), base));
        }
        if (parsed.isEmpty()) { if (errorMsg) *errorMsg = QStringLiteral("Список 'leagues' пуст."); return false; }
        QString active = obj.value("activeLeague").toString().trimmed().toLower();
        if (!parsed.contains(active)) active = parsed.contains("epl") ? QStringLiteral("epl") : parsed.firstKey();
        m_leagues = parsed; setEndpoints(m_leagues.value(active)); return true;
    }

    if (obj.contains("leagueFeedUrl") && (!obj.value("leagueFeedUrl").isString() || obj.value("leagueFeedUrl").toString().trimmed().isEmpty())) {
        if (errorMsg) *errorMsg = QStringLiteral("Поле 'leagueFeedUrl' пусто."); return false;
    }
    if (obj.contains("fallbackFeedUrls") && !obj.value("fallbackFeedUrls").isArray()) {
        if (errorMsg) *errorMsg = QStringLiteral("Поле 'fallbackFeedUrls' не массив."); return false;
    }
    // Плоский конфиг не ходит во внешние API без явных ссылок
    FeedEndpoints flat;
    flat.leagueKey = QStringLiteral("custom");
    flat.espnStandingsUrl.clear(); flat.espnStatsUrl.clear(); flat.transfermarktUrl.clear(); flat.transfermarktComp.clear();
    flat = apply(obj, flat);
    m_leagues = {{flat.leagueKey, flat}}; setEndpoints(flat); return true;
}

bool LiveFeedFetcher::parsePremierLeagueJson(const QByteArray& jsonBytes, std::vector<Team>& outTeams,
                                             std::vector<Player>& outPlayers, QString* errorMsg) {
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) { if (errorMsg) *errorMsg = err.errorString(); return false; }
    const QJsonArray teamsArr = doc.object().value("teams").toArray(), elemsArr = doc.object().value("elements").toArray();
    if (teamsArr.isEmpty() || elemsArr.isEmpty()) { if (errorMsg) *errorMsg = QStringLiteral("Нет 'teams'/'elements'."); return false; }

    std::vector<Team> teams; std::map<unsigned int, Team> teamMap;
    for (const QJsonValue& v : teamsArr) {
        const QJsonObject o = v.toObject(); Team t;
        const int id = o.value("id").toInt(), code = o.value("code").toInt(), pos = o.value("position").toInt(id);
        if (!t.setIdChecked(id) || code < 0 || pos < 0) continue;
        t.badgeCode = static_cast<unsigned int>(code); t.leaguePosition = static_cast<unsigned int>(pos);
        t.name = o.value("name").toString(); t.shortName = o.value("short_name").toString(); t.normalize();
        if (t.isValid()) { teams.push_back(t); teamMap[t.id] = t; }
    }
    std::sort(teams.begin(), teams.end(), [](const Team& a, const Team& b) { return a.id < b.id; });

    std::map<unsigned int, std::vector<QJsonObject>> grouped;
    for (const QJsonValue& v : elemsArr) {
        const int tid = v.toObject().value("team").toInt();
        if (tid > 0 && teamMap.count(static_cast<unsigned int>(tid))) grouped[static_cast<unsigned int>(tid)].push_back(v.toObject());
    }

    std::vector<Player> players;
    for (const Team& t : teams) {
        auto& roster = grouped[t.id];
        std::sort(roster.begin(), roster.end(), [](const QJsonObject& a, const QJsonObject& b) {
            return a.value("minutes").toInt() != b.value("minutes").toInt()
                       ? a.value("minutes").toInt() > b.value("minutes").toInt() : a.value("total_points").toInt() > b.value("total_points").toInt();
        });
        for (std::size_t i = 0; i < std::min<std::size_t>(15, roster.size()); ++i) {
            const QJsonObject& o = roster[i]; Player p;
            if (!p.setIdChecked(o.value("id").toInt()) || o.value("code").toInt() < 0) continue;
            p.photoCode = static_cast<unsigned int>(o.value("code").toInt());
            p.name = o.value("web_name").toString().trimmed();
            p.fullName = (o.value("first_name").toString().trimmed() + " " + o.value("second_name").toString().trimmed()).trimmed();
            if (p.fullName.isEmpty()) p.fullName = p.name;
            if (p.name.isEmpty()) continue;
            p.teamId = t.id; p.position = mapPos({}, o.value("element_type").toInt(3));
            p.setAssistsChecked(std::max(0, o.value("assists").toInt()));
            p.goals = (p.position == "GK") ? 0 : static_cast<unsigned short>(std::clamp(o.value("goals_scored").toInt(), 0, 65534));
            p.minutes = std::max(0, o.value("minutes").toInt()); p.cleanSheets = std::max(0, o.value("clean_sheets").toInt());
            p.yellowCards = std::max(0, o.value("yellow_cards").toInt()); p.redCards = std::max(0, o.value("red_cards").toInt());
            p.xG = std::max(0.0, jsonDbl(o.value("expected_goals"))); p.xA = std::max(0.0, jsonDbl(o.value("expected_assists")));
            p.ictIndex = jsonDbl(o.value("ict_index")); p.form = jsonDbl(o.value("form"));
            const double rawR = 6.15 + std::min(1.05, p.form * 0.11) + std::min(0.85, p.ictIndex * 0.0085) +
                                std::min(0.45, p.goals * 0.08 + p.assists * 0.06) + std::min(0.30, p.minutes / 3200.0) +
                                ((p.position == "GK" || p.position == "DEF") && p.cleanSheets >= 3 ? 0.18 : 0.0);
            p.setRatingChecked(std::round(std::clamp(rawR, 6.00, 9.20) * 100.0) / 100.0);
            p.setMarketValueChecked(curatedValues().value(p.name, std::round(std::max(4.0, (o.value("now_cost").toInt(45) - 38) * 1.45 + (p.rating - 6.2) * 14.0) * 10.0) / 10.0));
            if (p.isValid()) players.push_back(p);
        }
    }
    if (teams.empty() || players.empty()) { if (errorMsg) *errorMsg = QStringLiteral("Пустой JSON."); return false; }
    outTeams = std::move(teams); outPlayers = std::move(players); return true;
}

int LiveFeedFetcher::mergeEspnStandings(const QByteArray& jsonBytes, std::vector<Team>& teams) {
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    const QJsonArray ch = doc.object().value("children").toArray();
    QJsonArray entries = ch.isEmpty() ? QJsonArray{} : ch.first().toObject().value("standings").toObject().value("entries").toArray();
    if (entries.isEmpty()) entries = doc.object().value("standings").toObject().value("entries").toArray();
    const bool buildNew = teams.empty(); int updated = 0;
    for (int i = 0; i < entries.size(); ++i) {
        const QJsonObject entry = entries.at(i).toObject(), teamObj = entry.value("team").toObject();
        const QString name = teamObj.value("displayName").toString().trimmed(), sName = teamObj.value("shortDisplayName").toString().trimmed();
        const QString abbr = teamObj.value("abbreviation").toString().trimmed().toUpper();
        int rank = i + 1;
        for (const QJsonValue& sv : entry.value("stats").toArray())
            if (sv.toObject().value("name").toString() == "rank") { const int r = static_cast<int>(std::llround(jsonDbl(sv.toObject().value("value")))); if (r > 0) rank = r; break; }
        if (buildNew) {
            Team t{static_cast<unsigned int>(i + 1), 0, !name.isEmpty() ? name : sName, abbr.isEmpty() ? name.left(3) : abbr, static_cast<unsigned int>(rank)};
            const int eid = teamObj.value("id").isString() ? teamObj.value("id").toString().toInt() : teamObj.value("id").toInt();
            if (eid > 0) t.badgeCode = static_cast<unsigned int>(eid);
            t.normalize(); if (t.isValid()) { teams.push_back(t); ++updated; }
            continue;
        }
        const QString k1 = clubKey(name), k2 = clubKey(sName);
        for (Team& t : teams)
            if (clubKey(t.name) == k1 || clubKey(t.name) == k2 || (!abbr.isEmpty() && t.shortName.trimmed().toUpper() == abbr)) { t.leaguePosition = static_cast<unsigned int>(rank); ++updated; break; }
    }
    return updated;
}

int LiveFeedFetcher::mergeEspnLeaders(const QByteArray& jsonBytes, std::vector<Player>& players) {
    QSet<unsigned int> matched;
    for (const QJsonValue& bv : QJsonDocument::fromJson(jsonBytes).object().value("stats").toArray()) {
        const QJsonObject b = bv.toObject();
        const bool isG = (b.value("name").toString() == "goalsLeaders"), isA = (b.value("name").toString() == "assistsLeaders");
        if (!isG && !isA) continue;
        for (const QJsonValue& lv : b.value("leaders").toArray()) {
            const QString extName = lv.toObject().value("athlete").toObject().value("displayName").toString().trimmed();
            const int val = static_cast<int>(std::llround(jsonDbl(lv.toObject().value("value"))));
            if (extName.isEmpty() || val < 0) continue;
            for (Player& p : players) if (samePlayer(p, extName, false)) {
                matched.insert(p.id);
                if (isG && p.position != "GK" && val > static_cast<int>(p.goals)) p.setGoalsChecked(val);
                if (isA && val > static_cast<int>(p.assists)) p.setAssistsChecked(val);
                break;
            }
        }
    }
    return matched.size();
}

int LiveFeedFetcher::mergeTransfermarktSquad(const QByteArray& jsonBytes, unsigned int teamId, std::vector<Player>& players) {
    const QJsonArray arr = QJsonDocument::fromJson(jsonBytes).object().value("players").toArray();
    if (arr.isEmpty()) return 0;
    const bool hasTeam = std::any_of(players.begin(), players.end(), [teamId](const Player& p) { return p.teamId == teamId; });
    int changed = 0;
    if (hasTeam) {
        for (const QJsonValue& v : arr) {
            const QString name = v.toObject().value("name").toString().trimmed();
            const double valM = eurToM(v.toObject().value("marketValue"));
            if (name.isEmpty() || valM <= 0.0) continue;
            for (Player& p : players) if (p.teamId == teamId && samePlayer(p, name, true) && p.setMarketValueChecked(valM)) { ++changed; break; }
        }
        return changed;
    }

    unsigned int nextId = 1;
    for (const Player& p : players) nextId = std::max(nextId, p.id + 1);
    std::vector<QJsonObject> sorted;
    for (const QJsonValue& v : arr) sorted.push_back(v.toObject());
    std::sort(sorted.begin(), sorted.end(), [](const QJsonObject& a, const QJsonObject& b) { return eurToM(a.value("marketValue")) > eurToM(b.value("marketValue")); });
    for (std::size_t i = 0; i < std::min<std::size_t>(15, sorted.size()); ++i) {
        const QString full = sorted[i].value("name").toString().trimmed();
        if (full.isEmpty()) continue;
        const QStringList parts = full.split(' ', Qt::SkipEmptyParts);
        const double valM = eurToM(sorted[i].value("marketValue"));
        Player p; p.setIdChecked(nextId++); p.teamId = teamId; p.fullName = full;
        p.name = (parts.size() >= 2 && parts.last().size() >= 3) ? parts.last() : full;
        p.position = mapPos(sorted[i].value("position").toString());
        p.setMarketValueChecked(valM > 0.0 ? valM : 5.0);
        p.setRatingChecked(std::round(std::clamp(6.30 + std::log10(1.0 + p.marketValueM) * 0.95, 6.20, 8.40) * 100.0) / 100.0);
        if (p.isValid()) { players.push_back(p); ++changed; }
    }
    return changed;
}
double LiveFeedFetcher::parseTransfermarktPrice(const QByteArray& jsonBytes, const QString& playerName) {
    const QString target = normText(playerName); const QStringList tt = target.split(' ', Qt::SkipEmptyParts);
    for (const QJsonValue& v : QJsonDocument::fromJson(jsonBytes).object().value("results").toArray()) {
        const double valM = eurToM(v.toObject().value("marketValue"));
        const QString cand = normText(v.toObject().value("name").toString()); const QStringList ct = cand.split(' ', Qt::SkipEmptyParts);
        if (valM > 0.0 && (cand == target || (tt.size() >= 2 && ct.size() >= 2 && tt.first() == ct.first() && tt.last() == ct.last()))) return valM;
    }
    return -1.0;
}
void LiveFeedFetcher::fetchLiveLeagueData(const QString& customUrl) {
    if (m_isSyncing) { emit fetchError("Синхронизация уже выполняется."); return; }
    const bool isCustom = !customUrl.trimmed().isEmpty();
    QStringList urls = isCustom ? QStringList{customUrl.trimmed()} : QStringList{};
    if (!isCustom) { if (!m_endpoints.leagueFeedUrl.trimmed().isEmpty()) urls.append(m_endpoints.leagueFeedUrl.trimmed()); urls.append(m_endpoints.fallbackFeedUrls); }
    const FeedEndpoints ep = m_endpoints;
    if (urls.isEmpty() && (isCustom || ep.espnStandingsUrl.trimmed().isEmpty())) { emit fetchError("Не задан адрес фида."); return; }
    m_isSyncing = true; QPointer<LiveFeedFetcher> self(this); const auto cancel = m_cancelFlag;
    const QString tmDir = QDir(cacheDir()).filePath("transfermarkt");
    trackWorker(QThread::create([self, cancel, ep, isCustom, urls, tmDir]() {
        std::vector<Team> teams; std::vector<Player> players; QStringList errs; bool primaryOk = false;
        for (const QString& u : urls) {
            if (cancel->load(std::memory_order_relaxed)) return;
            QByteArray b; QString e;
            if (fetchBytes(u, *cancel, b, &e) && parsePremierLeagueJson(b, teams, players, &e)) { primaryOk = true; break; }
            if (!e.isEmpty()) errs.append(e);
        }
        if (primaryOk || (!isCustom && !ep.espnStandingsUrl.isEmpty())) {
            if (!isCustom && !ep.espnStandingsUrl.isEmpty()) { QByteArray b; if (fetchBytes(ep.espnStandingsUrl, *cancel, b, nullptr)) mergeEspnStandings(b, teams); }
            if (!isCustom && !ep.transfermarktUrl.isEmpty() && !ep.transfermarktComp.isEmpty() && !teams.empty()) {
                QString base = ep.transfermarktUrl; while (base.endsWith('/')) base.chop(1);
                QJsonArray clubsArr; bool madeLive = false;
                fetchJsonArrayCached(base + "/competitions/" + ep.transfermarktComp + "/clubs", QDir(tmDir).filePath(QString("clubs_%1.json").arg(ep.transfermarktComp)), "clubs", *cancel, true, madeLive, clubsArr);
                QHash<QString, QString> tmIds;
                for (const QJsonValue& v : clubsArr) tmIds.insert(clubKey(v.toObject().value("name").toString()), v.toObject().value("id").isString() ? v.toObject().value("id").toString() : QString::number(v.toObject().value("id").toInt()));
                std::sort(teams.begin(), teams.end(), [](const Team& a, const Team& b) { return (a.leaguePosition ? a.leaguePosition : 999u) < (b.leaguePosition ? b.leaguePosition : 999u); });
                const bool hadPlayers = !players.empty(); int cached = 0, live = 0;
                for (const Team& t : teams) {
                    const QString id = tmIds.value(clubKey(t.name)), sqPath = id.isEmpty() ? QString() : QDir(tmDir).filePath(QString("club_%1.json").arg(id));
                    if (sqPath.isEmpty()) continue;
                    const bool wasCached = QFile::exists(sqPath), canFetch = !wasCached && live < 2 && (!hadPlayers || cached == 0);
                    QJsonArray sqArr;
                    const QByteArray sq = fetchJsonArrayCached(base + "/clubs/" + id + "/players", sqPath, "players", *cancel, canFetch, madeLive, sqArr);
                    if (!sq.isEmpty() && mergeTransfermarktSquad(sq, t.id, players) > 0) { if (wasCached) ++cached; else ++live; }
                }
            }
            if (!isCustom && !ep.espnStatsUrl.isEmpty() && !players.empty()) { QByteArray b; if (fetchBytes(ep.espnStatsUrl, *cancel, b, nullptr)) mergeEspnLeaders(b, players); }
        }
        if (cancel->load(std::memory_order_relaxed)) return;
        const bool ok = !teams.empty() && !players.empty();
        QMetaObject::invokeMethod(self.data(), [self, ok, name = ep.leagueName, teams = std::move(teams), players = std::move(players), errMsg = errs.join(" | ")]() {
            if (!self || self->m_cancelFlag->load(std::memory_order_relaxed)) return;
            self->m_isSyncing = false;
            if (ok) emit self->leagueDataReady(name, teams, players); else emit self->fetchError(errMsg.isEmpty() ? QStringLiteral("Ошибка загрузки лиги.") : errMsg);
        }, Qt::QueuedConnection);
    }));
}

void LiveFeedFetcher::fetchTransfermarktPrice(unsigned int playerId, const QString& playerName) {
    QString base = m_endpoints.transfermarktUrl.trimmed(); while (base.endsWith('/')) base.chop(1);
    const QString clean = playerName.trimmed();
    if (base.isEmpty() || clean.isEmpty()) { emit fetchError("Не задан URL Transfermarkt или имя."); return; }
    const QString url = base + "/players/search/" + QString::fromUtf8(QUrl::toPercentEncoding(clean));
    QPointer<LiveFeedFetcher> self(this); const auto cancel = m_cancelFlag;
    trackWorker(QThread::create([self, cancel, url, playerId, clean]() {
        QByteArray b; QString err;
        const double valM = fetchBytes(url, *cancel, b, &err) ? parseTransfermarktPrice(b, clean) : -1.0;
        if (cancel->load(std::memory_order_relaxed)) return;
        QMetaObject::invokeMethod(self.data(), [self, playerId, valM, err]() {
            if (!self || self->m_cancelFlag->load(std::memory_order_relaxed)) return;
            if (valM > 0.0) emit self->transfermarktPriceReady(playerId, valM); else emit self->fetchError(err.isEmpty() ? QStringLiteral("Цена не найдена.") : err);
        }, Qt::QueuedConnection);
    }));
}
void LiveFeedFetcher::requestTeamBadge(unsigned int badgeCode) {
    if (badgeCode && !m_endpoints.badgeUrlTemplate.trimmed().isEmpty())
        downloadImage(true, badgeCode, m_endpoints.badgeUrlTemplate.trimmed().arg(badgeCode), {}, QDir(cacheDir()).filePath(QString("badges/t%1.png").arg(badgeCode)));
}
void LiveFeedFetcher::requestPortrait(unsigned int photoCode) {
    if (!photoCode || m_endpoints.portraitUrlTemplate.trimmed().isEmpty()) return;
    const QString fb = m_endpoints.portraitFallbackTemplate.trimmed().isEmpty() ? QString() : m_endpoints.portraitFallbackTemplate.trimmed().arg(photoCode);
    downloadImage(false, photoCode, m_endpoints.portraitUrlTemplate.trimmed().arg(photoCode), fb, QDir(cacheDir()).filePath(QString("portraits/p%1.png").arg(photoCode)));
}
void LiveFeedFetcher::downloadImage(bool isBadge, unsigned int code, const QString& url, const QString& fallbackUrl, const QString& destPath) {
    const QString key = QString("%1_%2").arg(isBadge ? "b" : "p").arg(code);
    if (QFile::exists(destPath)) {
        QTimer::singleShot(0, this, [this, isBadge, code, destPath]() { if (isBadge) emit badgeReady(code, destPath); else emit portraitReady(code, destPath); });
        return;
    }
    if (m_inFlightKeys.contains(key) || m_failedKeys.contains(key)) return;
    m_inFlightKeys.insert(key); QPointer<LiveFeedFetcher> self(this); const auto cancel = m_cancelFlag;
    trackWorker(QThread::create([self, cancel, isBadge, code, key, url, fallbackUrl, destPath]() {
        QByteArray b; bool ok = fetchBytes(url, *cancel, b, nullptr) && isValidImg(b);
        if (!ok && !fallbackUrl.isEmpty()) ok = fetchBytes(fallbackUrl, *cancel, b, nullptr) && isValidImg(b);
        if (ok) ok = writeCache(destPath, b);
        if (cancel->load(std::memory_order_relaxed)) return;
        QMetaObject::invokeMethod(self.data(), [self, isBadge, code, key, destPath, ok]() {
            if (!self || self->m_cancelFlag->load(std::memory_order_relaxed)) return;
            self->m_inFlightKeys.remove(key);
            if (ok) { if (isBadge) emit self->badgeReady(code, destPath); else emit self->portraitReady(code, destPath); } else self->m_failedKeys.insert(key);
        }, Qt::QueuedConnection);
    }));
}
QString LiveFeedFetcher::cacheDir() const {
    QDir d(QCoreApplication::applicationDirPath()); if (!d.exists()) d = QDir::current();
    d.mkpath("cache/badges"); d.mkpath("cache/portraits"); d.mkpath("cache/transfermarkt"); return d.filePath("cache");
}
void LiveFeedFetcher::trackWorker(QThread* worker) {
    m_activeThreads.insert(worker);
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    connect(worker, &QThread::finished, this, [this, worker]() { m_activeThreads.remove(worker); });
    worker->start();
}
