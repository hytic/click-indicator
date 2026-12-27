#include "Macro.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace {
    // Reads values in order. After reading past the end, `ok` stays false.
    struct Reader {
        std::vector<std::uint8_t> const& data;
        std::size_t pos = 0;
        bool ok = true;

        std::uint8_t byte() {
            if (pos >= data.size()) {
                ok = false;
                return 0;
            }
            return data[pos++];
        }

        // Whole numbers are stored 7 bits at a time, lowest bits first.
        std::uint64_t number() {
            std::uint64_t result = 0;
            for (int shift = 0; shift < 64; shift += 7) {
                auto const b = this->byte();
                result |= static_cast<std::uint64_t>(b & 0x7F) << shift;
                if (!(b & 0x80)) return result;
            }
            ok = false;
            return 0;
        }

        void skip(std::uint64_t count) {
            if (count > data.size() - pos) {
                ok = false;
                pos = data.size();
                return;
            }
            pos += static_cast<std::size_t>(count);
        }

        std::string text() {
            auto const length = this->number();
            auto const start = pos;
            this->skip(length);
            if (!ok) return {};
            return std::string(data.begin() + start, data.begin() + pos);
        }

        double decimal() {
            std::uint64_t bits = 0;
            for (int i = 0; i < 8; i++) bits = (bits << 8) | this->byte();
            return std::bit_cast<double>(bits);
        }
    };
}

std::optional<Macro> Macro::parse(std::vector<std::uint8_t> const& data) {
    if (data.size() < 3 || data[0] != 'G' || data[1] != 'D' || data[2] != 'R') return std::nullopt;

    Reader in { data, 3 };
    Macro macro;

    if (in.number() != 2) return std::nullopt; // format version
    bool const hasExtras = !in.text().empty(); // extra data after every input
    macro.author = in.text();
    in.text();                                 // description
    in.skip(4);                                // duration
    in.number();                               // game version
    macro.framerate = in.decimal();
    in.number();                               // seed
    in.number();                               // coins
    in.number();                               // low detail mode
    macro.platformer = in.number() != 0;
    in.text();                                 // bot name
    in.number();                               // bot version
    macro.levelID = in.number();
    macro.levelName = in.text();
    in.skip(in.number());                      // bot's own data
    for (auto deaths = in.number(); in.ok && deaths > 0; deaths--) in.number();

    auto const inputCount = in.number();
    auto const player1Count = in.number();
    if (!in.ok || !std::isfinite(macro.framerate) || macro.framerate <= 0.0) return std::nullopt;

    // Player 1's inputs come first, then player 2's.
    // Each input stores how many frames passed since the one before it.
    std::uint64_t frame = 0;
    bool holding = false;
    MacroClick click;
    for (std::uint64_t i = 0; i < inputCount; i++) {
        if (i == player1Count) {
            frame = 0;
            holding = false;
        }
        auto const packed = in.number();
        if (hasExtras) in.skip(in.number());
        if (!in.ok) return std::nullopt;

        bool const down = packed & 1;
        auto const button = macro.platformer ? (packed >> 1) & 3 : 1;
        frame += macro.platformer ? packed >> 3 : packed >> 1;
        if (button != 1) continue; // left/right

        double const time = static_cast<double>(frame) / macro.framerate;
        if (down && !holding) {
            click = { time, time, i >= player1Count };
            holding = true;
        }
        else if (!down && holding) {
            click.release = time;
            macro.clicks.push_back(click);
            holding = false;
        }
    }

    std::stable_sort(macro.clicks.begin(), macro.clicks.end(), [](auto const& a, auto const& b) {
        return a.press < b.press;
    });
    return macro;
}
