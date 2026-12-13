#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include "../utils/GDPSMain.hpp"
#include "../ui/ServerListLayer.hpp"
#include "ui/ColorLabel.hpp"

using namespace geode::prelude;

class $modify(GDPSML, MenuLayer) {
	bool init() {
		// By the time the menu is created all mods are loaded, so make sure
		// the saved GDPS server is actually registered with Server API here.
		// Registration at startup can fail to stick, which left the game on
		// the built-in servers even though a GDPS was selected.
		GDPSMain::get()->ensureServerRegistered();
		if (!MenuLayer::init()) return false;
		if (auto menu = this->getChildByID("bottom-menu")) {
			auto spr = CircleButtonSprite::createWithSpriteFrameName(
                		"switchServer.png"_spr,
                                1,
                		CircleBaseColor::Green,
				CircleBaseSize::MediumAlt
			);
			if (!spr) return true;
			auto btn = CCMenuItemSpriteExtra::create(
				spr,
				this,
				menu_selector(GDPSML::onGDPS)
			);
			if (!btn) {
                spr->removeFromParent();
                return true;
            }
			btn->setID("gdps-switcher"_spr);
			menu->addChild(btn);
			menu->updateLayout();
		}
		return true;
	}

	void onGDPS(CCObject* sender) {
		auto transition = CCTransitionFade::create(0.5f, ServerListLayer::scene());
		CCDirector::get()->pushScene(transition);
	}
};
