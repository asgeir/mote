-- The sandbox's script (design 0006): a short tour of the Lua API.
-- Hold R to rain sand on the pointer; press B to drop a small wooden cart.
-- Edit this file and press F5 in the sandbox: the change takes effect, and the world
-- stays as it is.

local shapes = require("shapes")

local pointer = { x = 0, y = 0 }
local raining = false

function on_start()
    print("sandbox script started: hold R to rain sand, press B for a cart")
end

function on_reload()
    print("sandbox script reloaded at tick " .. world.tick())
end

function on_event(e)
    if e.type == "mouse_move" then
        pointer.x, pointer.y = math.floor(e.x), math.floor(e.y)
    elseif e.key == "R" then
        raining = e.type == "key_down"
    elseif e.type == "key_down" and e.key == "B" then
        local cart = shapes.cart
        world.spawn_body(pointer.x - 5, pointer.y - 4, cart.rows, cart.legend)
    end
end

function on_tick()
    if raining then
        for _ = 1, 3 do
            local x = pointer.x + math.random(-8, 8)
            if world.material_at(x, pointer.y) == "air" then
                world.spawn_circle(x, pointer.y, 0, "sand")
            end
        end
    end
    if world.tick() % 600 == 0 then
        local middle_x, middle_y = math.floor(world.width() / 2), math.floor(world.height() / 2)
        print(("tick %d: %d cells of sand within 100 of the middle"):format(
            world.tick(), world.count(middle_x, middle_y, 100, "sand")))
    end
end
