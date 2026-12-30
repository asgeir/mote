-- The roguelike: its first level, and a player who walks, jumps and swims (design 0008),
-- is stained by what they touch, swings a sword, and drinks and throws potions (design
-- 0009), goes down the dungeon's floors (design 0011), and finds items (design 0012)
-- and monsters (design 0013) there. They dive, and the fountains have drains (design
-- 0014). The amulet lies on floor 5: carried back up to the first level, it wins the
-- run. The floors are kept as the player left them, and the stairs go up (design 0016).
-- There are people too (design 0018): a lost adventurer who follows, and shops. Below
-- the first level the floors are dark (design 0020): the player sees what is lit, and a
-- little way in the dark; torches light the way, carried or thrown.
--
--   A and D, or the arrows: walk left and right
--   Space, W or Up: jump; in liquid, swim up
--   F: swing the sword toward the pointer
--   1 to 9: choose a slot of the pack; G: pick up the item nearest
--   E: use the chosen item (drink a potion, read a scroll); Q: throw it at the pointer
--   Down or S, at the stairs: go down; elsewhere, in liquid, dive (design 0014)
--   Up or W, at the archway where a floor starts: go up
--   R, once dead or once the run is won: start the next run, a new dungeon
--   T: talk to the person nearest: ask an adventurer to follow or wait, pay a
--      shopkeeper, or sell it what you put down in its shop (design 0018)
--   M: show or hide the creatures' minds: each one's goal and plan (design 0017)
--
-- The run is saved when the game quits, and goes on from there when it starts (design
-- 0046, D11); a death or a win removes the save.
--
-- Edit a script and press F5: the change takes effect, and the world stays as it is.

local level = require("level")
local stains = require("stains")
local sword = require("sword")
local potions = require("potions")
local floor = require("floor")
local items = require("items")
local scrolls = require("scrolls")
local creatures = require("creatures")
local monsters = require("monsters")
local people = require("people")
local amulet = require("amulet")
local torches = require("torches")

-- The game's state, for the scripts, and for agents through Sonde's lua.run. It lives in
-- keep, so a reload keeps it (design 0010): the player, their health and stains, and
-- the bottles in flight, which floor they are on, and what of the floors they left
-- lives in Lua (design 0016). The floors' worlds are kept by world.save.
keep.game = keep.game or {}
game = keep.game
game.torches = game.torches or {} -- a game kept from before torches (design 0020)
game.ignored = game.ignored or {} -- and from before actions (design 0045)

local player = {
    material = "flesh",
    width = 6,
    height = 16,
    step = 4,
    figure = "player", -- figures/player.lua (design 0043)
}
creatures.player = player

-- What the player can do (design 0045), by keyboard and mouse or by a gamepad. The keys
-- are those the game had before actions; a pad's buttons are named by place: south is
-- Xbox's A and PlayStation's cross.
local actions = {
    walk = { axis = true, bind = { "key:A-", "key:D", "key:Left-", "key:Right", "pad:left_x",
                                   "pad:dpad_left-", "pad:dpad_right" } },
    jump = { bind = { "key:Space", "key:W", "key:Up", "pad:south" } },
    climb = { bind = { "key:W", "key:Up", "pad:left_y-" }, dead_zone = 0.5 }, -- the way up
    dive = { bind = { "key:S", "key:Down", "pad:left_y+" }, dead_zone = 0.5 }, -- and stairs
    swing = { bind = { "key:F", "pad:west" } },
    throw = { bind = { "key:Q", "pad:right_trigger" }, dead_zone = 0.5 },
    use = { bind = { "key:E", "pad:north" } },
    pick_up = { bind = { "key:G", "pad:east" } },
    talk = { bind = { "key:T", "pad:dpad_up" } },
    next = { bind = { "pad:right_shoulder" } },
    previous = { bind = { "pad:left_shoulder" } },
    restart = { bind = { "key:R", "pad:start" } },
    aim_x = { axis = true, bind = { "pad:right_x" }, dead_zone = 0.3 },
    aim_y = { axis = true, bind = { "pad:right_y" }, dead_zone = 0.3 },
}
for slot = 1, items.slots do
    actions["slot_" .. slot] = { bind = { "key:" .. slot } }
end
input.define(actions)

-- What isn't in the world: health, stains, the pack, input. The pack starts with a
-- labelled potion of each of the first kinds (design 0012, D7).
local function fresh()
    game.ignored = {} -- actions held from one floor to the next, ignored until let go
    game.health = 100
    game.stains = stains.new()
    game.pack = {}
    for slot, kind in ipairs({ "water", "oil", "acid", "poison" }) do
        game.pack[slot] = { class = "potion", kind = kind, labelled = true }
    end
    game.chosen = 1
    game.known = {}
    game.appearances = items.appearances(game.seed)
    game.bottles = {} -- the bottles in the world, lying or flying, by id
    game.scrolls = {} -- the scrolls in the world, by id
    game.amulets = {} -- the amulet, while it lies in the world, by id
    game.creatures = {} -- monsters and people, by their characters' ids (design 0018)
    game.coins = {} -- the gold lying in the world, by id
    game.torches = {} -- the torches lying in the world, by id (design 0020)
    game.held_light, game.held_light_on = nil, nil
    game.gold = 50
    game.facing = 1
    game.pointer = nil
    game.swing = nil
    game.broken = nil -- where the last bottle broke, and its potion
    game.message = nil
end

-- A world's name for the floor at `depth`, while it is kept.
local function saved(depth)
    return "floor " .. depth
end

-- The camera follows the player (design 0019): a little above them, so more of what is
-- overhead shows than of the floor below; a little ahead of where they go; still while
-- they shuffle about the middle. Half the world shows each way.
local function watch_player()
    camera:fit(320, 192)
    camera.offset = { x = 0, y = -12 }
    camera.lead = 0.6 -- seconds: ahead of the dead zone and the smoothing's lag
    camera.dead_zone = { width = 0.08, height = 0.12 }
    camera.follow = game.player
    camera:snap() -- a new character, somewhere else: no sweep across the floor to it
end

-- The player's sight (design 0020): from their eye, a little below the top of their
-- head; in the dark, as far as their darkvision, which a potion widens; and no farther
-- than the camera shows, half its width and height each way, to the corner.
local sight_of_player = { darkvision = 12, potion = 48, range = math.ceil(math.sqrt(160 ^ 2 + 96 ^ 2)) + 4 }
-- The first level is outdoors on an overcast day (design 0021, D3): lit, but not so
-- brightly that the brazier's fire can't light it more, and what is out of the player's
-- view there is drawn dimmed, not hidden (D7). The dungeon is dark, and out of view is
-- as remembered.
local daylight = { r = 0.6, g = 0.6, b = 0.6 }
local function light_floor(depth)
    sight.outside = depth == 0 and "dimmed" or "remembered"
end

-- How each floor looks (design 0026, D10): the first level overcast, a little grey, with a
-- soft vignette; each floor down darker and colder, and remembered in blue-grey. The
-- potion of darkvision raises the exposure while it lasts, in green.
local function look_of(depth, darkvision)
    local deep = depth / amulet.depth
    local look = {
        exposure = (1 - 0.15 * deep) * (1 + 0.8 * darkvision),
        saturation = 0.9 - 0.15 * deep,
        tint = { r = 1 - 0.1 * deep, g = 1 - 0.04 * deep, b = 1 + 0.06 * deep },
        vignette = { strength = 0.35 + 0.25 * deep, from = 0.55, softness = 0.5 },
        memory = { grey = 0.6 + 0.2 * deep,
                   tint = { r = 1 - 0.25 * deep, g = 1 - 0.15 * deep, b = 1 } },
    }
    if darkvision > 0 then
        local t = look.tint
        look.tint = { r = t.r * (1 - 0.2 * darkvision), g = t.g * (1 + 0.15 * darkvision),
                      b = t.b * (1 - 0.2 * darkvision) }
    end
    return look
end

local function see_as_player()
    sight.follow = game.player
    sight.eye_x, sight.eye_y = 0, -player.height / 2 + 3
    sight.darkvision = sight_of_player.darkvision
    sight.range = sight_of_player.range
end

-- The stairs down and the way up as trigger volumes (design 0039): made with their floor,
-- and kept with its world when the player leaves it.
local function mark_stairs()
    game.stairs_at = game.stairs and world.add_trigger(floor.stairs_area(game.stairs)) or nil
    game.up_at = game.up and world.add_trigger(floor.stairs_area(game.up)) or nil
end

-- Whether the player stood in the trigger at the last tick.
local function stands_in(trigger)
    local t = trigger and world.trigger(trigger)
    for _, id in ipairs(t and t.bodies or {}) do
        if id == game.player then
            return true
        end
    end
    return false
end

-- A new run: a new dungeon, from the first level.
local function new_run()
    -- The effects, each a file in effects/ (designs 0040 and 0041): again at each
    -- reload, so a changed or saved file is used at once.
    world.load_effects()
    world.load_figures() -- the characters' figures, each a file in figures/ (design 0043)
    -- A new run (design 0016, D6): a new dungeon, and none of the last one's floors.
    for depth = 0, amulet.depth do
        world.forget(saved(depth))
    end
    game.run = (game.run or 0) + 1
    game.seed = world.seed() + (game.run - 1) * 1000003
    game.floors = {} -- by depth: what of each floor left lives in Lua
    game.started = world.tick()
    game.won = nil -- the ticks the run took, once won
    game.over = nil -- once the run is lost or won, and its save removed
    level.build()
    world.set_ambient(daylight)
    light_floor(0)
    sight:forget()
    sight:clear_viewpoints()
    game.player = world.spawn_character(level.start.x, level.start.y, player)
    watch_player()
    game.door = level.door.id
    game.depth = 0 -- floor 0 is the first level; the dungeon is below it (design 0011)
    game.floor = nil
    game.stairs = level.stairs
    game.up = nil -- the archway up; the first level has none
    mark_stairs()
    fresh()
    see_as_player()
    print("roguelike started: A and D to walk, Space to jump, F to swing, 1 to 9 to choose, "
        .. "G to pick up, E to use, Q to throw, Down at the stairs, Up at the way up")
end

-- The run is saved when the game quits, and goes on when it starts again (design 0046,
-- D11). A new run is made first, so that a save that can't be read leaves one to play:
-- the read is carried out once on_start returns, in its place.
function on_start()
    new_run()
    if saves.read("run") then
        print("roguelike: going on with the saved run")
    end
end

-- The run read back: what isn't in the world or keep, set up again for its player.
function on_load(name)
    world.load_effects()
    world.load_figures()
    light_floor(game.depth)
    watch_player()
    see_as_player()
    print("roguelike: run " .. game.run .. " read from \"" .. name .. "\", floor " .. game.depth
        .. ", health " .. game.health)
end

-- A run lost or won has no save, so that a death is final: quitting can't undo it.
local function end_run()
    if not game.over then
        game.over = true
        saves.remove("run")
    end
end

function on_quit()
    if game.health > 0 and not game.won then
        local ok, err = saves.write("run", { run = game.run, depth = game.depth, health = game.health })
        print(ok and ("roguelike: run " .. game.run .. " saved") or ("roguelike: " .. err))
    else
        end_run()
    end
end

function on_reload()
    world.load_effects()
    world.load_figures() -- for the characters made from now on
    if game.stairs and not game.stairs_at then
        mark_stairs() -- a run from before the stairs were triggers
    end
    print("roguelike reloaded at tick " .. world.tick() .. ", health " .. game.health)
end

-- Where the right stick points, toward the pointer, or ahead, as an angle (y downwards).
local function aim()
    local me = world.character(game.player)
    local x, y = input.value("aim_x"), input.value("aim_y")
    if x ~= 0 or y ~= 0 then
        return math.atan2(y, x)
    end
    if game.pointer and me then
        return math.atan2(game.pointer.y - me.y, game.pointer.x - me.x)
    end
    return game.facing > 0 and 0 or math.pi
end

local function alive()
    return game.health > 0
end

-- What of the floor in play lives in Lua: kept with its world when the player leaves it.
local held_with_floor = { "floor", "stairs", "up", "stairs_at", "up_at", "door", "bottles", "scrolls",
    "amulets", "coins", "torches", "creatures" }

-- A floor not seen before in this run, made in the cleared world (design 0011, D4).
local function make_floor(depth)
    world.clear()
    world.set_ambient({ r = 0, g = 0, b = 0 }) -- the dungeon is dark (design 0020)
    game.floor = floor.make(depth, game.seed, depth == amulet.depth)
    game.stairs = game.floor.stairs
    game.up = game.floor.start
    mark_stairs()
    game.door = nil
    game.bottles, game.scrolls, game.amulets, game.coins, game.creatures = {}, {}, {}, {}, {}
    game.torches = {}
    items.place(game, game.floor.items, game.seed, depth)
    if game.floor.amulet then
        local item = {}
        for k, v in pairs(amulet.item) do
            item[k] = v
        end
        amulet.spawn(game.amulets, item, game.floor.amulet.x, game.floor.amulet.y)
    end
    local taken = people.place(game, game.floor, game.seed, depth)
    monsters.place(game, game.floor.monsters, game.seed, depth, game.floor.start, taken)
end

local function spawn_player(x, y)
    game.player = world.spawn_character(x, y, player)
    watch_player()
    see_as_player()
end

creatures.stairs = 24 -- how near a follower must be to take the stairs too, in cells

-- The followers near the player, out of the world, to come with them (design 0018, D8):
-- their records, with nothing of this floor's in them.
local function followers_near()
    local me = world.character(game.player)
    local out, ids = {}, {}
    for id in pairs(game.creatures) do
        ids[#ids + 1] = id
    end
    table.sort(ids)
    for _, id in ipairs(ids) do
        local c, you = game.creatures[id], world.character(id)
        if c.leader == "player" and not c.waiting and you
            and (you.x - me.x) ^ 2 + (you.y - me.y) ^ 2 <= creatures.stairs ^ 2 then
            game.creatures[id] = nil
            world.remove_body(id)
            c.foe, c.seen, c.target, c.plan, c.path, c.goal = nil, nil, nil, nil, nil, nil
            c.grudges = { player = c.grudges.player }
            out[#out + 1] = c
        end
    end
    return out
end

-- To the floor at `depth`, up or down the stairs (design 0016, D2, D3). The floor left is
-- saved, without the player, who keeps their health, stains and pack; the one reached
-- is loaded as it was left, or made if it is new. Down, the player comes out at its way
-- up; up, at its stairs down.
local function go(depth)
    local from = game.depth
    local coming = followers_near()
    torches.put_out(game) -- or it would be saved with the floor
    sight:clear_viewpoints()
    world.remove_body(game.player)
    local kept = {}
    for _, k in ipairs(held_with_floor) do
        kept[k] = game[k]
    end
    game.floors[from] = kept
    world.save(saved(from))
    game.depth = depth
    if world.load(saved(depth)) then
        for _, k in ipairs(held_with_floor) do
            game[k] = game.floors[depth][k]
        end
    else
        make_floor(depth)
    end
    light_floor(depth)
    local at = depth > from and game.up or game.stairs
    spawn_player(at.x, at.y)
    for i, c in ipairs(coming) do
        local id = world.spawn_character(at.x + (i % 2 == 1 and -1 or 1) * (6 + 4 * i), at.y,
            creatures.kinds[c.kind].def)
        game.creatures[id] = c
    end
    game.swing = nil
    game.broken = nil
    camera:flash({ r = 0, g = 0, b = 0 }, 0.6) -- the new floor comes up out of black
    local name = depth == 0 and "the first level" or ("floor " .. depth)
    game.message = "You go " .. (depth > from and "down" or "up") .. " to " .. name .. "."
end

-- "a murky potion" to "A murky potion", to start a sentence.
local function capital(s)
    return s:sub(1, 1):upper() .. s:sub(2)
end

-- A bottle broke at (x, y): seeing what it spilled identifies its kind (D4).
local function broke(item, x, y)
    sound.play("shatter", { x = x, y = y })
    game.broken = { x = x, y = y, potion = item.kind }
    if item.owner and item.by == game.player then
        people.charge(game, item) -- the shop's, thrown by the player (design 0018, D7)
    end
    local was = items.name(game, item)
    if items.learn(game, item) then
        game.message = capital(was) .. " was " .. item.kind .. "."
    else
        game.message = "A bottle of " .. item.kind .. " breaks."
    end
end

-- Uses the chosen item (D2): drinks a potion, reads a scroll. Either identifies it.
local function use()
    local item = game.pack[game.chosen]
    if not item then
        game.message = "Slot " .. game.chosen .. " is empty."
        return
    end
    if item.class == "amulet" then
        game.message = game.depth == 0 and "The amulet is yours." or "The amulet: carry it up to the first level."
        return
    elseif item.class == "torch" then
        game.message = "You hold the torch up. Carried, it lights your way; thrown, it lights where it lands."
        return
    end
    game.pack[game.chosen] = nil
    if item.owner then
        people.charge(game, item) -- used up, unpaid for (design 0018, D7)
    end
    local was = items.name(game, item)
    if item.class == "potion" then
        game.health = game.health - potions.drink(potions.kind(item.kind), game.stains)
        items.learn(game, item)
        game.message = "You drink " .. was .. ": " .. item.kind .. "."
    else
        items.learn(game, item)
        game.message = "You read " .. was .. ". "
            .. scrolls.read(item.kind, game, spawn_player, items, aim())
    end
end

local function throw()
    local item = game.pack[game.chosen]
    if not item then
        game.message = "Slot " .. game.chosen .. " is empty."
        return
    end
    game.pack[game.chosen] = nil
    if item.class == "potion" then
        potions.throw(game.bottles, item, game.player, aim())
    elseif item.class == "amulet" then
        amulet.throw(game.amulets, item, game.player, aim())
    elseif item.class == "torch" then
        torches.throw(game.torches, item, game.player, aim())
    else
        scrolls.throw(game.scrolls, item, game.player, aim())
    end
end

local function at_stairs()
    return stands_in(game.stairs_at)
end

local function at_way_up()
    return stands_in(game.up_at)
end

-- The pointer aims, and M shows the minds: a key for debugging, not an action.
function on_event(e)
    if e.type == "mouse_move" or e.type == "mouse_down" then
        game.pointer = { x = e.x, y = e.y }
    elseif e.type == "key_down" and e.key == "M" then
        game.show_minds = not game.show_minds
    end
end

-- Whether an action is down and wasn't held from the floor before.
local function held(name)
    if game.ignored[name] then
        game.ignored[name] = input.down(name) or nil
        return false
    end
    return input.down(name)
end

-- The player's actions at the start of a tick (design 0045, D4). False if the tick should
-- go no further: the run was started again, or the player went to another floor.
local function act()
    if input.pressed("restart") and (not alive() or game.won) then
        world.clear()
        new_run()
        return false
    end
    if not alive() or game.won then
        end_run()
    end
    if not alive() then
        return true
    end
    if input.pressed("talk") then
        game.message = people.talk(game)
    end
    if input.pressed("swing") then
        -- The swing's cut starts on its "hit" frame (on_animation).
        if not game.swing or game.swing.tick >= sword.ticks then
            game.aim = aim()
            world.animate(game.player, "attack")
        end
    end
    for slot = 1, items.slots do
        if input.pressed("slot_" .. slot) then
            game.chosen = slot
        end
    end
    if input.pressed("next") then
        game.chosen = game.chosen % items.slots + 1
    elseif input.pressed("previous") then
        game.chosen = (game.chosen - 2) % items.slots + 1
    end
    if input.pressed("pick_up") then
        game.message = items.pick_up(game, game.player)
    end
    if input.pressed("throw") then
        throw()
    end
    if input.pressed("use") then
        use()
    end
    if input.pressed("dive") and at_stairs() then
        game.ignored.dive = true -- or they would dive on arrival
        go(game.depth + 1)
        return false
    elseif input.pressed("climb") and at_way_up() then
        game.ignored.jump, game.ignored.climb = true, true -- or they would jump on arrival
        go(game.depth - 1)
        return false
    end
    return true
end

function on_hit(e)
    local item = potions.on_hit(game.bottles, e)
    if item then
        broke(item, e.x, e.y)
        -- A bottle that hits a creature: a grudge against who threw it (design 0018, D9).
        creatures.wrong(game, e.other, item.by)
    end
end

-- What the effects tell the game (design 0040, D6): a fire bolt hurts what it hits, and
-- a blast shakes the camera and is heard from far off (design 0044).
function on_effect(e)
    if e.type == "signal" and e.signal == "shake" then
        camera:shake(0.6)
        sound.play("explosion", { x = e.x, y = e.y, range = 700 })
    elseif e.type == "hit" and e.name == "fire_bolt" and e.body ~= 0 then
        creatures.hurt(game, e.body, 4, game.player)
    end
end

-- What the figures tell the game (design 0043, D8): the player's sword cuts from its swing's
-- "hit" frame, toward where it aimed when F was pressed; and a foot that lands is heard
-- (design 0044), the player's louder than the creatures'.
function on_animation(e)
    if e.type ~= "event" then
        return
    end
    local c = world.character(e.body)
    if e.event == "hit" and e.body == game.player and alive() then
        game.swing = sword.start(game.swing, game.aim or aim())
        sound.play("swing", { x = c.x, y = c.y })
    elseif e.event == "step" and c and c.on_ground then
        sound.play("step", { x = c.x, y = c.y, gain = e.body == game.player and 1 or 0.6,
                             range = 250 })
    end
end

-- What the player hears (design 0044): from where they are; the world muffled while they
-- are under water; and the music of a fight while a monster is after them, and for a while
-- after.
local fight_lingers = 300 -- ticks
local function hear(me)
    sound.listener(me.x, me.y)
    local under = me.submerged > 0.5
    if under ~= (game.under_water or false) then
        game.under_water = under
        sound.bus("effects", { low_pass = under and 600 or 20000 }, 0.3, "out")
    end
    for _, c in pairs(game.creatures or {}) do
        if c.foe == "player" then
            game.fought = world.tick()
        end
    end
    local fighting = game.fought and world.tick() - game.fought < fight_lingers
    local piece = fighting and "combat" or "dungeon"
    if piece ~= game.music then
        game.music = piece
        sound.music(piece, { fade = fighting and 0.5 or 3 })
    end
end

function on_tick()
    if not act() then
        return
    end
    if game.depth ~= 0 then
        floor.tick(game.floor)
    end
    if world.tick() % 10 == 0 then
        for _, b in ipairs(items.tidy(game)) do
            broke(b.item, b.x, b.y)
        end
    end
    creatures.tick(game)
    torches.update(game)
    local me = world.character(game.player)
    if not me then
        return
    end
    hear(me)
    sight.darkvision = sight_of_player.darkvision + sight_of_player.potion * game.stains.darkvision
    camera:look(look_of(game.depth, game.stains.darkvision))
    -- Back on the first level with the amulet, the run is won (design 0016, D1).
    if game.depth == 0 and not game.won and alive() and amulet.carried(game.pack) then
        game.won = world.tick() - game.started
        game.message = "You have brought the amulet out of the dungeon!"
    end

    game.health = math.max(0, game.health - stains.update(game.stains, me.touching))
    if not alive() then
        world.steer(game.player, 0, false, false)
        return
    end
    -- Burning, the player sets fire above their head: clear of it, or they would touch it.
    if game.stains.burning > 0 and world.tick() % 6 == 0 then
        local x, y = math.floor(me.x), math.floor(me.y) - 12
        if world.material_at(x, y) == "air" then
            world.spawn_circle(x, y, 0, "fire")
        end
    end

    -- A stick walks as far as it is pushed; a key, at full speed.
    local throttle = input.value("walk")
    if throttle ~= 0 then
        game.facing = throttle > 0 and 1 or -1
    end
    -- Down dives, held, away from the stairs (design 0014, D2); in the air it does nothing.
    world.steer(game.player, throttle, held("jump"), held("dive") and not at_stairs())
    -- The sword hurts a creature once a swing (design 0013, D5), and it holds a grudge
    -- (design 0018, D9).
    for _, id in ipairs(sword.update(game.swing, game.player)) do
        game.swing.hurt = game.swing.hurt or {}
        if not game.swing.hurt[id] then
            game.swing.hurt[id] = true
            monsters.hurt(game, id, monsters.sword, game.player)
        end
    end
end

-- The creatures' minds (design 0017, D8): each one's kind, side, goal, plan and running
-- state, its foe and its leader (design 0018).
local function show_minds()
    ui.window("Minds", 10, 300)
    local ids = {}
    for id in pairs(game.creatures) do
        ids[#ids + 1] = id
    end
    table.sort(ids)
    if #ids == 0 then
        ui.text("No one on this floor.")
    end
    for _, id in ipairs(ids) do
        local m = game.creatures[id]
        local line = id .. " " .. m.kind .. " (" .. m.side .. "): " .. m.state
        if m.foe then
            line = line .. ", after " .. tostring(m.foe)
        end
        if m.leader then
            line = line .. (m.waiting and ", waiting for " or ", following ") .. tostring(m.leader)
        end
        if m.state == "awake" then
            line = line .. ", " .. (m.goal or "no goal") .. " by " .. table.concat(m.plan or {}, ", ")
                .. " (" .. table.concat(m.path or {}, "/") .. ")"
        end
        if m.pack and #m.pack > 0 then
            line = line .. ", carrying " .. #m.pack
        end
        ui.text(line)
    end
end

-- The HUD (design 0009, D6).
function on_ui()
    if game.show_minds then
        show_minds()
    end
    ui.window("You", 10, 10)
    ui.text((game.depth == 0 and "The first level" or ("Floor " .. game.depth))
        .. ", run " .. game.run)
    ui.bar("Health", game.health / 100)
    local on = stains.on(game.stains)
    ui.text(#on > 0 and ("Stains: " .. table.concat(on, ", ")) or "Stains: none")
    local owed = game.floor and game.floor.shop and people.owed(game, game.floor.shop.keeper) or 0
    ui.text("Gold: " .. game.gold .. (owed > 0 and (", owing " .. owed) or ""))
    for slot = 1, items.slots do
        local item = game.pack[slot]
        if item or slot == game.chosen then
            ui.text((slot == game.chosen and "> " or "  ") .. slot .. " "
                .. (item and items.name(game, item) or "(empty)")
                .. (item and item.owner and (", unpaid, " .. item.price .. " gold") or ""))
        end
    end
    ui.text("1-9 choose, G picks up, E uses, Q throws, T talks")
    if game.message then
        ui.text(game.message)
    end
    if at_stairs() then
        ui.text("Stairs down: press Down or S.")
    end
    if at_way_up() then
        ui.text("Stairs up: press Up or W.")
    end
    if game.won then
        ui.text("You won, in " .. game.won .. " ticks. Press R for the next run.")
    elseif not alive() then
        ui.text("You died. Press R to start again.")
    end
end
