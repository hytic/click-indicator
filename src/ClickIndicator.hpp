#pragma once

#include <Geode/Geode.hpp>
#include <array>
#include <chrono>
#include <deque>

// The on-screen display: one box per button, plus a small stats line per player.
class ClickIndicator : public cocos2d::CCNode {
public:
    static ClickIndicator* create(bool platformer, bool twoPlayer);
    // The indicator of the level being played, or nullptr if there isn't one.
    static ClickIndicator* get();

    ~ClickIndicator() override;

    // `button` is 1 = jump, 2 = left, 3 = right (same as GD's PlayerButton).
    void onButton(bool down, int button, bool isPlayer1);
    void releaseAll();
    void onNewAttempt();

    void update(float dt) override;

protected:
    using Clock = std::chrono::steady_clock;

    struct Box {
        cocos2d::extension::CCScale9Sprite* bg = nullptr;
        cocos2d::CCLabelBMFont* label = nullptr;
    };

    struct Player {
        std::array<Box, 3> boxes;           // index = button - 1
        cocos2d::CCLabelBMFont* stats = nullptr;
        std::deque<Clock::time_point> recent; // jump clicks in the last second
        int total = 0;
        cocos2d::ccColor3B color {};
    };

    bool init(bool platformer, bool twoPlayer);
    void addBox(Player& player, int button, char const* text, cocos2d::CCRect const& rect);
    void refreshBox(int player, int button);
    void refreshStats(Player& player);

    std::array<Player, 2> m_players;
    // m_held[input side][button - 1]. Both sides are tracked separately so that,
    // in 1-player levels, letting go of one key doesn't hide another that's held.
    std::array<std::array<bool, 3>, 2> m_held {};
    bool m_twoPlayer = false;
    bool m_showCps = true;
    bool m_showTotal = true;
    bool m_resetOnAttempt = true;
    GLubyte m_opacity = 200;
};
