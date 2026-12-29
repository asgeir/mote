// The effects editor (design 0041).

#include "loop/effects_editor.h"

#include "loop/point_to_cell.h"
#include "scripting/scripts.h"

#include <mote/world.h>

#include <SDL3/SDL_events.h>
#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace mote {
namespace {

/// A drag of one cell in the world is this many cells a second (D6).
constexpr float speed_per_cell = 4;
/// The most snapshots kept for each effect (D7).
constexpr std::size_t most_undo = 100;

/// Whether a name is letters, digits and _, as an effect's file's is (D8).
bool good_name(std::string_view name)
{
    return !name.empty() && std::ranges::all_of(name, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
    });
}

std::string number(float v)
{
    std::array<char, 32> text{ };
    (void)std::snprintf(text.data(), text.size(), "%g", static_cast<double>(v));
    return text.data();
}

// ---- What the outline says of a part ----

std::string summary(const World & /*world*/, const ExplodePart &p)
{
    const bool carve = p.push == 0 && p.throw_fraction == 0 && p.leave == 0;
    return std::string(carve ? "carve" : "explode") + " r" + number(p.radius) + ", strength "
            + number(p.strength);
}
std::string summary(const World &world, const SpawnPart &p)
{
    return "spawn " + world.materials()[p.material].name + " r" + std::to_string(p.radius);
}
std::string summary(const World &world, const EmitPart &p)
{
    return "emit " + std::to_string(p.n) + " " + world.materials().particles().at(p.particle).name;
}
std::string summary(const World & /*world*/, const LightPart &p)
{
    return "light r" + number(p.radius) + ", " + std::to_string(p.ticks) + " ticks";
}
std::string summary(const World & /*world*/, const PushPart &p)
{
    return "push r" + number(p.radius) + ", " + number(p.speed);
}
std::string summary(const World & /*world*/, const ProjectilePart &p)
{
    return "projectile " + (p.speed > 0 ? number(p.speed) : std::string("at its speed")) + ", "
            + std::to_string(p.lifetime) + " ticks";
}
std::string summary(const World & /*world*/, const PlayPart &p)
{
    return "effect " + p.name + (p.count > 1 ? " x" + std::to_string(p.count) : "");
}
std::string summary(const World & /*world*/, const SignalPart &p)
{
    return "signal " + p.name;
}

std::string summary(const World &world, const EffectPart &part, bool trail)
{
    std::string text = std::visit([&](const auto &a) { return summary(world, a); }, part.action);
    if (!trail && part.at > 0)
        text += ", at " + std::to_string(part.at);
    if (part.every > 0)
        text += ", every " + std::to_string(part.every);
    if (!trail && part.times != 1)
        text += part.times == 0 ? ", until stopped" : ", " + std::to_string(part.times) + " times";
    if (part.chance < 1)
        text += ", chance " + number(part.chance);
    return text;
}

// ---- Fields ----

bool real(const char *label, float &v, float speed, float least, float most)
{
    return ImGui::DragFloat(label, &v, speed, least, most, "%.3g", ImGuiSliderFlags_AlwaysClamp);
}

bool whole(const char *label, int &v, float speed, int least, int most)
{
    return ImGui::DragInt(label, &v, speed, least, most, "%d", ImGuiSliderFlags_AlwaysClamp);
}

bool colour(const char *label, Colour &c)
{
    std::array<float, 3> rgb = { c.r, c.g, c.b };
    // NOLINTNEXTLINE(bugprone-signed-bitwise): ImGui's flags are a signed int
    if (!ImGui::ColorEdit3(label, rgb.data(), ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR))
        return false;
    c = { std::max(0.0f, rgb[0]), std::max(0.0f, rgb[1]), std::max(0.0f, rgb[2]) };
    return true;
}

/// A material, by name; air stands for none where `none` names it.
bool material(const World &world, const char *label, MaterialId &m, const char *none = nullptr)
{
    const auto &all = world.materials().all();
    const std::string shown = m == 0 && none != nullptr ? none : all.at(m).name;
    bool changed = false;
    if (ImGui::BeginCombo(label, shown.c_str())) {
        for (std::size_t i = 0; i < all.size(); ++i) {
            const std::string name = i == 0 && none != nullptr ? none : all[i].name;
            if (ImGui::Selectable(name.c_str(), i == m)) {
                m = static_cast<MaterialId>(i);
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

/// A list of materials: each with a button that takes it out, and a combo that adds one.
bool materials(const World &world, const char *label, std::vector<MaterialId> &list)
{
    bool changed = false;
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    for (std::size_t i = 0; i < list.size(); ++i) {
        ImGui::SameLine();
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::SmallButton((world.materials()[list[i]].name + " x").c_str())) {
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
            changed = true;
        }
        ImGui::PopID();
        if (changed)
            break;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6);
    if (ImGui::BeginCombo("##add", "add")) {
        const auto &all = world.materials().all();
        for (std::size_t i = 1; i < all.size(); ++i) {
            if (ImGui::Selectable(all[i].name.c_str())) {
                list.push_back(static_cast<MaterialId>(i));
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::PopID();
    return changed;
}

bool particle(const World &world, const char *label, ParticleId &p)
{
    const auto &all = world.materials().particles();
    bool changed = false;
    if (ImGui::BeginCombo(label, all.at(p).name.c_str())) {
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (ImGui::Selectable(all[i].name.c_str(), i == p)) {
                p = static_cast<ParticleId>(i);
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

/// An effect's name: typed, or picked from those defined.
bool effect_name(const World &world, const char *label, std::string &name)
{
    ImGui::PushID(label);
    ImGui::SetNextItemWidth(ImGui::CalcItemWidth() - ImGui::GetFrameHeight()
                            - ImGui::GetStyle().ItemInnerSpacing.x);
    bool changed = ImGui::InputText("##name", &name);
    ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
    if (ImGui::BeginCombo("##pick", nullptr, ImGuiComboFlags_NoPreview)) {
        for (const std::string &n : world.effect_names()) {
            if (ImGui::Selectable(n.c_str(), n == name)) {
                name = n;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::TextUnformatted(label);
    ImGui::PopID();
    return changed;
}

/// The fields of each kind of part (design 0040's table), with the ranges its checks allow.
struct FieldsOf
{
    const World &world;

    bool operator()(ExplodePart &p) const
    {
        bool c = real("radius", p.radius, 0.1f, 0, 200);
        c |= real("strength", p.strength, 0.5f, 0, 2000);
        c |= real("push", p.push, 0.5f, -2000, 2000);
        c |= real("throw", p.throw_fraction, 0.005f, 0, 1);
        c |= real("throw speed", p.throw_speed, 0.5f, 0, 2000);
        c |= material(world, "leave", p.leave, "nothing");
        if (p.leave != 0)
            c |= real("leave chance", p.leave_chance, 0.005f, 0, 1);
        return c;
    }
    bool operator()(SpawnPart &p) const
    {
        bool c = material(world, "material", p.material);
        c |= whole("radius", p.radius, 0.1f, 0, 200);
        c |= real("chance", p.chance, 0.005f, 0, 1);
        c |= materials(world, "over", p.over);
        return c;
    }
    bool operator()(EmitPart &p) const
    {
        bool c = particle(world, "particle", p.particle);
        c |= whole("n", p.n, 0.2f, 0, 1000);
        c |= real("vx", p.vx, 0.5f, -2000, 2000);
        c |= real("vy", p.vy, 0.5f, -2000, 2000);
        c |= real("spread", p.spread, 0.5f, 0, 2000);
        return c;
    }
    bool operator()(LightPart &p) const
    {
        bool c = colour("colour", p.colour);
        c |= real("radius", p.radius, 0.2f, 0, 1000);
        c |= whole("ticks", p.ticks, 0.2f, 1, 36000);
        c |= ImGui::Checkbox("fade", &p.fade);
        return c;
    }
    bool operator()(PushPart &p) const
    {
        bool c = real("radius", p.radius, 0.1f, 0, 200);
        c |= real("speed", p.speed, 0.5f, -2000, 2000);
        return c;
    }
    bool operator()(ProjectilePart &p) const
    {
        bool c = real("speed", p.speed, 0.5f, 0, 5000);
        c |= real("angle", p.angle, 0.01f, -7, 7);
        c |= real("spread", p.spread, 0.01f, 0, 7);
        c |= real("gravity", p.gravity, 0.01f, -10, 10);
        c |= real("drag", p.drag, 0.001f, 0, 1);
        c |= whole("lifetime", p.lifetime, 0.5f, 1, 36000);
        c |= whole("bounces", p.bounces, 0.1f, 0, 1000);
        c |= real("bounce", p.bounce, 0.005f, 0, 1);
        c |= ImGui::Checkbox("liquids stop it", &p.liquids);
        c |= materials(world, "through", p.through);
        bool lit = p.light.radius > 0;
        if (ImGui::Checkbox("light", &lit)) {
            p.light.radius = lit ? LightPart{ }.radius : 0;
            c = true;
        }
        if (lit) {
            c |= colour("light colour", p.light.colour);
            c |= real("light radius", p.light.radius, 0.2f, 0.1f, 1000);
        }
        c |= effect_name(world, "on hit", p.on_hit);
        c |= effect_name(world, "on end", p.on_end);
        return c;
    }
    bool operator()(PlayPart &p) const
    {
        bool c = effect_name(world, "name", p.name);
        c |= whole("count", p.count, 0.1f, 1, 1000);
        c |= real("angle", p.angle, 0.01f, -7, 7);
        c |= real("spread", p.spread, 0.01f, 0, 7);
        c |= real("speed", p.speed, 0.5f, 0, 5000);
        return c;
    }
    bool operator()(SignalPart &p) const { return ImGui::InputText("name", &p.name); }
};

bool timing(EffectPart &part, bool trail)
{
    ImGui::SeparatorText(trail ? "Along the path" : "When");
    bool c = false;
    if (trail) {
        c |= whole("every (cells)", part.every, 0.1f, 0, 10000);
    } else {
        c |= whole("at (tick)", part.at, 0.2f, 0, 36000);
        c |= whole("every (ticks)", part.every, 0.2f, 0, 36000);
        c |= whole("times (0: until stopped)", part.times, 0.1f, 0, 100000);
    }
    c |= real("chance", part.chance, 0.005f, 0, 1);
    return c;
}

/// The list of parts the path leads to, and the part's index in it; null if the path
/// leads nowhere.
std::vector<EffectPart> *list_of(std::vector<EffectPart> &parts, const std::vector<int> &path)
{
    std::vector<EffectPart> *list = &parts;
    for (std::size_t k = 0; k + 1 < path.size(); ++k) {
        const int i = path[k];
        if (i < 0 || static_cast<std::size_t>(i) >= list->size())
            return nullptr;
        auto *projectile =
                std::get_if<ProjectilePart>(&(*list)[static_cast<std::size_t>(i)].action);
        if (projectile == nullptr)
            return nullptr;
        list = &projectile->trail;
    }
    if (path.empty() || path.back() < 0 || static_cast<std::size_t>(path.back()) >= list->size())
        return nullptr;
    return list;
}

/// A new part of each kind, as Add makes it (D8).
EffectPart::Action new_action(const World &world, int kind)
{
    switch (kind) {
    case 0:
        return ExplodePart{ };
    case 1:
        return SpawnPart{ .material =
                                  static_cast<MaterialId>(world.materials().size() > 1 ? 1 : 0) };
    case 2:
        return EmitPart{ };
    case 3:
        return LightPart{ };
    case 4:
        return PushPart{ };
    case 5:
        return ProjectilePart{ };
    case 6:
        return PlayPart{ .name = "pop" };
    default:
        return SignalPart{ .name = "signal" };
    }
}

constexpr std::array<const char *, 8> kinds = { "explode", "spawn",      "emit",   "light",
                                                "push",    "projectile", "effect", "signal" };

/// A combo of the kinds of part; the kind picked, or -1.
int pick_kind(const char *label, const char *preview)
{
    int picked = -1;
    if (ImGui::BeginCombo(label, preview)) {
        for (int k = 0; std::cmp_less(k, kinds.size()); ++k) {
            if (ImGui::Selectable(kinds.at(static_cast<std::size_t>(k))))
                picked = k;
        }
        ImGui::EndCombo();
    }
    return picked;
}

} // namespace

bool EffectsEditor::take(const SDL_Event &event, const PointToCell &mapping)
{
    if (!open || !m_picking)
        return false;
    const ImGuiIO &io = ImGui::GetIO();
    switch (event.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (io.WantCaptureMouse || event.button.button != SDL_BUTTON_LEFT)
            return false;
        mapping.map(event.button.x, event.button.y, m_x, m_y);
        m_vx = 0;
        m_vy = 0;
        m_has_spot = true;
        m_dragging = true;
        return true;
    case SDL_EVENT_MOUSE_MOTION: {
        if (!m_dragging)
            return false;
        float x = 0;
        float y = 0;
        mapping.map(event.motion.x, event.motion.y, x, y);
        m_vx = (x - m_x) * speed_per_cell;
        m_vy = (y - m_y) * speed_per_cell;
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (!m_dragging)
            return false;
        m_dragging = false;
        m_picking = false;
        return true;
    default:
        return false;
    }
}

void EffectsEditor::draw(World &world, Scripts &scripts, const PointToCell &mapping)
{
    if (!open)
        return;
    if (m_again && m_has_spot && world.effect_def(m_selected) != nullptr
        && world.tick() >= m_last_play + static_cast<std::uint64_t>(m_every))
        play(world);
    overlay(mapping);

    ImGui::SetNextWindowPos(ImVec2(400, 10), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(820, 460), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Effects", &open)) {
        ImGui::End();
        return;
    }
    const std::vector<std::string> names = world.effect_names();
    if (world.effect_def(m_selected) == nullptr) {
        commit(world);
        m_selected = names.empty() ? std::string() : names.front();
        m_part.clear();
    }
    // NOLINTNEXTLINE(bugprone-signed-bitwise): ImGui's key chords are a signed int
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z, ImGuiInputFlags_RouteFocused))
        undo(world, true);
    // NOLINTNEXTLINE(bugprone-signed-bitwise): ImGui's key chords are a signed int
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z, ImGuiInputFlags_RouteFocused))
        undo(world, false);
    toolbar(world, scripts);

    const float line = ImGui::GetFrameHeightWithSpacing();
    ImGui::BeginChild("effects", ImVec2(ImGui::GetFontSize() * 10, -line), ImGuiChildFlags_Borders);
    effects_list(world);
    ImGui::EndChild();
    ImGui::SameLine();

    const EffectDef *current = world.effect_def(m_selected);
    if (current != nullptr) {
        EffectDef def = *current;
        bool changed = false;
        ImGui::BeginChild("outline", ImVec2(ImGui::GetFontSize() * 20, -line),
                          ImGuiChildFlags_Borders);
        outline(world, def, changed);
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("fields", ImVec2(0, -line), ImGuiChildFlags_Borders);
        fields(world, def, changed);
        ImGui::EndChild();
        if (changed)
            apply(world, *current, def, false);
    }
    if (!ImGui::IsAnyItemActive())
        commit(world);
    if (!m_error.empty()) {
        ImGui::TextColored(ImVec4(1, 0.5f, 0.3f, 1), "%s", m_error.c_str());
    } else {
        ImGui::TextUnformatted(m_status.c_str());
    }
    ImGui::End();
}

void EffectsEditor::toolbar(World &world, Scripts &scripts)
{
    const bool selected = world.effect_def(m_selected) != nullptr;
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
    ImGui::InputTextWithHint("##new", "new effect's name", &m_new_name);
    ImGui::SameLine();
    if (ImGui::Button("New"))
        new_effect(world);
    ImGui::SameLine();
    if (ImGui::Checkbox("Pick", &m_picking) && !m_picking)
        m_dragging = false;
    ImGui::SetItemTooltip("Click in the world where it plays; drag for its direction and speed");
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_has_spot || !selected);
    if (ImGui::Button("Play"))
        play(world);
    ImGui::SameLine();
    ImGui::Checkbox("again every", &m_again);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 4);
    ImGui::DragInt("ticks", &m_every, 1, 1, 3600, "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::EndDisabled();
    ImGui::SameLine();
    const History &h = m_history[m_selected];
    ImGui::BeginDisabled(h.undo.empty() && !m_before);
    if (ImGui::Button("Undo"))
        undo(world, true);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(h.redo.empty());
    if (ImGui::Button("Redo"))
        undo(world, false);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!selected || !scripts.enabled());
    if (ImGui::Button("Save"))
        save(scripts, false);
    ImGui::SameLine();
    const bool has_file = selected && scripts.effect_file(m_selected) != Scripts::EffectFile::none;
    ImGui::BeginDisabled(!has_file);
    if (ImGui::Button("Revert"))
        revert(world, scripts);
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    if (selected) {
        ImGui::Text("effects/%s.lua%s.", m_selected.c_str(),
                    m_unsaved.contains(m_selected) ? ", not saved" : "");
        ImGui::SameLine();
    }
    if (m_has_spot) {
        ImGui::Text("Plays at (%.0f, %.0f), speed %.0f.", static_cast<double>(m_x),
                    static_cast<double>(m_y), static_cast<double>(std::hypot(m_vx, m_vy)));
    } else {
        ImGui::TextUnformatted("Pick a spot in the world to play it at.");
    }

    if (ImGui::BeginPopupModal("Replace a file written by hand?", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("effects/%s.lua wasn't written by the editor.\nSaving replaces it: its "
                    "comments and layout will be lost.",
                    m_selected.c_str());
        if (ImGui::Button("Replace")) {
            save(scripts, true);
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void EffectsEditor::effects_list(World &world)
{
    for (const std::string &name : world.effect_names()) {
        const std::string label = name + (m_unsaved.contains(name) ? " *" : "");
        if (ImGui::Selectable(label.c_str(), name == m_selected) && name != m_selected) {
            commit(world);
            m_selected = name;
            m_part.clear();
            m_error.clear();
            m_status.clear();
        }
    }
}

void EffectsEditor::outline(World &world, EffectDef &def, bool &changed)
{
    std::vector<int> path;
    outline_parts(world, def.parts, path, changed);
    ImGui::Separator();
    part_buttons(world, def, changed);
}

void EffectsEditor::outline_parts(World &world, std::vector<EffectPart> &parts,
                                  std::vector<int> &path, bool &changed)
{
    const bool trail = !path.empty();
    for (std::size_t i = 0; i < parts.size(); ++i) {
        path.push_back(static_cast<int>(i));
        ImGui::PushID(static_cast<int>(i));
        EffectPart &part = parts[i];
        auto *projectile = std::get_if<ProjectilePart>(&part.action);
        const auto *play = std::get_if<PlayPart>(&part.action);
        const bool branch = projectile != nullptr || play != nullptr;
        // NOLINTNEXTLINE(bugprone-signed-bitwise): ImGui's flags are a signed int
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen
                | ImGuiTreeNodeFlags_SpanAvailWidth;
        // NOLINTBEGIN(bugprone-signed-bitwise): as above
        if (!branch)
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        if (path == m_part)
            flags |= ImGuiTreeNodeFlags_Selected;
        // NOLINTEND(bugprone-signed-bitwise)
        const std::string label = std::to_string(i + 1) + ". " + summary(world, part, trail);
        const bool opened = ImGui::TreeNodeEx("part", flags, "%s", label.c_str());
        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
            m_part = path;
        if (branch && opened) {
            const auto link = [&](const char *what, const std::string &name) {
                if (name.empty())
                    return;
                const std::string text = std::string(what) + name;
                if (ImGui::Selectable(text.c_str()) && world.effect_def(name) != nullptr) {
                    commit(world);
                    m_selected = name;
                    m_part.clear();
                }
            };
            if (projectile != nullptr) {
                outline_parts(world, projectile->trail, path, changed);
                link("on hit: ", projectile->on_hit);
                link("on end: ", projectile->on_end);
            } else {
                link("plays: ", play->name);
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
        path.pop_back();
    }
}

void EffectsEditor::part_buttons(World &world, EffectDef &def, bool &changed)
{
    std::vector<EffectPart> *list = list_of(def.parts, m_part);
    const auto structural = [&] {
        changed = true;
        apply(world, *world.effect_def(m_selected), def, true);
        changed = false;
    };
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7);
    if (const int kind = pick_kind("##add", "Add a part"); kind >= 0) {
        std::vector<EffectPart> &to = list != nullptr ? *list : def.parts;
        to.push_back({ .action = new_action(world, kind) });
        m_part = list != nullptr ? m_part : std::vector<int>{ 0 };
        m_part.back() = static_cast<int>(to.size()) - 1;
        structural();
        return;
    }
    auto *projectile = list != nullptr
            ? std::get_if<ProjectilePart>(&(*list)[static_cast<std::size_t>(m_part.back())].action)
            : nullptr;
    if (projectile != nullptr) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
        if (const int kind = pick_kind("##trail", "Add to its trail"); kind >= 0) {
            projectile->trail.push_back({ .action = new_action(world, kind) });
            m_part.push_back(static_cast<int>(projectile->trail.size()) - 1);
            structural();
            return;
        }
    }
    if (list == nullptr)
        return;
    const auto i = static_cast<std::size_t>(m_part.back());
    if (ImGui::Button("Copy")) {
        list->insert(list->begin() + static_cast<std::ptrdiff_t>(i) + 1, (*list)[i]);
        ++m_part.back();
        structural();
        return;
    }
    ImGui::SameLine();
    if (ImGui::Button("Remove")) {
        list->erase(list->begin() + static_cast<std::ptrdiff_t>(i));
        m_part.clear();
        structural();
        return;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(i == 0);
    if (ImGui::ArrowButton("up", ImGuiDir_Up)) {
        std::swap((*list)[i], (*list)[i - 1]);
        --m_part.back();
        structural();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(i + 1 >= list->size());
    if (ImGui::ArrowButton("down", ImGuiDir_Down)) {
        std::swap((*list)[i], (*list)[i + 1]);
        ++m_part.back();
        structural();
    }
    ImGui::EndDisabled();
}

void EffectsEditor::fields(const World &world, EffectDef &def, bool &changed)
{
    std::vector<EffectPart> *list = list_of(def.parts, m_part);
    if (list == nullptr) {
        ImGui::TextDisabled("Select a part in the outline");
        return;
    }
    EffectPart &part = (*list)[static_cast<std::size_t>(m_part.back())];
    const bool trail = m_part.size() > 1;
    ImGui::PushItemWidth(ImGui::GetFontSize() * 12);
    ImGui::SeparatorText(kinds.at(part.action.index()));
    changed |= std::visit(FieldsOf{ world }, part.action);
    changed |= timing(part, trail);
    ImGui::PopItemWidth();
}

void EffectsEditor::apply(World &world, const EffectDef &before, const EffectDef &def, bool step)
{
    if (def == before)
        return;
    // `before` may be the world's own definition, which define_effect frees: copy it first.
    std::optional<EffectDef> kept;
    if (!m_before)
        kept = before;
    try {
        world.define_effect(m_selected, def);
    } catch (const std::exception &error) {
        m_error = error.what();
        return;
    }
    m_error.clear();
    m_unsaved.insert(m_selected);
    if (kept)
        m_before = std::move(kept);
    if (step)
        commit(world);
}

void EffectsEditor::commit(const World &world)
{
    if (!m_before)
        return;
    const EffectDef *now = world.effect_def(m_selected);
    if (now != nullptr && *now != *m_before) {
        History &h = m_history[m_selected];
        h.undo.push_back(std::move(*m_before));
        if (h.undo.size() > most_undo)
            h.undo.erase(h.undo.begin());
        h.redo.clear();
    }
    m_before.reset();
}

void EffectsEditor::undo(World &world, bool back)
{
    commit(world);
    const EffectDef *now = world.effect_def(m_selected);
    if (now == nullptr)
        return;
    History &h = m_history[m_selected];
    std::vector<EffectDef> &from = back ? h.undo : h.redo;
    std::vector<EffectDef> &to = back ? h.redo : h.undo;
    if (from.empty())
        return;
    to.push_back(*now);
    world.define_effect(m_selected, std::move(from.back()));
    from.pop_back();
    m_unsaved.insert(m_selected);
    m_error.clear(); // the part stays selected, if the definition still has it
}

void EffectsEditor::save(Scripts &scripts, bool replace)
{
    if (!replace && scripts.effect_file(m_selected) == Scripts::EffectFile::theirs) {
        ImGui::OpenPopup("Replace a file written by hand?");
        return;
    }
    try {
        scripts.save_effect(m_selected);
    } catch (const std::exception &error) {
        m_error = error.what();
        return;
    }
    m_unsaved.erase(m_selected);
    m_error.clear();
    m_status = "Saved effects/" + m_selected + ".lua";
}

void EffectsEditor::revert(World &world, Scripts &scripts)
{
    commit(world);
    const EffectDef before = *world.effect_def(m_selected);
    std::string error;
    if (!scripts.load_effect(m_selected, error)) {
        m_error = error;
        return;
    }
    const EffectDef *now = world.effect_def(m_selected);
    if (now != nullptr && *now != before) {
        History &h = m_history[m_selected];
        h.undo.push_back(before);
        h.redo.clear();
    }
    m_unsaved.erase(m_selected);
    m_part.clear();
    m_error.clear();
    m_status = "Read effects/" + m_selected + ".lua again";
}

void EffectsEditor::play(World &world)
{
    world.play(m_selected, { .x = m_x, .y = m_y, .vx = m_vx, .vy = m_vy });
    m_last_play = world.tick();
}

void EffectsEditor::new_effect(World &world)
{
    if (!good_name(m_new_name)) {
        m_error = "An effect's name is letters, digits and _";
        return;
    }
    if (world.effect_def(m_new_name) != nullptr) {
        m_error = "There is already an effect \"" + m_new_name + "\"";
        return;
    }
    commit(world);
    world.define_effect(m_new_name, EffectDef{ { EffectPart{ .action = LightPart{ } } } });
    m_selected = m_new_name;
    m_part = { 0 };
    m_unsaved.insert(m_selected);
    m_new_name.clear();
    m_error.clear();
    m_status = "Made " + m_selected + "; Save writes it";
}

/// The spot picked, and an arrow for the direction and speed, over the world.
void EffectsEditor::overlay(const PointToCell &mapping) const
{
    if (!m_has_spot)
        return;
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    float px = 0;
    float py = 0;
    mapping.unmap(m_x, m_y, px, py);
    const ImU32 colour = IM_COL32(120, 255, 160, 230);
    draw->AddCircle(ImVec2(px, py), 6, colour, 0, 2);
    if (m_vx == 0 && m_vy == 0)
        return;
    float qx = 0;
    float qy = 0;
    mapping.unmap(m_x + m_vx / speed_per_cell, m_y + m_vy / speed_per_cell, qx, qy);
    draw->AddLine(ImVec2(px, py), ImVec2(qx, qy), colour, 2);
    const float a = std::atan2(qy - py, qx - px);
    constexpr float head = 10;
    for (const float side : { 2.6f, -2.6f }) {
        draw->AddLine(ImVec2(qx, qy),
                      ImVec2(qx + head * std::cos(a + side), qy + head * std::sin(a + side)),
                      colour, 2);
    }
}

} // namespace mote
