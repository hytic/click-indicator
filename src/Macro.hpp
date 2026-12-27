#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Reads .gdr2 macros. Plain C++ on purpose (nothing from GD in here).
struct MacroClick {
    double press = 0.0;     // seconds since the start of the level
    double release = 0.0;
    bool player2 = false;
};

struct Macro {
    std::string author;
    std::string levelName;
    std::uint64_t levelID = 0;
    double framerate = 240.0;
    bool platformer = false;
    std::vector<MacroClick> clicks; // jump clicks, sorted by press time

    // Returns nothing if the data isn't a valid .gdr2 macro.
    static std::optional<Macro> parse(std::vector<std::uint8_t> const& data);
};
