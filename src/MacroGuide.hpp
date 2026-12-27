#pragma once

#include <Geode/Geode.hpp>
#include "Macro.hpp"

// Shows a macro's clicks sliding toward a line. Click when a bar touches the line.
// This only draws and plays a sound. It never presses anything.
class MacroGuide : public cocos2d::CCNode {
public:
    // Finds a macro for this level, or returns nullopt if there isn't one.
    static std::optional<Macro> findMacro(GJGameLevel* level);
    static MacroGuide* create(Macro macro);
    static MacroGuide* get();

    ~MacroGuide() override;

    // `levelTime` is how many seconds the current attempt has been going.
    void updateTime(double levelTime);

protected:
    bool init(Macro macro);

    Macro m_macro;
    std::vector<cocos2d::CCLayerColor*> m_bars; // reused for whichever clicks are visible
    cocos2d::CCLayerColor* m_line = nullptr;
    std::size_t m_first = 0;    // first click that isn't over yet
    std::size_t m_nextTick = 0; // next click that hasn't made a sound yet
    double m_lastTime = 0.0;
    double m_offset = 0.0;      // seconds
    double m_lookahead = 1.5;   // seconds
    bool m_sound = true;
    float m_volume = 1.f;
    cocos2d::ccColor3B m_colors[2] {};
};
