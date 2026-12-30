-- The sandbox's script (design 0006): a short tour of the Lua API.
-- Hold R to rain sand on the pointer; press B to drop a small wooden cart; press P to
-- travel between the basin and a cavern of 24 × 16 chunks, each kept in a file of its
-- own while the other is played (design 0048).
-- Edit this file and press F5 in the sandbox: the change takes effect, and the world
-- stays as it is.

local shapes = require("shapes")

local pointer = { x = 0, y = 0 }
local raining = false

-- The places (design 0048): which one is here, and the file each other one is kept in,
-- in keep so a reload keeps them. `travel` keeps them in step as the design says: the
-- place left to a new file, then the index naming it, then its old file removed.
keep.places = keep.places or { here = "basin", files = {} }
local places = keep.places

local function build_cavern()
    world.clear(24, 16)
    local w, h = world.width(), world.height()
    world.fill_rect(0, h - 40, w - 1, h - 1, "stone")
    world.fill_rect(0, 0, 23, h - 1, "stone")
    world.fill_rect(w - 24, 0, w - 1, h - 1, "stone")
    world.fill_rect(0, 0, w - 1, 23, "stone")
    for x = 160, w - 160, 240 do
        world.fill_rect(x, 300, x + 31, h - 41, "stone")
    end
    world.fill_rect(200, h - 120, 600, h - 41, "water")
    world.fill_rect(900, 200, 1000, 260, "sand")
end

local builders = { cavern = build_cavern }

function travel(to)
    if to == places.here then
        return places.here
    end
    local file = assert(saves.write_world("sandbox/places/" .. places.here))
    local old = places.files[places.here]
    places.files[places.here] = file
    assert(saves.write_data("sandbox/index", places))
    if old then
        saves.remove(old)
    end
    if places.files[to] then
        assert(saves.read_world(places.files[to]))
    else
        builders[to]()
    end
    places.here = to
    print(("travelled to the %s: %d by %d cells"):format(to, world.width(), world.height()))
    return to
end

function on_start()
    saves.remove("sandbox") -- each run starts with the basin, and no places kept
    print("sandbox script started: hold R to rain sand, press B for a cart, P to travel")
end

function on_reload()
    print("sandbox script reloaded at tick " .. world.tick())
end

function on_event(e)
    if e.type == "mouse_move" then
        pointer.x, pointer.y = math.floor(e.x), math.floor(e.y)
    elseif e.key == "R" then
        raining = e.type == "key_down"
    elseif e.type == "key_down" and e.key == "P" then
        travel(places.here == "basin" and "cavern" or "basin")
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
