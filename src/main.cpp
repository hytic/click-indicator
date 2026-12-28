#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include "ClickIndicator.hpp"
#include "MacroGuide.hpp"

using namespace geode::prelude;

class $modify(PlayLayer) {
    // Runs once the level has finished loading.
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        if (!m_uiLayer) return;

        bool const twoPlayer = m_levelSettings && m_levelSettings->m_twoPlayerMode;
        if (Mod::get()->getSettingValue<bool>("guide-enabled")) {
            if (auto macro = MacroGuide::findMacro(m_level)) {
                if (auto guide = MacroGuide::create(std::move(*macro), twoPlayer)) {
                    m_uiLayer->addChild(guide, 100);
                }
            }
        }

        if (!Mod::get()->getSettingValue<bool>("enabled")) return;

        if (auto indicator = ClickIndicator::create(m_isPlatformer, twoPlayer)) {
            m_uiLayer->addChild(indicator, 100);
        }
    }

    // Runs every frame after the level has moved.
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (auto guide = MacroGuide::get()) guide->updateTime(m_gameState.m_levelTime);
    }

    void resetLevel() {
        // Before the original, so a press the game carries into the new attempt still shows.
        if (auto indicator = ClickIndicator::get()) indicator->onNewAttempt();
        if (auto guide = MacroGuide::get()) guide->releaseAll();
        PlayLayer::resetLevel();
    }

    void pauseGame(bool unfocused) {
        PlayLayer::pauseGame(unfocused);
        // Releases made while paused never reach the level, so clear them here.
        if (auto indicator = ClickIndicator::get()) indicator->releaseAll();
        if (auto guide = MacroGuide::get()) guide->releaseAll();
    }
};

class $modify(GJBaseGameLayer) {
    // Every input goes through here: mouse, keyboard, touch and controller.
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        // Skip the editor's playtest mode, which uses this function too.
        if (static_cast<GJBaseGameLayer*>(PlayLayer::get()) != this) return;
        if (auto guide = MacroGuide::get()) guide->onButton(down, button, isPlayer1);
        if (auto indicator = ClickIndicator::get()) {
            indicator->onButton(down, button, isPlayer1);
        }
    }
};
