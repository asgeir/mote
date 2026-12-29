#pragma once

// The effects editor (design 0041): a window of the engine's that edits the world's
// effects, plays them at a spot picked in the world, and saves them as Lua files.

#include <mote/effects.h>

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

union SDL_Event;

namespace mote {

class Scripts;
class World;
struct PointToCell;

class EffectsEditor
{
public:
    /// Whether the window is open; the "Mote" panel's "Effects..." button opens it.
    bool open = false;

    /// Takes the clicks and drags that pick where an effect plays (D6), before the game
    /// sees them. True if it took the event.
    bool take(const SDL_Event &event, const PointToCell &mapping);

    /// The window, and the spot and direction picked, drawn over the world.
    void draw(World &world, Scripts &scripts, const PointToCell &mapping);

private:
    struct History
    {
        std::vector<EffectDef> undo;
        std::vector<EffectDef> redo;
    };

    void toolbar(World &world, Scripts &scripts);
    void effects_list(World &world);
    void outline(World &world, EffectDef &def, bool &changed);
    void outline_parts(World &world, std::vector<EffectPart> &parts, std::vector<int> &path,
                       bool &changed);
    void part_buttons(World &world, EffectDef &def, bool &changed);
    void fields(const World &world, EffectDef &def, bool &changed);
    void apply(World &world, const EffectDef &before, const EffectDef &def, bool step);
    void commit(const World &world);
    void undo(World &world, bool back);
    void save(Scripts &scripts, bool replace);
    void revert(World &world, Scripts &scripts);
    void play(World &world);
    void new_effect(World &world);
    void overlay(const PointToCell &mapping) const;

    std::string m_selected;
    /// The selected part: its index among the effect's parts, then in a trail, and on.
    std::vector<int> m_part;
    std::map<std::string, History> m_history;
    /// The definition before the edit in progress, until no field has the mouse or keys.
    std::optional<EffectDef> m_before;
    std::set<std::string> m_unsaved;
    std::string m_error;
    std::string m_status;
    std::string m_new_name;

    bool m_picking = false;
    bool m_dragging = false;
    bool m_has_spot = false;
    float m_x = 0;
    float m_y = 0;
    float m_vx = 0; ///< Cells a second.
    float m_vy = 0;
    bool m_again = false;
    int m_every = 120;
    std::uint64_t m_last_play = 0;
};

} // namespace mote
