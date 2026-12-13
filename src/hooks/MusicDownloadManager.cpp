#include <Geode/Geode.hpp>
#include <utils/PathCompat.hpp>
#include <Geode/modify/MusicDownloadManager.hpp>
#include <utility>
#include <utils/GDPSMain.hpp>

using namespace geode::prelude;

class $modify(GDPSMDL, MusicDownloadManager) {

    std::string pathForSFXFolder(int id) {
        if (!GDPSMain::get()->isActive()) return MusicDownloadManager::pathForSFXFolder(id);
        auto server = GDPSMain::get()->m_servers[GDPSMain::get()->m_currentServer];
        return gdpscompat::pathStr(gdpscompat::saveDir() / "gdpses" / server->saveDir / "");
    }

    std::string pathForSongFolder(int id) {
        if (!GDPSMain::get()->isActive()) return MusicDownloadManager::pathForSongFolder(id);
        auto server = GDPSMain::get()->m_servers[GDPSMain::get()->m_currentServer];
        return gdpscompat::pathStr(gdpscompat::saveDir() / "gdpses" / server->saveDir / "");
    }
};
