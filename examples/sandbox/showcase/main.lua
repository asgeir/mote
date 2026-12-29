-- The showcase (design 0032): nine bays in three storeys, each set up to show one thing the
-- engine does, built with the public Lua API. Run it with `mote-sandbox --scene showcase`.
--
-- Keys 1 to 9 frame a bay, [ and ] step through them, 0 shows the whole scene, and
-- Backspace builds the scene again. From Sonde, the lua object's run frames a bay by
-- name: showcase.go("Fire").
--
-- A rebuild looks the same, but doesn't replay the same ticks: the world's randomness is
-- keyed on the tick, which goes on. For the same shot twice, start a fresh run with
-- --paused and step it through Sonde (design 0032, D5).

local bays = require("bays")

keep.showcase = keep.showcase or { built_at = 0, bay = 0 }
local state = keep.showcase

showcase = { bays = bays.list }

--- Frames a bay, by its number or its name; 0 or nil shows the whole scene.
function showcase.go(which)
    local bay = bays.find(which)
    state.bay = bay and bay.number or 0
    if bay then
        camera.follow = { x = bay.x, y = bay.y }
        camera:fit(bays.width + 8, bays.height + 8)
    else
        camera.follow = { x = world.width() / 2, y = world.height() / 2 }
        camera:fit(world.width(), world.height())
    end
    camera:snap()
    return bay and bay.name or "the whole scene"
end

--- Builds the scene again, from air.
function showcase.build()
    world.clear()
    bays.build()
    state.built_at = world.tick()
end

function on_start()
    showcase.build()
    showcase.go(0)
end

function on_reload()
    world.load_effects()
    world.load_figures()
    showcase.go(state.bay)
end

function on_tick()
    bays.tick(world.tick() - state.built_at)
end

function on_event(e)
    if e.type ~= "key_down" then
        return
    end
    local n = tonumber(e.key)
    if n and n >= 0 and n <= #bays.list then
        showcase.go(n)
    elseif e.key == "]" then
        showcase.go(state.bay % #bays.list + 1)
    elseif e.key == "[" then
        showcase.go((state.bay + #bays.list - 2) % #bays.list + 1)
    elseif e.key == "Backspace" then
        showcase.build()
    end
end

function on_ui()
    ui.window("Showcase", 10, 220)
    if ui.button("0  The whole scene") then
        showcase.go(0)
    end
    for _, bay in ipairs(bays.list) do
        if ui.button(bay.number .. "  " .. bay.name) then
            showcase.go(bay.number)
        end
    end
    if ui.button("Build again (Backspace)") then
        showcase.build()
    end
end
