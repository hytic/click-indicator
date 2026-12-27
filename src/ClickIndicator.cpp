#include "ClickIndicator.hpp"

using namespace geode::prelude;

namespace {
    constexpr float BOX = 30.f;     // size of a button box
    constexpr float GAP = 4.f;      // space between boxes
    constexpr float STATS = 12.f;   // height of the stats line
    constexpr float MARGIN = 8.f;   // distance from the screen edge

    ClickIndicator* s_current = nullptr;
}

ClickIndicator* ClickIndicator::get() {
    return s_current;
}

ClickIndicator* ClickIndicator::create(bool platformer, bool twoPlayer) {
    auto ret = new ClickIndicator();
    if (ret->init(platformer, twoPlayer)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

ClickIndicator::~ClickIndicator() {
    if (s_current == this) s_current = nullptr;
}

bool ClickIndicator::init(bool platformer, bool twoPlayer) {
    if (!CCNode::init()) return false;

    auto mod = Mod::get();
    m_twoPlayer = twoPlayer;
    m_showCps = mod->getSettingValue<bool>("show-cps");
    m_showTotal = mod->getSettingValue<bool>("show-total");
    m_resetOnAttempt = mod->getSettingValue<bool>("reset-on-attempt");
    m_opacity = static_cast<GLubyte>(mod->getSettingValue<int64_t>("opacity"));
    m_players[0].color = mod->getSettingValue<ccColor3B>("p1-color");
    m_players[1].color = mod->getSettingValue<ccColor3B>("p2-color");

    // Platformer:  [   JUMP   ]      Classic:  [ CLICK ]
    //              [ < ]  [ > ]
    float const statsHeight = (m_showCps || m_showTotal) ? STATS : 0.f;
    float const playerWidth = BOX * 2 + GAP;
    float const boxesHeight = platformer ? BOX * 2 + GAP : BOX;
    int const playerCount = twoPlayer ? 2 : 1;

    for (int i = 0; i < playerCount; i++) {
        auto& player = m_players[i];
        float const x = i * (playerWidth + GAP * 3);
        float y = statsHeight;

        if (platformer) {
            this->addBox(player, 2, "<", { x, y, BOX, BOX });
            this->addBox(player, 3, ">", { x + BOX + GAP, y, BOX, BOX });
            y += BOX + GAP;
        }
        char const* text = twoPlayer ? (i == 0 ? "P1" : "P2") : (platformer ? "JUMP" : "CLICK");
        this->addBox(player, 1, text, { x, y, playerWidth, BOX });

        if (statsHeight > 0.f) {
            player.stats = CCLabelBMFont::create("", "bigFont.fnt");
            player.stats->setPosition({ x + playerWidth / 2, statsHeight / 2 - 1.f });
            player.stats->setOpacity(m_opacity);
            this->addChild(player.stats);
            this->refreshStats(player);
        }
    }

    CCSize const size {
        playerCount * playerWidth + (playerCount - 1) * GAP * 3,
        boxesHeight + statsHeight
    };
    this->setContentSize(size);
    this->setScale(static_cast<float>(mod->getSettingValue<double>("scale")));

    // Anchoring to the chosen corner makes scaling grow away from the screen edge.
    auto const position = mod->getSettingValue<std::string>("position");
    bool const right = position == "Bottom Right" || position == "Top Right";
    bool const top = position == "Top Left" || position == "Top Right";
    auto const win = CCDirector::get()->getWinSize();
    this->setAnchorPoint({ right ? 1.f : 0.f, top ? 1.f : 0.f });
    this->setPosition({
        right ? win.width - MARGIN : MARGIN,
        top ? win.height - MARGIN : MARGIN
    });

    this->setID("click-indicator"_spr);
    this->scheduleUpdate();
    s_current = this;
    return true;
}

void ClickIndicator::addBox(Player& player, int button, char const* text, CCRect const& rect) {
    auto& box = player.boxes[button - 1];
    CCPoint const center { rect.getMidX(), rect.getMidY() };

    // The texture's corners are big, so draw it at double size and shrink it by half.
    box.bg = CCScale9Sprite::create("square02b_001.png");
    box.bg->setContentSize({ rect.size.width * 2, rect.size.height * 2 });
    box.bg->setScale(.5f);
    box.bg->setPosition(center);
    this->addChild(box.bg);

    box.label = CCLabelBMFont::create(text, "bigFont.fnt");
    box.label->limitLabelWidth(rect.size.width - 10.f, .5f, .1f);
    box.label->setPosition(center);
    this->addChild(box.label, 1);

    box.bg->setColor({ 0, 0, 0 });
    box.bg->setOpacity(m_opacity / 2);
    box.label->setOpacity(m_opacity);
}

void ClickIndicator::onButton(bool down, int button, bool isPlayer1) {
    if (button < 1 || button > 3) return;

    int const side = isPlayer1 ? 0 : 1;
    // In 1-player levels every key controls the same player.
    int const index = m_twoPlayer ? side : 0;

    bool& held = m_held[side][button - 1];
    if (held == down) return; // key repeat, or a release we already handled
    held = down;

    if (down && button == 1) {
        auto& player = m_players[index];
        player.total++;
        player.recent.push_back(Clock::now());
        this->refreshStats(player);
    }
    this->refreshBox(index, button);
}

void ClickIndicator::refreshBox(int index, int button) {
    auto& player = m_players[index];
    auto& box = player.boxes[button - 1];
    if (!box.bg) return; // e.g. left/right in a classic level

    bool const held = m_twoPlayer
        ? m_held[index][button - 1]
        : m_held[0][button - 1] || m_held[1][button - 1];

    box.bg->setColor(held ? player.color : ccColor3B { 0, 0, 0 });
    box.bg->setOpacity(held ? m_opacity : m_opacity / 2);
    box.bg->setScale(held ? .46f : .5f); // small "pressed in" effect
}

void ClickIndicator::refreshStats(Player& player) {
    if (!player.stats) return;

    std::string text;
    if (m_showCps) text = fmt::format("{} CPS", player.recent.size());
    if (m_showTotal) {
        if (!text.empty()) text += "  ";
        text += fmt::format("x{}", player.total);
    }
    player.stats->setString(text.c_str());
    player.stats->limitLabelWidth(BOX * 2 + GAP, .3f, .1f);
}

void ClickIndicator::releaseAll() {
    m_held = {};
    for (int player = 0; player < 2; player++) {
        for (int button = 1; button <= 3; button++) {
            this->refreshBox(player, button);
        }
    }
}

void ClickIndicator::onNewAttempt() {
    this->releaseAll();
    if (!m_resetOnAttempt) return;
    for (auto& player : m_players) {
        player.total = 0;
        player.recent.clear();
        this->refreshStats(player);
    }
}

void ClickIndicator::update(float) {
    // Forget clicks older than one second, so CPS falls back to 0 on its own.
    auto const cutoff = Clock::now() - std::chrono::seconds(1);
    for (auto& player : m_players) {
        bool changed = false;
        while (!player.recent.empty() && player.recent.front() <= cutoff) {
            player.recent.pop_front();
            changed = true;
        }
        if (changed) this->refreshStats(player);
    }
}
