#pragma once
#include <array>
#include <cstdint>
#include "core/cells.hpp"

namespace le::app{

// 0xRRGGBB in CellType order (reference/src/Rendering/ColorScheme.js)
inline constexpr std::array<uint32_t,kCellTypes> kCellColours={
    0x0E1318, // empty
    0x2F7AB7, // food
    0x808080, // wall
    0xDEB14D, // mouth
    0x15DE59, // producer
    0x60D4FF, // mover
    0xF82380, // killer
    0x7230DB, // armor
    0xB6C1EA, // eye
    0xFFFFFF, // healer
    0xA65A2E, // scavenger
    0xB53DB5, // parasite
    0x8B0000, // kamikaze
    0x00A896, // transporter
    0xC6F432, // drill
    0xFFB3C7  // regrower
};
inline constexpr uint32_t kEyeSlitColour=0x0E1318;
// zone map tints above and below neutral (reference/src/Grid/ZoneMaps.js)
inline constexpr uint32_t kFertileColour=0x3CFF3C;
inline constexpr uint32_t kBarrenColour=0xFF3C28;
inline constexpr uint32_t kMutableColour=0xFF28DC;
inline constexpr uint32_t kStableColour=0x28C8FF;

}
