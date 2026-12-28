#pragma once

#include <Geode/Geode.hpp>
#include "Macro.hpp"

// Shows a macro's clicks as falling notes, like osu!mania with downscroll.
// Click when a note lines up with the ring at the bottom.
// This only draws and plays a sound. It never presses anything.
class MacroGuide : public cocos2d::CCNode {
public:
    // Finds a macro for this level, or returns nullopt if there isn't one.
    static std::optional<Macro> findMacro(GJGameLevel* level);
    static MacroGuide* create(Macro macro, bool twoPlayer);
    static MacroGuide* get();

    ~MacroGuide() override;

    // `levelTime` is how many seconds the current attempt has been going.
    void updateTime(double levelTime);
    // Fills in the ring at the bottom of the lane while you hold a button.
    void onButton(bool down, int button, bool isPlayer1);
    void releaseAll();

protected:
    bool init(Macro macro, bool twoPlayer);

    Macro m_macro;
    struct Note {
        cocos2d::CCSprite* head = nullptr;
        cocos2d::CCLayerColor* body = nullptr; // the tail of a hold
        cocos2d::CCSprite* end = nullptr;      // the tail's round end
    };
    struct Lane {
        cocos2d::CCSprite* ring = nullptr;
        cocos2d::CCSprite* press = nullptr; // shown inside the ring while you hold
    };

    void refreshKeys();

    std::vector<Note> m_notes; // reused for whichever clicks are visible
    std::vector<Lane> m_lanes; // two lanes in 2-player levels, otherwise one
    bool m_held[2] {};
    float m_height = 0.f;      // from the ring up to the top of the screen
    std::size_t m_first = 0;    // first click that isn't over yet
    std::size_t m_nextTick = 0; // next click that hasn't made a sound yet
    double m_lastTime = 0.0;
    double m_offset = 0.0;      // seconds
    double m_lookahead = 0.36;  // seconds a note takes to fall
    bool m_sound = true;
    float m_volume = 1.f;
    cocos2d::ccColor3B m_colors[2] {};
};
