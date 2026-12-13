#include "GDPSMain.hpp"
#include "PathCompat.hpp"
#include "Types.hpp"

#include <Geode/Geode.hpp>
#include "ServerInfoManager.hpp"
#include "../hooks/GManager.hpp"
#include <regex>

using namespace geode::prelude;

GDPSMain* GDPSMain::m_instance = nullptr;

bool GDPSMain::isActive() const {
    if (!m_issues.empty())
        return false;
    if (isBase())
        return false;
    return true;
}

void GDPSMain::registerIssue(const std::string& issue) {
    m_issues.push_back(issue);
}

std::vector<std::string> GDPSMain::getIssues() {
    return m_issues;
}

void GDPSMain::save() const {
    // Due to Geode wanting to save Server objects themselves and us wanting to store
    // shared pointers, we have to copy into a new map because I can't be fucked to figure
    // out a way that avoids copying right now. TODO: Make ts better later
    std::map<int, GDPSTypes::Server> servers;
    for (const auto& [id, server] : m_servers) {
        if (id == ServerID::RobTop || id == ServerID::None)
            continue;
        servers[id] = *server.get();
    };

    Mod::get()->setSavedValue<std::map<int, GDPSTypes::Server>>("servers", servers);
    // Always persist the current server together with the server list, and
    // flush to disk immediately. setSavedValue alone only marks the data
    // dirty in memory; on Android the game is usually killed to restart,
    // which can happen before Geode flushes saved.json, losing the saved
    // "current" selection and falling back to the built-in servers.
    Mod::get()->setSavedValue<int>("current", m_currentServer);
    if (auto res = Mod::get()->saveData(); !res) {
        log::error("Failed to save GDPS Switcher data: {}", res.unwrapErr());
    }
}

[[nodiscard]] geode::Result<> GDPSMain::setServerSaveDir(std::shared_ptr<GDPSTypes::Server> server, std::string_view saveDir) {
    if (saveDir.empty()) {
        return geode::Err("Cannot make save directory empty.");
    }

    if (server->saveDir == saveDir) {
        log::warn("Attempted to set server save directory to itself.");
        return geode::Ok();
    }

    auto newSaveDirPath = gdpscompat::modSaveDir() / "gdpses" / saveDir;
    auto oldSaveDirPath = gdpscompat::modSaveDir() / "gdpses" / server->saveDir;

    std::error_code err;
    bool newDirExists = std::filesystem::exists(newSaveDirPath, err);
    if (newDirExists) {
        return geode::Err("Save directory {} already exists!", newSaveDirPath);
    }
    if (err) {
        return geode::Err("Error checking exitence of save directory {}: {}", newSaveDirPath, err.message());
    }

    auto gdpsesDir = gdpscompat::modSaveDir() / "gdpses";
    auto canonicalNewSaveDirPath = std::filesystem::canonical(newSaveDirPath, err);
    if (err) {
        return geode::Err("Error getting canonical path for save directory {}: {}", newSaveDirPath, err.message());
    }

    if (!gdpscompat::pathStr(canonicalNewSaveDirPath).starts_with(gdpscompat::pathStr(gdpsesDir))
        || std::filesystem::equivalent(newSaveDirPath, gdpsesDir)
    ) {
        return geode::Err("Save directory already exists and cannot be overwritten.");
    }

    std::filesystem::rename(gdpscompat::saveDir() / "gdpses" / server->saveDir, saveDir);
    server->saveDir = saveDir;

    return geode::Ok();
}

// I have a nagging feeling in my head making this return a shared_ptr could
// cause a memory leak, this may need to be changed later.
geode::Result<std::shared_ptr<GDPSTypes::Server>> GDPSMain::getCurrentServer() {
    // If this ever happens I will kill myself.
    if (!m_servers.contains(m_currentServer)) {
        return geode::Err("Current server not found");
    }
    return geode::Ok(m_servers[m_currentServer]);
}

geode::Result<std::shared_ptr<GDPSTypes::Server>> GDPSMain::getServer(int id) {
    if (!m_servers.contains(id)) {
        return geode::Err("Server at {} not found");
    }
    return geode::Ok(m_servers[id]);
}

geode::Result<> GDPSMain::setServerInfo(int id, std::string_view name, std::string_view url, std::string_view saveDir) {
    auto it = m_servers.find(id);
    if (it == m_servers.end()) {
        return geode::Err("Server not found.");
    }

    bool shouldRestore = m_shouldSaveGameData;
    m_shouldSaveGameData = false;
    auto& server = it->second;

    auto res = setServerSaveDir(server, saveDir); // This function handles empty strings for us.
    if (!res) {
        return geode::Err(res.unwrapErr());
    }

    if (!name.empty()) {
        server->name = name;
    }

    if (!url.empty()) {
        server->url = url;
    }

    if (m_currentServer == id) {
        ServerAPIEvents::updateServer(m_serverApiId, server->url);
        GSGManager::updateFileNames();
    }

    server->infoLoaded = false; // To force the fetch to work after we change the URL.
    ServerInfoManager::get()->fetch(server);
    m_shouldSaveGameData = shouldRestore;
    this->save();
    return geode::Ok();
}

geode::Result<> GDPSMain::registerServer(std::shared_ptr<GDPSTypes::Server> server) {
    if (m_servers.contains(server->id)) {
        return geode::Err("Server registery already contains this ID.\nContact developers for help.");
    }

    if (server->saveDir.empty()) {
        server->saveDir = fmt::format("{}", server->id);
    }

    m_servers[server->id] = server;
    ServerInfoManager::get()->fetch(server);
    return geode::Ok();
}

geode::Result<> GDPSMain::modifyRegisteredServer(const GDPSTypes::Server& server) {
    if (!m_servers.contains(server.id)) {
        return geode::Err("Server with this ID does not exist.\nContact developers for help.");
    }
    
    auto newSaveDir = server.saveDir;
    if (server.saveDir.empty()) {
        newSaveDir = fmt::format("{}", server.id);
    }

    if (newSaveDir != m_servers[server.id]->saveDir) {
        auto path = gdpscompat::saveDir() / "gdpses" / newSaveDir;
        std::error_code errCode;
        bool exists = std::filesystem::exists(path, errCode);

        if (exists) {
            return geode::Err(fmt::format("Save directory \"{}\" already exists!", path));
        }
        if (errCode) {
	        return geode::Err("Error checking validity of save directory: {}", errCode.message());
        }

	    log::info("{}", gdpscompat::saveDir() / "gdpses" / m_servers[server.id]->saveDir);

        std::filesystem::rename(gdpscompat::saveDir() / "gdpses" / m_servers[server.id]->saveDir, path, errCode);
	    if (errCode) {
	        return geode::Err("Error moving save directory: {}", errCode.message());
        }
    }

    bool infoLoaded = (server.url == m_servers[server.id]->url);

    m_servers[server.id]->name = server.name;
    m_servers[server.id]->url = server.url;
    m_servers[server.id]->saveDir = newSaveDir;
    m_servers[server.id]->infoLoaded = infoLoaded;

    if (m_currentServer == server.id) {
        ServerAPIEvents::updateServer(m_serverApiId, server.url);
        GSGManager::updateFileNames();
    }

    ServerInfoManager::get()->fetch(m_servers[server.id]);
    return geode::Ok();
}

geode::Result<> GDPSMain::deleteServer(std::shared_ptr<GDPSTypes::Server> server) {
    // This should only be hit if some GDPSUtils bs happens.
    if (server->id == m_currentServer) {
        return geode::Err("Attempting to delete server currently in use.");
    }

    bool shouldRestore = m_shouldSaveGameData;
    m_shouldSaveGameData = false;

    std::filesystem::path serverPath = gdpscompat::saveDir() / "gdpses" / server->saveDir;
    std::filesystem::path gdpsesDir = gdpscompat::saveDir() / "gdpses";
    std::error_code err;

    if (!std::filesystem::exists(serverPath, err) && err) {
        return geode::Err("Failed to check existence of path: {}\n\nnerd shit: std::error_code message: {}", serverPath, err.message());
    }

    err.clear();
    std::filesystem::path canonicalServerPath;
    canonicalServerPath.clear();
    canonicalServerPath = std::filesystem::canonical(serverPath, err);
    if (err) {
        return geode::Err("Failed to get canonical path for {}: {}", serverPath, err.message());
    }

    if (
        !gdpscompat::pathStr(canonicalServerPath).starts_with(gdpscompat::pathStr(gdpsesDir))
        || serverPath == gdpsesDir
    ) {
        return geode::Err(
            "Attempted to delete a path outside or equal to the gdpses directory: {}\n\n"
            "To prevent unintentional extra data loss, your save was not deleted - "
            "only saves within {} will be deleted. If you want to delete this data, do it manually.",
            serverPath, gdpsesDir
        );
    }

    log::debug("Deleting {}", serverPath);
    std::filesystem::remove_all(serverPath, err);
    if (err) {
        return geode::Err("Failed to delete save data for {}: {}", server->name, err.message());
    }

    m_servers.erase(server->id);
    m_shouldSaveGameData = shouldRestore;
    this->save();

    return geode::Ok();
}

geode::Result<> GDPSMain::deleteServer(int id) {
    auto it = m_servers.find(id);
    if (it == m_servers.end()) {
        return geode::Err("Server does not exist!");
    }
    return deleteServer(it->second);
}

geode::Result<> GDPSMain::switchServer(int id) {
    if (!serverExists(id)) {
        return geode::Err("Server does not exist!");
    }

    m_currentServer = id;
    // Persist right away (and flush to disk, see save()): without this the
    // in-memory switch is lost when the game restarts to apply it.
    Mod::get()->setSavedValue<int>("current", id);
    if (auto res = Mod::get()->saveData(); !res) {
        log::error("Failed to save current server {}: {}", id, res.unwrapErr());
    }
    log::info("GDPS Switcher: current server set to {} (saved)", id);
    return geode::Ok();
}

GDPSTypes::ServerInvalidity GDPSMain::isValidServer(const GDPSTypes::Server& server) const {
    using namespace GDPSTypes;
    ServerInvalidity validity = ServerInvalidity::Valid;
    // Regex is scary!
    static std::basic_regex urlRegex = std::regex("(http|https):\\/\\/([\\w_-]+(?:(?:\\.[\\w_-]+)+))([\\w.,@?^=%&:\\/~+#-]*[\\w@?^=%&\\/~+#-])");

    if (server.name.empty())
        validity |= ServerInvalidity::NameEmpty;
    if (server.url.empty())
        validity |= ServerInvalidity::UrlEmpty;
    else if (!std::regex_match(server.url, urlRegex))
        validity |= ServerInvalidity::UrlInvalid;

    return validity;
}

bool GDPSMain::serverExists(int id) const {
    return m_servers.find(id) != m_servers.end();
}

void GDPSMain::init() {
    for (const auto& [id, server] : 
        Mod::get()->getSavedValue<std::map<int, GDPSTypes::Server>>("servers")
    ) {
        m_servers[id] = std::make_shared<GDPSTypes::Server>(server);
    }
    m_currentServer =
        Mod::get()->getSavedValue<int>("current", -2);

    // Fall back to the well-known built-in base URL if Server API has no
    // answer yet (empty string), so the built-in entry is never blank.
    auto baseUrl = ServerAPIEvents::getBaseUrl();
    if (baseUrl.empty()) {
        log::warn("GDPS Switcher: ServerAPIEvents::getBaseUrl() returned empty, using built-in fallback URL");
        baseUrl = "https://www.boomlings.com/database/";
    }
    auto base = GDPSTypes::Server{-2, "Built-in Servers", baseUrl, ".."};
    base.iconIsSprite = true;
    base.icon = "gdlogo.png"_spr;
    base.motd = "Vanilla Geometry Dash servers.";
    // ReSharper disable once CppDFAArrayIndexOutOfBounds
    m_servers[-2] = std::make_shared<GDPSTypes::Server>(base);

    // If the saved current server no longer exists (or its saved list failed
    // to load), fall back to built-in instead of indexing the map with [] and
    // registering an empty default server.
    if (m_currentServer != ServerID::RobTop && !m_servers.contains(m_currentServer)) {
        log::error("GDPS Switcher: saved current server {} not found ({} servers loaded), falling back to built-in servers",
            m_currentServer, m_servers.size());
        m_currentServer = ServerID::RobTop;
        Mod::get()->setSavedValue<int>("current", m_currentServer);
        if (auto res = Mod::get()->saveData(); !res) {
            log::error("Failed to save fallback current server: {}", res.unwrapErr());
        }
    }

    log::info("GDPS Switcher: loaded {} server(s), current={} active={} issues={}",
        m_servers.size(), m_currentServer, isActive(), m_issues.size());
    if (m_currentServer >= 0 && m_servers.contains(m_currentServer)) {
        log::info("Loading into GDPS: {}", m_servers[m_currentServer]->url);
    }
    ensureServerRegistered();

    m_ServerAPIUpdateListener = ServerUpdatingEvent().listen([this](const Mod* updater, const std::string& url) -> geode::ListenerResult {
        if (url != m_servers[m_currentServer]->url) {
            m_shouldSaveGameData = false;
        } else {
            m_shouldSaveGameData = true;
        }
        return geode::ListenerResult::Propagate;
    });
}

void GDPSMain::ensureServerRegistered() {
    if (!isActive() || isBase() || m_currentServer < 0) {
        return;
    }
    auto it = m_servers.find(m_currentServer);
    if (it == m_servers.end() || !it->second || it->second->url.empty()) {
        log::error("GDPS Switcher: cannot register current server {}, not found or empty URL", m_currentServer);
        return;
    }

    const std::string& url = it->second->url;
    auto normalized = url;
    if (!normalized.ends_with("/")) normalized += "/";

    // If Server API already has this server as current, there is nothing to do.
    auto current = ServerAPIEvents::getCurrentServer();
    if (current.url == normalized) {
        m_serverApiId = current.id;
        m_serverApiRegistered = true;
        log::info("GDPS Switcher: Server API already on current server (id={}, url={})", current.id, current.url);
        return;
    }

    if (m_serverApiRegistered) {
        auto registered = ServerAPIEvents::getRegisteredServers();
        if (registered.contains(m_serverApiId)) {
            log::info("GDPS Switcher: updating Server API server id={} to {}", m_serverApiId, url);
            ServerAPIEvents::updateServer(m_serverApiId, url);
        } else {
            log::warn("GDPS Switcher: Server API registration {} no longer exists, re-registering", m_serverApiId);
            m_serverApiRegistered = false;
        }
    }

    if (!m_serverApiRegistered) {
        auto server = ServerAPIEvents::registerServer(url, -40);
        if (server.url.empty() && url.empty()) {
            log::error("GDPS Switcher: registering server with Server API returned no server");
            return;
        }
        m_serverApiId = server.id;
        m_serverApiRegistered = true;
        log::info("GDPS Switcher: registered server with Server API (id={}, url={})", server.id, server.url.empty() ? url : server.url);
    }

    // Verify what Server API actually ended up with.
    auto after = ServerAPIEvents::getCurrentServer();
    if (after.url == normalized) {
        log::info("GDPS Switcher: Server API current server confirmed (id={}, url={}, priority={})", after.id, after.url, after.priority);
    } else {
        log::error("GDPS Switcher: Server API current server is '{}' (id={}), expected '{}' - built-in servers will be used!",
            after.url, after.id, normalized);
        m_serverApiRegistered = false;
    }
}

GDPSMain* GDPSMain::get() {
    if (!m_instance) {
        m_instance = new GDPSMain;
        m_instance->init();
    }
    return m_instance;
}

bool GDPSMain::shouldSaveGameData() const {
    return m_shouldSaveGameData;
}

int GDPSMain::currentServer() const {
    return m_currentServer;
}

bool GDPSMain::isBase() const {
    return
        m_currentServer == -2;
}

bool GDPSMain::isBase(std::string url) {
    return 
        url == ServerAPIEvents::getBaseUrl()
    ||  fmt::format("{}/", url) == ServerAPIEvents::getBaseUrl();
}
