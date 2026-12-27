#include "MacroGuide.hpp"

#include <algorithm>

using namespace geode::prelude;

namespace {
    constexpr float WIDTH = 260.f;  // whole lane
    constexpr float HEIGHT = 22.f;
    constexpr float LINE_X = 30.f;  // where the "click now" line is
    constexpr float MIN_BAR = 3.f;  // so very short clicks can still be seen
    constexpr std::size_t MAX_BARS = 48;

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

MacroGuide* MacroGuide::create(Macro macro) {
    auto ret = new MacroGuide();
    if (ret->init(std::move(macro))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

MacroGuide::~MacroGuide() {
    if (s_current == this) s_current = nullptr;
}

bool MacroGuide::init(Macro macro) {
    if (!CCNode::init()) return false;

    auto mod = Mod::get();
    m_macro = std::move(macro);
    m_offset = mod->getSettingValue<int64_t>("guide-offset") / 1000.0;
    m_lookahead = mod->getSettingValue<double>("guide-lookahead");
    m_sound = mod->getSettingValue<bool>("guide-sound");
    m_volume = static_cast<float>(mod->getSettingValue<double>("guide-volume"));
    m_colors[0] = mod->getSettingValue<ccColor3B>("p1-color");
    m_colors[1] = mod->getSettingValue<ccColor3B>("p2-color");

    auto background = CCLayerColor::create({ 0, 0, 0, 120 }, WIDTH, HEIGHT);
    this->addChild(background);

    for (std::size_t i = 0; i < MAX_BARS; i++) {
        auto bar = CCLayerColor::create({ 255, 255, 255, 230 }, MIN_BAR, HEIGHT - 8.f);
        bar->setVisible(false);
        this->addChild(bar, 1);
        m_bars.push_back(bar);
    }

    m_line = CCLayerColor::create({ 255, 255, 255, 255 }, 2.f, HEIGHT + 6.f);
    m_line->setPosition({ LINE_X - 2.f, -3.f });
    this->addChild(m_line, 2);

    auto const win = CCDirector::get()->getWinSize();
    bool const top = mod->getSettingValue<std::string>("guide-position") == "Top";
    this->setContentSize({ WIDTH, HEIGHT });
    this->setAnchorPoint({ .5f, .5f });
    this->setScale(static_cast<float>(mod->getSettingValue<double>("guide-scale")));
    this->setPosition({ win.width / 2, top ? win.height - 40.f : 35.f });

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

    float const pixelsPerSecond = (WIDTH - LINE_X) / static_cast<float>(m_lookahead);
    std::size_t used = 0;
    bool hold = false;
    for (std::size_t i = m_first; i < clicks.size() && used < m_bars.size(); i++) {
        auto const& click = clicks[i];
        if (click.press > now + m_lookahead) break;
        if (click.release < now) continue;
        if (click.press <= now) hold = true;

        // A bar that's being held shrinks into the line instead of going past it.
        float const left = LINE_X + static_cast<float>(std::max(click.press - now, 0.0)) * pixelsPerSecond;
        float const right = LINE_X + static_cast<float>(click.release - now) * pixelsPerSecond;
        float const width = std::min(std::max(right - left, MIN_BAR), WIDTH - left);
        if (width <= 0.f) continue;

        auto bar = m_bars[used++];
        bar->setVisible(true);
        bar->setPosition({ left, 4.f });
        bar->changeWidth(width);
        bar->setColor(m_colors[click.player2 ? 1 : 0]);
    }
    for (; used < m_bars.size(); used++) m_bars[used]->setVisible(false);

    m_line->setColor(hold ? ccColor3B { 255, 255, 0 } : ccColor3B { 255, 255, 255 });
}
