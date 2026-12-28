#pragma once

#include <sol/forward.hpp>

namespace mote {

class Camera;

/// Makes the global `camera` in `lua` (design 0019, D9): the camera's settings as fields
/// and its moves as methods. Settings made of parts (`offset`, `dead_zone`, `shaking`,
/// `sway`) can be set whole, from a table, or a part at a time
/// (`camera.shaking.distance = 3`). `camera` must outlive the state.
void bind_camera(sol::state_view lua, Camera &camera);

} // namespace mote
