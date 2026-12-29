#pragma once

// Figures (design 0043): a character's frames and the animations over them.

#include <mote/ids.h>
#include <mote/materials.h>

#include <cstdint>
#include <string>
#include <vector>

namespace mote {

/// One frame of a figure: its cells, row by row, `FigureDef::width` by `FigureDef::height`, 0
/// for air. Each is a solid material.
struct FigureFrame
{
    std::string name = { };
    std::vector<MaterialId> cells = { };

    bool operator==(const FigureFrame &) const = default;
};

/// A frame of an animation, by name, with its own length and the event it sends.
struct FigureStep
{
    std::string frame = { };
    int ticks = 0; ///< Its length in ticks; 0 for the animation's.
    /// Sent to the scripts as the frame is shown (on_animation); empty for none.
    std::string event = { };

    bool operator==(const FigureStep &) const = default;
};

/// How an animation goes on past its last frame (D4).
enum class Playback : std::uint8_t {
    loop, ///< From its first frame again.
    ping_pong, ///< Back to its first, and forward again.
    once ///< It ends, with an event, and the engine's choice comes back (D5).
};

/// A named animation over a figure's frames (D4).
struct FigureAnimation
{
    std::string name = { };
    std::vector<FigureStep> frames = { };
    int ticks = 6; ///< A frame's length, unless the frame gives its own.
    /// Cells walked between one frame and the next; above 0, the animation is timed by
    /// distance over the ground and not by ticks (a walk).
    float stride = 0;
    Playback play = Playback::loop;

    bool operator==(const FigureAnimation &) const = default;
};

/// A character's figure (design 0043): frames of one size, drawn facing right, and
/// animations over them. The engine plays `stand`, `walk`, `jump`, `fall` and `swim` by
/// the character's state (D5); `stand` is required, and the others are optional.
struct FigureDef
{
    int width = 0;
    int height = 0;
    std::vector<FigureFrame> frames = { };
    std::vector<FigureAnimation> animations = { };

    bool operator==(const FigureDef &) const = default;
};

/// What a character's animation did in the last tick (D8).
struct AnimationEvent
{
    enum class Type : std::uint8_t {
        event, ///< A frame with an event was shown.
        end ///< A `once` animation ended.
    };
    Type type = Type::event;
    BodyId body = BodyId::none;
    std::string animation = { };
    std::string event = { }; ///< The frame's event; empty for an end.
};

} // namespace mote
