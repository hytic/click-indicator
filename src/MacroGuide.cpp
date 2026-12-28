#include "MacroGuide.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace {
    constexpr float LANE = 52.f;        // width of a lane
    constexpr float LANE_GAP = 4.f;
    constexpr float RING_Y = 38.f;      // height of the ring's middle
    constexpr float RADIUS = 21.f;      // of a note, matches the pictures in resources/
    constexpr float TAIL = 34.f;        // width of a hold's tail
    constexpr float MARGIN = 12.f;      // distance from the screen edge
    constexpr double HOLD = 0.1;        // shorter clicks are drawn as plain taps
    constexpr std::size_t MAX_NOTES = 64;
    // osu!mania: a note is visible for 11485 ms divided by the scroll speed.
    constexpr double MANIA_TIME = 11.485;

    MacroGuide* s_current = nullptr;

    std::optional<Macro> load(asp::fs::Path const& path) {
        auto data = file::readBinary(path);
        if (data.isErr()) return std::nullopt;
        return Macro::parse(data.unwrap());
    }
}

std::optional<Macro> MacroGuide::findMacro(GJGameLevel* level) {
    if (!level) return std::nullopt;

    int const id = level->m_levelID.value();
    std::string const name = level->m_levelName;
    auto fits = [&](Macro const& macro) {
        // Copies of a level have a different ID, so the name counts too.
        return (id > 0 && macro.levelID == static_cast<std::uint64_t>(id)) || macro.levelName == name;
    };

    // Macros you added yourself win over the one that comes with the mod.
    if (auto files = file::readDirectory(Mod::get()->getConfigDir()); files.isOk()) {
        for (auto const& path : files.unwrap()) {
            auto macro = load(path); // anything that isn't a .gdr2 macro is skipped
            if (macro && fits(*macro)) return macro;
        }
    }
    auto macro = load(Mod::get()->getResourcesDir() / "bloodbath.gdr2");
    if (macro && fits(*macro)) return macro;
    return std::nullopt;
}

MacroGuide* MacroGuide::get() {
    return s_current;
}

MacroGuide* MacroGuide::create(Macro macro, bool twoPlayer) {
    auto ret = new MacroGuide();
    if (ret->init(std::move(macro), twoPlayer)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

MacroGuide::~MacroGuide() {
    if (s_current == this) s_current = nullptr;
}

bool MacroGuide::init(Macro macro, bool twoPlayer) {
    if (!CCNode::init()) return false;

    for (auto name : { "note.png"_spr, "disc.png"_spr, "ring.png"_spr }) {
        if (CCSprite::create(name)) continue;
        log::error("Couldn't load {}, so the guide is off", name);
        return false;
    }

    auto mod = Mod::get();
    m_macro = std::move(macro);
    m_offset = mod->getSettingValue<int64_t>("guide-offset") / 1000.0;
    m_lookahead = MANIA_TIME / static_cast<double>(mod->getSettingValue<int64_t>("scroll-speed"));
    m_sound = mod->getSettingValue<bool>("guide-sound");
    m_volume = static_cast<float>(mod->getSettingValue<double>("guide-volume"));
    m_colors[0] = mod->getSettingValue<ccColor3B>("p1-color");
    m_colors[1] = mod->getSettingValue<ccColor3B>("p2-color");

    auto const win = CCDirector::get()->getWinSize();
    float const scale = static_cast<float>(mod->getSettingValue<double>("guide-scale"));
    int const laneCount = twoPlayer ? 2 : 1;
    float const width = laneCount * LANE + (laneCount - 1) * LANE_GAP;
    // The lane always fills the screen from top to bottom, whatever its size is set to.
    m_height = win.height / scale - RING_Y;

    auto const darkness = static_cast<GLubyte>(mod->getSettingValue<int64_t>("lane-darkness"));
    for (int i = 0; i < laneCount; i++) {
        float const x = i * (LANE + LANE_GAP);
        auto background = CCLayerColor::create({ 0, 0, 0, darkness }, LANE, RING_Y + m_height);
        background->setPosition({ x, 0.f });
        this->addChild(background);

        CCPoint const middle { x + LANE / 2, RING_Y };
        Lane lane;
        lane.press = CCSprite::create("disc.png"_spr);
        lane.press->setPosition(middle);
        lane.press->setOpacity(130);
        lane.press->setVisible(false);
        this->addChild(lane.press, 1);
        lane.ring = CCSprite::create("ring.png"_spr);
        lane.ring->setPosition(middle);
        this->addChild(lane.ring, 4);
        m_lanes.push_back(lane);
    }

    for (std::size_t i = 0; i < MAX_NOTES; i++) {
        Note note;
        note.body = CCLayerColor::create({ 255, 255, 255, 255 }, TAIL, 1.f);
        note.end = CCSprite::create("disc.png"_spr);
        note.end->setScale(TAIL / (RADIUS * 2));
        note.head = CCSprite::create("note.png"_spr);
        note.body->setVisible(false);
        note.end->setVisible(false);
        note.head->setVisible(false);
        this->addChild(note.body, 2);
        this->addChild(note.end, 2);
        this->addChild(note.head, 3);
        m_notes.push_back(note);
    }

    auto const position = mod->getSettingValue<std::string>("lane-place");
    float const side = position == "Left" ? 0.f : position == "Center" ? .5f : 1.f;
    this->setContentSize({ width, RING_Y + m_height });
    this->setAnchorPoint({ side, 0.f });
    this->setScale(scale);
    this->setPosition({ MARGIN + (win.width - MARGIN * 2) * side, 0.f });

    this->setID("macro-guide"_spr);
    s_current = this;
    this->updateTime(0.0);
    return true;
}

void MacroGuide::updateTime(double levelTime) {
    double const now = levelTime + m_offset;
    auto const& clicks = m_macro.clicks;

    // Time went backwards: new attempt or checkpoint. Start searching again.
    if (now < m_lastTime) {
        m_first = 0;
        m_nextTick = std::lower_bound(clicks.begin(), clicks.end(), now,
            [](MacroClick const& click, double time) { return click.press < time; }
        ) - clicks.begin();
    }
    m_lastTime = now;

    while (m_first < clicks.size() && clicks[m_first].release < now) m_first++;

    bool tick = false;
    while (m_nextTick < clicks.size() && clicks[m_nextTick].press <= now) {
        // Skip old ones, so jumping ahead doesn't make a burst of noise.
        if (now - clicks[m_nextTick].press < 0.05) tick = true;
        m_nextTick++;
    }
    if (tick && m_sound) {
        FMODAudioEngine::get()->playEffect("tick.ogg"_spr, 1.f, 0.f, m_volume);
    }

    float const speed = m_height / static_cast<float>(m_lookahead);
    // Also draw notes that are only partly on screen at the top.
    double const visible = (m_height + RADIUS) / speed;
    std::size_t used = 0;
    bool hit[2] {};
    for (std::size_t i = m_first; i < clicks.size() && used < m_notes.size(); i++) {
        auto const& click = clicks[i];
        if (click.press > now + visible) break;
        if (click.release < now) continue;

        int const lane = m_lanes.size() == 2 && click.player2 ? 1 : 0;
        if (click.press <= now) hit[lane] = true;

        // A note's middle meets the ring's middle exactly at the click. A note that's
        // being held stays there while its tail runs out.
        float const x = lane * (LANE + LANE_GAP) + LANE / 2;
        float const y = RING_Y + static_cast<float>(std::max(click.press - now, 0.0)) * speed;

        auto& note = m_notes[used++];
        auto const color = m_colors[click.player2 ? 1 : 0];
        note.head->setVisible(true);
        note.head->setPosition({ x, y });
        note.head->setColor(color);

        bool const hasTail = click.release - click.press >= HOLD;
        note.body->setVisible(hasTail);
        note.end->setVisible(hasTail);
        if (hasTail) {
            float const end = RING_Y + static_cast<float>(click.release - now) * speed;
            ccColor3B const dark {
                static_cast<GLubyte>(color.r / 2),
                static_cast<GLubyte>(color.g / 2),
                static_cast<GLubyte>(color.b / 2)
            };
            note.body->setPosition({ x - TAIL / 2, y });
            note.body->changeHeight(std::max(end - y, 0.f));
            note.body->setColor(dark);
            note.end->setPosition({ x, end });
            note.end->setColor(dark);
        }
    }
    for (; used < m_notes.size(); used++) {
        m_notes[used].head->setVisible(false);
        m_notes[used].body->setVisible(false);
        m_notes[used].end->setVisible(false);
    }

    for (std::size_t i = 0; i < m_lanes.size(); i++) {
        m_lanes[i].ring->setColor(hit[i] ? ccColor3B { 255, 255, 0 } : ccColor3B { 255, 255, 255 });
    }
}

void MacroGuide::onButton(bool down, int button, bool isPlayer1) {
    if (button != 1) return; // only jump has a lane
    m_held[isPlayer1 ? 0 : 1] = down;
    this->refreshKeys();
}

void MacroGuide::releaseAll() {
    m_held[0] = m_held[1] = false;
    this->refreshKeys();
}

void MacroGuide::refreshKeys() {
    for (std::size_t i = 0; i < m_lanes.size(); i++) {
        // With one lane, either player's button lights it up.
        bool const held = m_lanes.size() == 2 ? m_held[i] : m_held[0] || m_held[1];
        m_lanes[i].press->setVisible(held);
        m_lanes[i].press->setColor(m_colors[i]);
    }
}
