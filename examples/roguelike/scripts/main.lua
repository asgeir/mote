-- The roguelike: its first level, and a player who walks, jumps and swims (design 0008),
-- is stained by what they touch, swings a sword, and drinks and throws potions (design
-- 0009), goes down the dungeon's floors (design 0011), and finds items (design 0012)
-- and monsters (design 0013) there. They dive, and the fountains have drains (design
-- 0014). The amulet lies on floor 5, guarded by a goblin chief: carried back up to the
-- first level, it is a deed (design 0054, D2, D4). The floors are kept as the player left them, and the stairs go up (design 0016).
-- There are people too (design 0018): a lost adventurer who follows, and shops. Below
-- the first level the floors are dark (design 0020): the player sees what is lit, and a
-- little way in the dark; torches light the way, carried or thrown.
--
-- The dungeons are places in a world (design 0049): a map made from the world's seed, a
-- camp to start from, travel a tile at a time, and three dungeons, kept from one
-- adventurer to the next. A world lives in a folder of its own, written at each change
-- of place and at quit; several may be kept.
--
-- Settlements (design 0050) give the adventurer a home and a guild's jobs. Each
-- adventurer has a name, and the world keeps a history of what they did (design 0051):
-- a dead one's remains and pack lie where they fell. A run ends when the adventurer dies,
-- or retires at a guild, with a title from their reputation: the worth of the deeds a
-- guild has recorded (design 0054).
--
--   On the screens before play: left and right choose, E takes the choice
--   On the map: the arrows or A, D, W and S travel; E, on a dungeon's tile, enters it,
--      and on the temple's climbs it (design 0052): at its shrine, E chooses a blessing;
--      on the lost city's enters it at its edge (design 0071), to cross to its sanctum;
--      on the necromancer's tower's climbs it (design 0072), to slay him at its top
--
--   A and D, or the arrows: walk left and right
--   Space, W or Up: jump; in liquid, swim up; held in the air, rise on the guild's
--      amulet while its meter lasts (design 0053)
--   F: swing the sword toward the pointer
--   1 to 9: choose a slot of the pack; G: pick up the item nearest
--   E: use the chosen item (drink a potion, read a scroll); Q: throw it at the pointer
--   Down or S, at the stairs: go down; elsewhere, in liquid, dive (design 0014)
--   Up or W, at the archway where a floor starts: go up; on the first level, out to the map
--   R, once dead or retired: the next adventurer, from a camp
--   T: talk to the person nearest: ask an adventurer to follow or wait, pay a
--      shopkeeper, or sell it what you put down in its shop (design 0018)
--   M: show or hide the creatures' minds: each one's goal and plan (design 0017)
--
-- Quitting writes where the party is to the world's folder, and the next start goes on
-- from there (design 0049, D8). A death or retiring ends the adventurer, not the world.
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
local map = require("map")
local worlds = require("worlds")
local settlement = require("settlement")
local days = require("days")
local guild = require("guild")
local gear = require("gear")
local history = require("history")
local random = require("random")
local temple = require("temple")
local city = require("city")
local tower = require("tower")
local magic = require("magic")

-- The necromancer slain (design 0072, D7): set below, where the world's helpers are.
local slay_necromancer

-- A death counts toward a dungeon's threat and the guild's jobs (design 0050), and a
-- chief's is a deed (design 0054, D4).
creatures.on_die = function(g, _, c)
    guild.died(g, c)
    if c.kind == "chief" and keep.world and g.run then
        -- A dungeon's, or the lost city's, which names its place (design 0071, D6).
        local place = c.place or ("dungeon " .. (c.dungeon or g.dungeon))
        local said = "slew the goblin chief of " .. place
        history.add(keep.world, { kind = "slew", run = g.run, who = g.name,
                                  place = place,
                                  worth = monsters.chief_worth * math.max(c.threat or 1, 1), said = said,
                                  text = g.name .. " " .. said .. ", when its threat was " .. (c.threat or 1) .. "." })
    elseif c.kind == "necromancer" and keep.world then
        slay_necromancer(g)
    end
end

-- The game's state, for the scripts, and for agents through Sonde's lua.run. It lives in
-- keep, so a reload keeps it (design 0010): the adventurer, their health and stains, and
-- the bottles in flight, and where they are. The places they left are in the world's
-- folder, with what of each lives in Lua (design 0049).
keep.game = keep.game or {}
game = keep.game

local player = {
    material = "flesh",
    width = 6,
    height = 16,
    step = 4,
    figure = "player", -- figures/player.lua (design 0043)
    -- The guild's amulet of membership lifts its wearer (design 0053, D5).
    levitate_speed = 40,
}
creatures.player = player

-- The amulet's lift (design 0053, D3): a meter from 0 to 1, which rising drains in two
-- seconds and the ground fills again in one.
local lift_drain = 1 / (2 * 60)
local lift_fill = 1 / 60

-- What the player can do (design 0045), by keyboard and mouse or by a gamepad. The keys
-- are those the game had before actions; a pad's buttons are named by place: south is
-- Xbox's A and PlayStation's cross.
local actions = {
    -- Attacks on the mouse's buttons and the pad's triggers and shoulders, so that the hand
    -- or thumb that aims stays on the aim, and the player can strike while getting away
    -- (design 0058, D1, D2).
    walk = { axis = true, bind = { "key:A-", "key:D", "key:Left-", "key:Right", "pad:left_x" } },
    jump = { bind = { "key:Space", "key:W", "key:Up", "pad:south", "pad:left_shoulder" } },
    climb = { bind = { "key:W", "key:Up", "pad:left_y-" }, dead_zone = 0.5 }, -- the way up
    dive = { bind = { "key:S", "key:Down", "pad:left_y+" }, dead_zone = 0.5 }, -- and stairs
    swing = { bind = { "key:F", "mouse:left", "pad:right_trigger" }, dead_zone = 0.5 },
    throw = { bind = { "key:Q", "pad:right_shoulder" } }, -- held, it shows the arc (D8)
    use = { bind = { "key:E", "pad:north" } },
    pick_up = { bind = { "key:G", "pad:east" } },
    talk = { bind = { "key:T", "pad:dpad_up" } },
    next = { bind = { "pad:dpad_right" } },
    previous = { bind = { "pad:dpad_left" } },
    restart = { bind = { "key:R", "pad:start" } },
    -- The tome (design 0057, D10): cast the open page toward the pointer, and turn the page.
    cast = { bind = { "key:C", "mouse:right", "pad:left_trigger" }, dead_zone = 0.5 },
    page = { bind = { "key:X", "pad:dpad_down" } },
    -- A tile a step on the map, and a choice on the screens before play (design 0049): a
    -- button each way, so a tap is a step.
    west = { bind = { "key:A", "key:Left", "pad:dpad_left", "pad:left_x-" }, dead_zone = 0.5 },
    east = { bind = { "key:D", "key:Right", "pad:dpad_right", "pad:left_x+" }, dead_zone = 0.5 },
    north = { bind = { "key:W", "key:Up", "pad:dpad_up", "pad:left_y-" }, dead_zone = 0.5 },
    south = { bind = { "key:S", "key:Down", "pad:dpad_down", "pad:left_y+" }, dead_zone = 0.5 },
    aim_x = { axis = true, bind = { "pad:right_x" }, dead_zone = 0.3 },
    aim_y = { axis = true, bind = { "pad:right_y" }, dead_zone = 0.3 },
    -- The whole place on the minimap, while held (design 0078, D7).
    map = { bind = { "key:Tab", "pad:back" } },
}
for slot = 1, items.slots do
    actions["slot_" .. slot] = { bind = { "key:" .. slot } }
end
input.define(actions)
minimap.marker = torches.light.colour -- the player's dot, the colour of their light

-- The minimap (design 0078, D7): the corner in a place, the whole place while `map` is
-- held, and none on the world map, which is a map already, nor on the screens before play.
local function show_minimap()
    if keep.screen or not keep.world or game.at == "map" then
        minimap.shown = "hidden"
    elseif input.down("map") then
        minimap.shown = "whole"
    else
        minimap.shown = "corner"
    end
end

-- What isn't in the world: health, stains, the pack, input. The pack starts with a
-- labelled potion of each of the first kinds (design 0012, D7).
local function fresh()
    game.ignored = {} -- actions held from one floor to the next, ignored until let go
    game.health = 100
    game.lift = 1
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
    game.gear = {} -- the weapons, armour and cloaks lying in the world, by id (design 0055)
    -- What is worn (design 0055, D1): every adventurer sets out with a sword (D9).
    game.worn = { weapon = gear.starting_sword() }
    game.wearing = { burning = 0, acid = 0 } -- the ticks toward the next level of wear (D7)
    -- The tome, outside the pack, with a bolt of fire; the runes known; full mana (design
    -- 0057, D1, D2, D5).
    game.tome = magic.new_tome()
    game.runes = magic.new_runes()
    game.mana = magic.mana
    game.tablets = {} -- the tablets that teach runes, by id (D6)
    game.held_light, game.held_light_on = nil, nil
    game.gold = 50
    game.facing = 1
    game.swing = nil
    game.broken = nil -- where the last bottle broke, and its potion
    game.message = nil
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
local sight_of_player = { darkvision = 12, potion = 48, range = math.ceil(math.sqrt(160 ^ 2 + 96 ^ 2)) + 4,
                          blessed = 36 } -- the temple's blessing of darkvision (design 0052, D5)
-- The first level is outdoors on an overcast day (design 0021, D3): lit, but not so
-- brightly that the brazier's fire can't light it more, and what is out of the player's
-- view there is drawn dimmed, not hidden (D7). The dungeon is dark, and out of view is
-- as remembered.
local daylight = { r = 0.6, g = 0.6, b = 0.6 }
local blight_light = { r = 0.46, g = 0.44, b = 0.5 } -- daylight under the blight (design 0072)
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

-- What aims (design 0058, D4): the right stick while it is pushed; else the pointer, if
-- the mouse moved since the stick was last pushed; else nothing, and the player faces.
local function aiming_with()
    if input.value("aim_x") ~= 0 or input.value("aim_y") ~= 0 then
        keep.aim_with = "stick"
    elseif keep.mouse_moved then
        keep.aim_with = "mouse"
    end
    keep.mouse_moved = nil
    if keep.aim_with == "stick" and input.value("aim_x") == 0 and input.value("aim_y") == 0 then
        return nil
    end
    if keep.aim_with == "mouse" and not input.pointer() then
        return nil
    end
    return keep.aim_with
end

-- Where the player aims, as an angle (y downwards), from the torso's middle, where the
-- hand reaches from (D5).
local function aim()
    local with = keep.aiming
    if with == "stick" then
        return math.atan2(input.value("aim_y"), input.value("aim_x"))
    end
    local me = world.character(game.player)
    local at = input.pointer()
    if with == "mouse" and me and at then
        return math.atan2(at.y - (me.y - 1), at.x - me.x)
    end
    return game.facing > 0 and 0 or math.pi
end

local function alive()
    return game.health > 0
end

-- At a cell, the middle of the feet: a place to stand, or a character's feet_x and feet_y.
local function spawn_player(x, y)
    game.player = world.spawn_character(x, y, player)
    -- Every place the player is put was a place to stand: a floor's mark, the stairs, or
    -- where they stood before (design 0056).
    assert(game.player ~= 0, "no room for the player")
    gear.dress(game) -- in what they wear (design 0055, D8)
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
            creatures.forget(game, id)
            world.remove_body(id)
            c.foe, c.seen, c.target, c.plan, c.path, c.goal = nil, nil, nil, nil, nil, nil
            c.grudges = { player = c.grudges.player }
            out[#out + 1] = c
        end
    end
    return out
end

-- The world (design 0049). The world in play is keep.world: its folder, its map and its
-- index. keep.screen is the screen shown before play, "worlds" or "camps", or nil while
-- playing; keep.choice is the entry chosen on it. The adventurer is `game`, on the map
-- (game.at == "map", at game.tile) or in a dungeon's floor (game.at is its place's name).

-- What of the floor in play lives in Lua: kept with its world when the player leaves it.
local held_with_floor = { "floor", "stairs", "up", "stairs_at", "up_at", "door", "bottles", "scrolls",
    "amulets", "coins", "torches", "gear", "creatures", "shrine", "shrine_at", "tablets", "sanctum",
    "sanctum_at" }

-- A tablet of stone that teaches the rune drawn for the place `key` of the world `seed`
-- (design 0057, D6), standing with its foot's middle at (x, y).
local tablet_shape = { "sss", "sss", "sss", "sss", "sss" }
-- It stands on the nearest floor at least `from` cells to either side of (x, y), the feet
-- of what it stands by, with room above for it; or not at all.
-- With `others`, the keys of other places, its rune is one none of them teaches, if any
-- is left (design 0071, D6).
local function place_tablet(seed, key, x, y, from, others)
    x, y = math.floor(x), math.floor(y)
    local function fits(cx)
        for dx = -1, 1 do
            if world.material_at(cx + dx, y) == "air" then
                return false
            end
            for dy = 1, #tablet_shape + 1 do
                if world.material_at(cx + dx, y - dy) ~= "air" then
                    return false
                end
            end
        end
        return true
    end
    local at
    for d = from, from + 40 do
        for _, side in ipairs({ 1, -1 }) do
            if not at and fits(x + side * d) then
                at = x + side * d
            end
        end
    end
    if not at then
        return 0
    end
    local id = world.spawn_body(at - 1, y - #tablet_shape, tablet_shape, { s = "stone" })
    if id ~= 0 then
        game.tablets[id] = { rune = magic.place_rune(seed, key, others) }
    end
    return id
end

local floor_chunks = { x = 10, y = 6 } -- every floor's size, as before (design 0011)
local white = { r = 1, g = 1, b = 1 }

local function here()
    return keep.world
end

local function place_name(dungeon, depth)
    return "dungeon " .. dungeon .. " floor " .. depth
end

local function dungeon_place(number)
    for _, p in ipairs(here().map.places) do
        if p.kind == "dungeon" and p.number == number then
            return p
        end
    end
end

-- The settlements, which are where an adventurer starts (design 0050, D2).
local function camps()
    local out = {}
    for _, p in ipairs(here().map.places) do
        if p.kind == "settlement" then
            out[#out + 1] = p
        end
    end
    return out
end

local function settlement_place(number)
    return camps()[number]
end

local function temple_place(number)
    for _, p in ipairs(here().map.places) do
        if p.kind == "temple" and p.number == number then
            return p
        end
    end
end

local function city_place(number)
    for _, p in ipairs(here().map.places) do
        if p.kind == "city" and p.number == number then
            return p
        end
    end
end

local function tower_place(number)
    for _, p in ipairs(here().map.places) do
        if p.kind == "tower" and p.number == number then
            return p
        end
    end
end

-- Whether the necromancer's blight has the map's tile (design 0072, D5).
local function blighted_tile(x, y)
    local t = here().index.tower
    return t ~= nil and t.blight[map.index(x, y)] ~= nil
end

-- What a settlement is, as the screens and the HUD say it: "Ashford, a meadow village".
local function settlement_words(p)
    return p.name .. ", " .. map.camps[p.land].name
end

-- The day's step, whenever the clock moves (design 0050, D4).
local function tick_days()
    local w = here()
    -- The adventurer's reputation ends the tower's grace (design 0072, D5).
    local renown = (game.run and not game.over) and history.reputation(w.history, game.run) or 0
    days.catch_up(w.index, function(line)
        history.add(w, line)
    end, renown)
end

-- The adventurer's name (design 0051, D1): from the world's seed and their number, and
-- their home, "Ada of Oakmere".
local function name_of(index, run, home)
    local r = random.new(index.seed, 0x51000 + run)
    return r:pick(settlement.givens) .. " of " .. home
end

-- A place found (design 0047): marked in the index, and, the first time, a line of the
-- history.
local function discover(key, words)
    local w = here()
    if w.index.found[key] then
        return
    end
    w.index.found[key] = true
    history.add(w, { kind = "found", run = game.run, who = game.name, place = key,
                     text = game.name .. " found " .. words .. "." })
end

-- What of the adventurer goes in the index (D8): the game table, without what belongs to
-- the place they are in, which goes with the place.
local function adventurer()
    local out = {}
    for k, v in pairs(game) do
        out[k] = v
    end
    for _, k in ipairs(held_with_floor) do
        out[k] = nil
    end
    out.player = nil
    return out
end

-- A floor not seen before, made in the cleared world (design 0011, D4). Floor 0 is the
-- first level, outdoors, whose way up leads out to the map (design 0049, D10).
local function make_floor(depth)
    world.clear(floor_chunks.x, floor_chunks.y)
    game.bottles, game.scrolls, game.amulets, game.coins, game.creatures = {}, {}, {}, {}, {}
    game.torches, game.gear, game.tablets = {}, {}, {}
    if depth == 0 then
        level.build()
        world.set_ambient(daylight)
        game.floor = nil
        game.stairs = level.stairs
        game.up = level.start
        game.door = level.door.id
        mark_stairs()
        return
    end
    world.set_ambient({ r = 0, g = 0, b = 0 }) -- the dungeon is dark (design 0020)
    game.floor = floor.make(depth, game.seed, depth == amulet.depth)
    game.stairs = game.floor.stairs
    game.up = game.floor.start
    mark_stairs()
    game.door = nil
    -- The dungeon's threat is felt on a floor made now: it is drawn as one half the
    -- threat deeper (design 0054, D3, D5).
    local d = here().index.dungeons[game.dungeon]
    local threat = d and d.threat or 0
    local level = depth + math.floor(threat / 2)
    items.place(game, game.floor.items, game.seed, depth, level)
    if game.floor.amulet then
        local item = {}
        for k, v in pairs(amulet.item) do
            item[k] = v
        end
        item.dungeon = game.dungeon
        amulet.spawn(game.amulets, item, game.floor.amulet.x, game.floor.amulet.y)
        monsters.place_chief(game, game.floor, game.dungeon, threat, level)
        -- A tablet beside the amulet: a rune to learn (design 0057, D6).
        place_tablet(here().index.seed, 100 + game.dungeon, game.floor.amulet.x, game.floor.amulet.y, 8)
    end
    local taken = people.place(game, game.floor, game.seed, depth)
    monsters.place(game, game.floor.monsters, game.seed, depth, game.floor.start, taken, level)
end

-- The party on the map (D1): its marker drawn on its tile, what it sees from there, and
-- the camera on it.
local map_sight = 24 -- cells, through anything
local function mark_party()
    map.draw_tile(here().map, game.tile.x, game.tile.y, true, blighted_tile(game.tile.x, game.tile.y))
    local x, y = map.cell(game.tile.x, game.tile.y)
    sight:clear_viewpoints()
    sight:viewpoint({ x = x, y = y, radius = map_sight, through_walls = true })
    camera.follow = { x = x, y = y }
end

-- The blight as it is today (design 0072, D5): every tile it can reach, blighted or not,
-- as the map's drawing may be from another day; the party's marker on its own.
local function draw_blight()
    local t, tower = here().map, here().index.tower
    for _, i in ipairs(tower and tower.tiles or {}) do
        local x, y = (i - 1) % t.width, math.floor((i - 1) / t.width)
        local party = game.tile ~= nil and game.tile.x == x and game.tile.y == y
        map.draw_tile(t, x, y, party and game.at == "map", tower.blight[i] ~= nil)
    end
end

-- The map read into the world, the party on it at game.tile.
local function draw_temples()
    local t = here().map
    for _, p in ipairs(t.places) do
        -- A world made before design 0052, 0071 or 0072 has it only in memory.
        if p.kind == "temple" or p.kind == "city" or p.kind == "tower" then
            map.draw_tile(t, p.x, p.y)
        end
    end
    draw_blight()
end

local function show_map()
    assert(worlds.enter(here(), "map"))
    draw_temples()
    game.at, game.depth, game.player = "map", nil, nil
    world.set_ambient(white)
    sight.follow = nil
    sight.outside = "remembered"
    camera:fit(320, 192)
    camera.offset = { x = 0, y = 0 }
    camera.lead = 0
    camera.dead_zone = { width = 0, height = 0 }
    camera:look(look_of(0, 0))
    mark_party()
    camera:snap()
    keep.held = -math.huge -- a key held on arrival, as W out of a dungeon, until let go
end

-- Where the party is, written as a place left (D8), and the index after it, with `to`,
-- where the party goes ({ at, x, y }), and the adventurer; with no `to`, the adventurer's
-- run is over and the index has none.
local function leave_here(to)
    local w = here()
    local kept
    if game.at == "map" then
        map.draw_tile(w.map, game.tile.x, game.tile.y, false, blighted_tile(game.tile.x, game.tile.y))
    else
        torches.put_out(game) -- or it would be saved with the floor
        sight:clear_viewpoints()
        if game.player then
            world.remove_body(game.player)
            game.player = nil
        end
        kept = {}
        for _, k in ipairs(held_with_floor) do
            kept[k] = game[k]
        end
    end
    w.index.party = to
    w.index.adventurer = to and adventurer() or nil
    assert(worlds.leave(w, game.at, kept))
end

-- The followers who came along, beside the player at `at`; and the new place comes up out
-- of black.
local function bring_followers(at)
    for i, c in ipairs(game.following or {}) do
        local id = world.spawn_character(at.x + (i % 2 == 1 and -1 or 1) * (6 + 4 * i), at.y,
            creatures.kinds[c.kind].def)
        if id ~= 0 then
            game.creatures[id] = c
        end
    end
    game.following = nil
    game.swing = nil
    game.broken = nil
    camera:flash({ r = 0, g = 0, b = 0 }, 0.6)
end

-- To the floor at `depth` of game.dungeon: read as it was left, or made if it is new. The
-- player comes out at `spot`, or by `way`: down, at its way up; up, at its stairs down;
-- in from the map, at the first level's start. The followers come too.
local function arrive(depth, way, spot)
    local w = here()
    local name = place_name(game.dungeon, depth)
    game.depth, game.settlement, game.temple, game.city, game.tower = depth, nil, nil, nil, nil
    game.at = name -- before the floor is made: its shop's goods are known by it
    game.seed = w.index.seed + game.dungeon * 1000003 -- the dungeon's floors (D10)
    local kept = worlds.enter(w, name)
    if kept then
        for _, k in ipairs(held_with_floor) do
            game[k] = kept[k]
        end
        game.gear = game.gear or {} -- a floor kept before design 0055
        if not game.tablets then -- or design 0057: the amulet's floor gets its tablet now
            game.tablets = {}
            if game.floor and game.floor.amulet then
                place_tablet(w.index.seed, 100 + game.dungeon, game.floor.amulet.x, game.floor.amulet.y, 8)
            end
        end
        world.set_ambient(depth == 0 and daylight or { r = 0, g = 0, b = 0 })
    else
        make_floor(depth)
    end
    guild.place(game, game.dungeon, depth) -- what the guild's jobs lost here (design 0050)
    light_floor(depth)
    local at = spot or (way == "up" and game.stairs or game.up)
    spawn_player(at.x, at.y)
    bring_followers(at)
end

-- To the floor at `depth`, up or down the stairs (design 0016, D2, D3), or out of the
-- dungeon to the map from the first level (design 0049, D10). The floor left is written
-- to the world's folder, without the player, who keeps their health, stains and pack.
local function go(depth)
    local from = game.depth
    game.following = followers_near()
    if depth < 0 then
        local d = dungeon_place(game.dungeon)
        game.tile = { x = d.x, y = d.y }
        leave_here({ at = "map", x = d.x, y = d.y })
        game.dungeon = nil
        show_map()
        game.message = "You come out of " .. d.name .. "."
        return
    end
    leave_here({ at = place_name(game.dungeon, depth) })
    arrive(depth, depth > from and "down" or "up")
    local name = depth == 0 and "the first level" or ("floor " .. depth)
    game.message = "You go " .. (depth > from and "down" or "up") .. " to " .. name .. "."
end

-- Into a dungeon from its tile on the map, at its first level.
local function enter_dungeon(number)
    game.dungeon = number
    leave_here({ at = place_name(number, 0) })
    arrive(0, "down")
    discover(dungeon_place(number).name, dungeon_place(number).name)
    game.message = "You enter dungeon " .. number .. "."
end

-- Into the settlement `number` (design 0050, D1): read as it was left, or made from the
-- world's seed; its people made to agree with its summary (D8). The player comes in at
-- `spot`, or by the guild hall when they start there, or at the road's end.
local function arrive_settlement(number, spot, at_guild)
    local w = here()
    local s = w.index.settlements[number]
    local name = "settlement " .. number
    game.at, game.settlement, game.dungeon, game.depth, game.temple = name, number, nil, nil, nil
    game.city, game.tower = nil, nil
    local kept = worlds.enter(w, name)
    if kept then
        for _, k in ipairs(held_with_floor) do
            game[k] = kept[k]
        end
        game.gear = game.gear or {} -- a settlement kept before design 0055
        game.tablets = game.tablets or {} -- or design 0057
        world.set_ambient(daylight)
    else
        game.bottles, game.scrolls, game.amulets, game.coins, game.creatures = {}, {}, {}, {}, {}
        game.torches, game.gear, game.tablets = {}, {}, {}
        game.floor = settlement.make(w.index.seed, number, s)
        game.stairs, game.up, game.door = nil, nil, nil
        mark_stairs()
        settlement.populate(game, game.floor, s, w.index.seed, number)
    end
    light_floor(0) -- outdoors, as the first level
    if days.blighted(w.index, number) then -- a greyer day (design 0072, D6)
        world.set_ambient(blight_light)
    end
    settlement.backdrops()
    settlement.agree(game, game.floor, s, w.index.seed, number)
    local at = spot or (at_guild and game.floor.start)
        or { x = settlement.edge + 12, y = settlement.ground }
    spawn_player(at.x, at.y)
    bring_followers(at)
    guild.arrive(game, number)
end

local function enter_settlement(number, at_guild)
    local p = settlement_place(number)
    leave_here({ at = "settlement " .. number })
    arrive_settlement(number, nil, at_guild)
    here().index.found[p.name] = true
    game.message = "You come to " .. p.name .. ". The guildmaster has work; the road at either "
        .. "end leads out."
end

-- Out along the road at either end of the street, to the settlement's tile on the map.
local function leave_settlement()
    local p = settlement_place(game.settlement)
    game.following = followers_near()
    game.tile = { x = p.x, y = p.y }
    leave_here({ at = "map", x = p.x, y = p.y })
    game.settlement = nil
    keep.board = nil
    show_map()
    game.message = "You leave " .. p.name .. "."
end

-- The temple (design 0052): read as it was left, or made from the world's seed. The
-- player comes in at `spot`, or at its foot, the way out.
local function temple_light()
    local me = world.character(game.player)
    local outdoors = me ~= nil and me.y >= game.floor.flank
    world.set_ambient(outdoors and daylight or { r = 0, g = 0, b = 0 })
    light_floor(outdoors and 0 or temple.threat)
    return outdoors
end

local function arrive_temple(number, spot)
    local w = here()
    local name = "temple " .. number
    game.at, game.temple, game.dungeon, game.depth, game.settlement = name, number, nil, nil, nil
    game.city, game.tower = nil, nil
    game.seed = w.index.seed + temple.stream + number
    local kept = worlds.enter(w, name)
    if kept then
        for _, k in ipairs(held_with_floor) do
            game[k] = kept[k]
        end
        game.gear = game.gear or {} -- a temple kept before design 0055
        if not game.tablets then -- or design 0057: its shrine gets its tablet now
            game.tablets = {}
            place_tablet(w.index.seed, 200 + number, game.shrine.x, game.shrine.y, items.reach + 8)
        end
    else
        game.bottles, game.scrolls, game.amulets, game.coins, game.creatures = {}, {}, {}, {}, {}
        game.torches, game.gear, game.tablets = {}, {}, {}
        game.floor = temple.make(game.seed, temple.setting(temple_place(number)))
        game.stairs, game.door = nil, nil
        game.up, game.shrine = game.floor.start, game.floor.shrine
        mark_stairs()
        game.shrine_at = world.add_trigger(floor.stairs_area(game.shrine))
        -- A tablet beside the shrine, out of its reach, so that E at each does its own
        -- thing: a rune to learn (design 0057, D6).
        place_tablet(here().index.seed, 200 + number, game.shrine.x, game.shrine.y, items.reach + 8)
        items.place(game, game.floor.items, game.seed, temple.threat)
        monsters.place(game, game.floor.monsters, game.seed, temple.threat, game.floor.start)
    end
    -- The sky over the flank, outdoors at the temple's foot.
    local flank = game.floor.flank
    keep.vents = {}
    world.set_backdrops({
        { image = "backdrops/sky.png", scroll = { x = 0, y = 1 }, at = { y = flank - 80 },
          texel = 4, area = { x0 = 0, y0 = flank, x1 = world.width() - 1, y1 = world.height() - 1 },
          tint = { r = 1.6, g = 1.6, b = 1.6 } },
        { image = "backdrops/mountains.png", scroll = { x = 0.3, y = 1 }, at = { y = flank + 8 },
          texel = 2, area = { x0 = 0, y0 = flank, x1 = world.width() - 1, y1 = world.height() - 1 },
          tint = { r = 1.5, g = 1.5, b = 1.5 } },
    })
    local at = spot or game.up
    spawn_player(at.x, at.y)
    temple_light()
    bring_followers(at)
end

local function enter_temple(number)
    local p = temple_place(number)
    leave_here({ at = "temple " .. number })
    arrive_temple(number)
    discover(p.name, p.name)
    game.message = "You stand at the foot of " .. p.name .. ". Its shrine is at the top: hold "
        .. "Jump in the air to rise on the guild's amulet."
end

local function leave_temple()
    local p = temple_place(game.temple)
    game.following = followers_near()
    game.tile = { x = p.x, y = p.y }
    leave_here({ at = "map", x = p.x, y = p.y })
    game.temple = nil
    keep.shrine = nil
    show_map()
    game.message = "You come down from " .. p.name .. "."
end

-- Blessed at the shrine (D5): for the rest of the adventurer's life, and once (D7).
local function bless(key)
    local w = here()
    if game.blessing then
        return "You are blessed already."
    end
    game.blessing = key
    w.index.temples = w.index.temples or {}
    local kept = w.index.temples[game.temple] or { blessed = {} }
    w.index.temples[game.temple] = kept
    kept.blessed[game.run] = true
    local place = temple_place(game.temple).name
    history.add(w, { kind = "blessed", run = game.run, who = game.name, place = place,
                     worth = temple.worth, said = "climbed to " .. place .. " and was blessed",
                     text = game.name .. " climbed to " .. place .. " and was blessed: "
                         .. temple.said(key) .. "." })
    keep.shrine = nil
    return "You are blessed: " .. temple.said(key) .. "."
end

-- The lost city (design 0071): read as it was left, or made from the world's seed. The
-- player comes in at `spot`, or at its edge, the way out. Under the canopy it is a green
-- daylight; in the ruins below, dark.
local canopy_light = { r = 0.48, g = 0.6, b = 0.44 } -- a little under the first level's
local function city_light()
    local me = world.character(game.player)
    local outdoors = me ~= nil and me.y < game.floor.canopy
    world.set_ambient(outdoors and canopy_light or { r = 0, g = 0, b = 0 })
    light_floor(outdoors and 0 or city.threat)
    return outdoors
end

-- The places whose runes the city's tablet doesn't teach, if it can help it (D6): the
-- dungeons' and the temple's, by their keys.
local function taught_elsewhere()
    local keys = {}
    for _, p in ipairs(here().map.places) do
        if p.kind == "dungeon" then
            keys[#keys + 1] = 100 + p.number
        elseif p.kind == "temple" then
            keys[#keys + 1] = 200 + p.number
        end
    end
    return keys
end

-- The sanctum's holders and hoard (D5, D6): the chief asleep at its mark, with its gold
-- and a piece of gear, as a dungeon's of threat 3; and the vault, an item drawn at the
-- vault's level at each of its marks, and gold at the first, twice a chief's.
local function fill_sanctum(number)
    local info = game.floor
    if info.chief then
        local id = monsters.spawn(game, "chief", info.chief.x, info.chief.y)
        if id then
            local c = game.creatures[id]
            c.health = 60 + 10 * city.threat
            c.gold = 20 + 5 * city.threat
            c.pack = c.pack or {}
            c.pack[#c.pack + 1] = gear.draw(random.new(game.seed, 0x55000 + 300 + number),
                city.vault_level + 2)
            c.threat, c.place = city.threat, city_place(number).name
        end
    end
    local r = random.new(game.seed, city.stream + 0x20000)
    for i, m in ipairs(info.vault) do
        items.spawn(game, items.draw(r, r:next(), city.vault_level), m.x, m.y)
        if i == 1 then
            items.spawn(game, { class = "gold", amount = 2 * (20 + 5 * city.threat) }, m.x + 4, m.y)
        end
    end
end

local function arrive_city(number, spot)
    local w = here()
    local name = "city " .. number
    game.at, game.city, game.dungeon, game.depth, game.settlement = name, number, nil, nil, nil
    game.temple, game.tower = nil, nil
    game.seed = w.index.seed + city.stream + number
    local kept = worlds.enter(w, name)
    if kept then
        for _, k in ipairs(held_with_floor) do
            game[k] = kept[k]
        end
    else
        game.bottles, game.scrolls, game.amulets, game.coins, game.creatures = {}, {}, {}, {}, {}
        game.torches, game.gear, game.tablets = {}, {}, {}
        game.floor = city.make(game.seed)
        game.stairs, game.door, game.shrine = nil, nil, nil
        game.up, game.sanctum = game.floor.start, game.floor.sanctum
        mark_stairs()
        game.sanctum_at = world.add_trigger(floor.stairs_area(game.sanctum))
        -- A tablet beside the sanctum, out of reach of the vault's nearest: a rune to
        -- learn (design 0057, D6), one the world's other places don't teach (D6).
        place_tablet(w.index.seed, 300 + number, game.sanctum.x, game.sanctum.y, items.reach + 8,
            taught_elsewhere())
        items.place(game, game.floor.items, game.seed, city.threat)
        monsters.place(game, game.floor.monsters, game.seed, city.threat, game.floor.start)
        fill_sanctum(number)
    end
    -- The trees under the canopy, outdoors at the city's edge.
    local canopy = game.floor.canopy
    world.set_backdrops({
        { image = "backdrops/jungle.png", scroll = { x = 0.4, y = 1 }, at = { y = 0 },
          texel = 2, area = { x0 = 0, y0 = 0, x1 = world.width() - 1, y1 = canopy - 1 },
          tint = { r = 1.2, g = 1.2, b = 1.2 } },
    })
    local at = spot or game.up
    spawn_player(at.x, at.y)
    city_light()
    bring_followers(at)
end

local function enter_city(number)
    local p = city_place(number)
    leave_here({ at = "city " .. number })
    arrive_city(number)
    discover(p.name, p.name)
    game.message = "You stand at the edge of " .. p.name .. ". Its sanctum is at the far side: "
        .. "cross the ruins, and come back the way you came."
end

local function leave_city()
    local p = city_place(game.city)
    game.following = followers_near()
    game.tile = { x = p.x, y = p.y }
    leave_here({ at = "map", x = p.x, y = p.y })
    game.city = nil
    show_map()
    game.message = "You come out of " .. p.name .. "."
end

-- At the sanctum (D6, D7): a deed, once for each adventurer.
local function reach_sanctum()
    local w = here()
    w.index.cities = w.index.cities or {}
    local kept = w.index.cities[game.city] or { found = {} }
    w.index.cities[game.city] = kept
    if kept.found[game.run] then
        return
    end
    kept.found[game.run] = true
    local place = city_place(game.city).name
    history.add(w, { kind = "sanctum", run = game.run, who = game.name, place = place,
                     worth = city.worth, said = "crossed " .. place .. " to its sanctum",
                     text = game.name .. " crossed " .. place .. " to its sanctum." })
    game.message = "You reach the sanctum of " .. place .. "."
end

-- The necromancer's tower (design 0072): read as it was left, or made from the world's
-- seed. The player comes in at `spot`, or at its foot, the way out. The blighted marsh at
-- its foot is a grey daylight; the tower above it, dark.
local function tower_light()
    local me = world.character(game.player)
    local outdoors = me ~= nil and me.y >= game.floor.foot
    world.set_ambient(outdoors and blight_light or { r = 0, g = 0, b = 0 })
    light_floor(outdoors and 0 or tower.threat)
    return outdoors
end

-- The necromancer asleep at his mark, with his tome and his scroll (D4, D7); none once he
-- is slain.
local function fill_top()
    local at = game.floor.necromancer
    local t = here().index.tower
    if at and not (t and t.slain) then
        local id = monsters.spawn(game, "necromancer", at.x, at.y)
        if id then
            monsters.equip_necromancer(game.creatures[id])
        end
    end
end

local function arrive_tower(number, spot)
    local w = here()
    local name = "tower " .. number
    game.at, game.tower, game.dungeon, game.depth, game.settlement = name, number, nil, nil, nil
    game.temple, game.city = nil, nil
    game.seed = w.index.seed + tower.stream + number
    local kept = worlds.enter(w, name)
    if kept then
        for _, k in ipairs(held_with_floor) do
            game[k] = kept[k]
        end
    else
        game.bottles, game.scrolls, game.amulets, game.coins, game.creatures = {}, {}, {}, {}, {}
        game.torches, game.gear, game.tablets = {}, {}, {}
        game.floor = tower.make(game.seed)
        game.stairs, game.door, game.shrine, game.sanctum = nil, nil, nil, nil
        game.up = game.floor.start
        mark_stairs()
        -- His tablet at the top: a rune the world's other places don't teach, if it can
        -- help it (D7), the lost city's among them.
        local others = taught_elsewhere()
        for _, p in ipairs(w.map.places) do
            if p.kind == "city" then
                others[#others + 1] = 300 + p.number
            end
        end
        place_tablet(w.index.seed, 400 + number, game.floor.top.x, game.floor.top.y, items.reach + 8,
            others)
        items.place(game, game.floor.items, game.seed, tower.threat)
        monsters.place(game, game.floor.monsters, game.seed, tower.threat, game.floor.start, nil, nil,
            { "skeleton" })
        fill_top()
    end
    local foot = game.floor.foot
    world.set_backdrops({
        { image = "backdrops/blight.png", scroll = { x = 0.4, y = 1 }, at = { y = foot - 48 },
          texel = 2, area = { x0 = 0, y0 = foot, x1 = world.width() - 1, y1 = world.height() - 1 },
          tint = { r = 1.2, g = 1.2, b = 1.2 } },
    })
    local at = spot or game.up
    spawn_player(at.x, at.y)
    tower_light()
    bring_followers(at)
end

local function enter_tower(number)
    local p = tower_place(number)
    leave_here({ at = "tower " .. number })
    arrive_tower(number)
    discover(p.name, p.name)
    local t = here().index.tower
    game.message = (t and t.slain) and ("You stand at the foot of " .. p.name .. ". It is quiet now.")
        or ("You stand at the foot of " .. p.name .. ". The necromancer is at its top: hold Jump "
            .. "in the air to rise on the guild's amulet.")
end

local function leave_tower()
    local p = tower_place(game.tower)
    game.following = followers_near()
    game.tile = { x = p.x, y = p.y }
    leave_here({ at = "map", x = p.x, y = p.y })
    game.tower = nil
    show_map()
    game.message = "You come down from " .. p.name .. "."
end

-- The necromancer slain (D7): gone for this world, so his blight stops spreading and
-- recedes from the next day; a deed, once a world; the guild's job paid to its taker, or
-- taken off the board.
slay_necromancer = function(g)
    local w = here()
    local t = w.index.tower
    if not t or t.slain then
        return
    end
    t.slain = days.of(w.index.clock)
    local place = tower_place(1).name
    if g.run then
        history.add(w, { kind = "lifted", run = g.run, who = g.name, place = place,
                         worth = tower.worth, said = "slew the necromancer of " .. place,
                         text = g.name .. " slew the necromancer of " .. place .. ", and his blight "
                             .. "began to lift." })
    end
    local job = t.job and w.index.jobs[t.job]
    if job and job.taker == g.run then
        job.done = true
    elseif job then
        w.index.jobs[job.id] = nil
    end
    g.message = "The necromancer falls. His blight will lift."
end

-- The camps to choose from (D5): the map, all of it shown, and the camera on the chosen.
local function look_at_camp()
    local camp = camps()[keep.choice]
    local x, y = map.cell(camp.x, camp.y)
    camera.follow = { x = x, y = y }
end

local function show_camps()
    keep.screen, keep.choice = "camps", 1
    keep.game = {}
    game = keep.game
    assert(worlds.enter(here(), "map"))
    draw_temples()
    world.set_ambient(white)
    sight.follow = nil
    sight:clear_viewpoints()
    sight:reveal()
    camera:fit(384, 192)
    camera.offset = { x = 0, y = 0 }
    camera:look(look_of(0, 0))
    look_at_camp()
    camera:snap()
end

-- A new adventurer, setting out from the camp (D5), with what it gives, unless `plain`.
local function begin_at(camp, plain)
    local w = here()
    w.index.adventurers = w.index.adventurers + 1
    keep.game = {}
    game = keep.game
    game.run = w.index.adventurers
    game.seed = w.index.seed + game.run * 7919 -- the adventurer's own: the potions' looks
    fresh()
    game.name, game.home = name_of(w.index, game.run, camp.name), camp.number
    w.index.found[camp.name] = true -- their home is known to them
    history.add(w, { kind = "set_out", run = game.run, who = game.name, place = camp.name,
                     text = game.name .. " set out from " .. camp.name .. "." })
    local gift = plain and {} or map.camps[camp.land]
    game.gold = gift.gold or game.gold
    local function give(item)
        for slot = 1, items.slots do
            if not game.pack[slot] then
                game.pack[slot] = item
                return
            end
        end
    end
    for _ = 1, gift.torches or 0 do
        give({ class = "torch", kind = "torch", labelled = true })
    end
    for _, kind in ipairs(gift.potions or {}) do
        give({ class = "potion", kind = kind, labelled = true })
    end
    game.started = world.tick()
    game.tile = { x = camp.x, y = camp.y }
    game.jobs = {}
    keep.screen, keep.board = nil, nil
    assert(worlds.enter(w, "map")) -- as the start screen shows it
    sight:forget()
    game.at = "map"
    enter_settlement(camp.number, true) -- in the settlement, by its guild hall (design 0050)
    game.message = "You are " .. game.name .. ". You set out from " .. settlement_words(camp)
        .. ". The guildmaster has work."
end

-- A world opened: its adventurer goes on where the index left them, or, with none, the
-- camps are shown for a new one.
local function open_world(w)
    keep.world = w
    if not w.index.adventurer then
        show_camps()
        return
    end
    keep.screen = nil
    keep.game = w.index.adventurer
    game = keep.game
    game.name = game.name or ("Adventurer " .. game.run) -- one who set out before design 0051
    -- One who set out before design 0055 has a sword, as every adventurer now sets out with.
    game.worn = game.worn or { weapon = gear.starting_sword() }
    game.wearing = game.wearing or { burning = 0, acid = 0 }
    -- And before design 0057: the tome every adventurer now sets out with, and full mana.
    game.tome = game.tome or magic.new_tome()
    game.runes = game.runes or magic.new_runes()
    game.mana = game.mana or magic.mana
    local party = w.index.party
    -- A world saved before design 0062 kept the player's centre, which is not whole.
    local spot = party.x and { x = math.floor(party.x + 0.5), y = math.floor(party.y + 0.5) } or nil
    if party.at == "map" then
        game.tile = { x = party.x, y = party.y }
        show_map()
    elseif game.settlement then
        arrive_settlement(game.settlement, spot)
    elseif game.temple then
        arrive_temple(game.temple, spot)
    elseif game.city then
        arrive_city(game.city, spot)
    elseif game.tower then
        arrive_tower(game.tower, spot)
    else
        arrive(game.depth, "down", spot)
    end
end

-- A new world (D9), from a seed of its own: the game's seed, and how many were made.
local function new_world()
    local made = settings.worlds_made or 0
    settings.worlds_made = made + 1
    saves.write_settings()
    return worlds.create(world.seed() + made * 1000003)
end

local function show_worlds()
    keep.screen, keep.choice = "worlds", 1
    keep.worlds = worlds.list()
end

-- Where the adventurer is, as the history says it: "floor 3 of dungeon 2", "Oakmere".
local function where_words()
    if game.settlement then
        return settlement_place(game.settlement).name
    elseif game.temple then
        return temple_place(game.temple).name
    elseif game.city then
        return city_place(game.city).name
    elseif game.tower then
        return tower_place(game.tower).name
    end
    return game.depth == 0 and ("the first level of dungeon " .. game.dungeon)
        or ("floor " .. game.depth .. " of dungeon " .. game.dungeon)
end

-- A dead adventurer's remains, where they fell, and all they carried beside them (design
-- 0051, D5); their home hears of it, and in a dungeon its guild posts a job to bring them
-- home (D7). The pack is emptied, as it now lies here.
local function lay_remains(w, me)
    local index = w.index
    local feet = me.y + player.height / 2
    local home = game.home and index.settlements[game.home]
    -- Their tome lies with them, and teaches the runes they knew (design 0057, D1, D6).
    local remains = { class = "keepsake", kind = "remains", labelled = true,
                      name = "the remains of " .. game.name, home = home and home.name,
                      runes = magic.known(game.runes or {}) }
    if game.dungeon and home then
        local job = guild.remains_job(index, game.home, game.name, game.dungeon, game.depth)
        remains.job = job.id
    end
    amulet.spawn(game.amulets, remains, me.x, feet)
    local n = 0
    for slot = 1, items.slots do
        local item = game.pack[slot]
        if item then
            n = n + 1
            item.owner, item.price = nil, nil -- the dead owe nothing
            local job = item.class == "keepsake" and item.job and index.jobs[item.job]
            if job and game.dungeon then -- a job's thing they carried lies here now
                job.dungeon, job.floor = game.dungeon, game.depth
            end
            items.spawn(game, item, me.x + (n % 2 == 1 and -1 or 1) * (4 + 3 * n), feet)
            game.pack[slot] = nil
        end
    end
    for _, slot in ipairs(gear.slots) do -- what they wore, too (design 0055)
        local item = game.worn and game.worn[slot]
        if item then
            n = n + 1
            items.spawn(game, item, me.x + (n % 2 == 1 and -1 or 1) * (4 + 3 * n), feet)
            game.worn[slot] = nil
        end
    end
    if game.gold > 0 then
        items.spawn(game, { class = "gold", amount = game.gold }, me.x + 6, feet)
        game.gold = 0
    end
    if home then
        days.tell(home, days.of(index.clock), game.name .. " died on " .. where_words() .. "."
            .. (remains.job and " The guild pays to bring them home." or ""))
    end
end

-- An amulet in the pack, back on the first level and not yet counted, is a deed (design
-- 0054, D2): worth 100 a point of its dungeon's threat, and its dungeon is won.
local function carried_out()
    local w = here()
    for slot = 1, items.slots do
        local item = game.pack[slot]
        if item and item.class == "amulet" and not item.counted then
            item.counted = true
            local number = item.dungeon or game.dungeon
            local d = w.index.dungeons[number]
            local threat = d and d.threat or 1
            local said = "carried the amulet of dungeon " .. number .. " out"
            history.add(w, { kind = "won", run = game.run, who = game.name, place = "dungeon " .. number,
                             worth = history.per_threat * math.max(threat, 1), said = said,
                             text = game.name .. " " .. said .. ", when its threat was " .. threat .. "." })
            w.index.won[number] = true
            game.message = "You have brought dungeon " .. number .. "'s amulet out! Tell a guild of it."
        end
    end
end

-- The adventurer's run is over, by death or retiring: the place they are in is written,
-- and the index with no adventurer. The player stands on, for the screen, until R. The
-- history has a line of it (design 0051): a dead adventurer's remains lie where they
-- fell, and their deeds no guild recorded are rumours; a retired one settles where they
-- retired, with a title, on the guild's roll (design 0054, D1, D6, D7).
local function end_run()
    if game.over then
        return
    end
    game.over = true
    local w = here()
    guild.release(game) -- the jobs held go back on the board (design 0050, D7)
    keep.board, keep.shrine = nil, nil -- no window of the run's stays open
    local me = world.character(game.player)
    if game.retired then
        local there = w.index.settlements[game.settlement]
        history.confirm(w, game.run)
        local reputation = history.reputation(w.history, game.run)
        local home = game.home and w.index.settlements[game.home]
        local title = history.title(reputation, home and home.name)
        game.retired = { title = title, reputation = reputation }
        there.named[#there.named + 1] = { name = game.name, home = #there.named % there.houses + 1,
                                          alive = true, retired = game.run, title = title }
        there.people = there.people + 1
        days.tell(there, days.of(w.index.clock), game.name .. ", " .. title .. ", has retired here.")
        history.add(w, { kind = "retired", run = game.run, who = game.name, place = there.name,
                         text = game.name .. " retired to " .. there.name .. ", " .. title
                             .. ", with a reputation of " .. reputation .. "." })
        history.enrol(w.index, { run = game.run, name = game.name, home = there.name, title = title,
                                 reputation = reputation })
    else
        history.add(w, { kind = "killed", run = game.run, who = game.name, place = game.at,
                         text = game.name .. " was killed by " .. (game.hurt_by or "something unseen")
                             .. " on " .. where_words() .. "." })
        if me then
            lay_remains(w, me)
        end
    end
    leave_here(nil)
    if me then
        spawn_player(me.feet_x, me.feet_y) -- where the last one stood (design 0062, D3)
    end
end

-- The game starts at its worlds: the first start makes one and shows its camps.
function on_start()
    world.load_effects() -- each a file in effects/ (designs 0040 and 0041)
    world.load_figures() -- the characters' figures, each a file in figures/ (design 0043)
    keep.world, keep.pending, keep.chronicle = nil, nil, nil
    keep.game = {}
    game = keep.game
    if #worlds.list() == 0 then
        open_world(new_world())
    else
        show_worlds()
    end
    -- --start, from the command line (design 0066, D3): where an agent would start.
    local starts = { dungeon = quick_start, temple = quick_temple, volcano = quick_volcano,
                     city = quick_city, tower = quick_tower, guild = quick_guild }
    if args.start then
        starts[args.start]()
        print("roguelike started at the " .. args.start)
        return
    end
    print("roguelike started: choose a world and a settlement; on the map, the arrows travel and "
        .. "E enters a place")
end

-- Quitting writes where the party is (D8): the place, then the index.
function on_quit()
    if keep.screen or not keep.world or game.over or not game.at then
        return
    end
    if game.at == "map" then
        leave_here({ at = "map", x = game.tile.x, y = game.tile.y })
    else
        local me = world.character(game.player)
        leave_here({ at = game.at, x = me and me.feet_x, y = me and me.feet_y })
    end
end

function on_reload()
    world.load_effects()
    world.load_figures() -- for the characters made from now on
    print("roguelike reloaded at tick " .. world.tick())
end

-- Straight into a dungeon, for the tests and for agents through Sonde: the world there is,
-- or a new one; a new adventurer at its first settlement, with nothing from it, so what
-- they carry is the same in every world; and dungeon 1's first level.
function quick_start()
    if not keep.world then
        local list = worlds.list()
        open_world(#list > 0 and assert(worlds.open(list[1].folder)) or new_world())
    end
    if not keep.screen and game.at and not game.over then
        -- The adventurer in play, or the one the world opened into, gives way: their jobs
        -- go back on the board, the history says they went, and where they are is written.
        guild.release(game)
        history.add(here(), { kind = "gone", run = game.run, who = game.name, place = game.at,
                              text = game.name .. " was never seen again." })
        leave_here(nil)
    end
    begin_at(camps()[1], true)
    enter_dungeon(1)
end

-- Straight to the temple, as quick_start goes to a dungeon: false if the world has none.
function quick_temple()
    quick_start()
    if not temple_place(1) then
        return false
    end
    enter_temple(1)
    return true
end

-- Straight to the fire temple (design 0081, D1), as quick_temple goes to the temple: a
-- world's temple on the mountain becomes the fire temple, in its map, if nobody has been
-- in it yet, so the game and agents can reach lava in any world. False if the world has
-- no temple, or one kept on the mountain.
function quick_volcano()
    quick_start()
    local w, p = here(), temple_place(1)
    if not p then
        return false
    end
    if p.setting ~= "volcano" then
        if w.index.places["temple 1"] then
            return false
        end
        p.setting, p.name = "volcano", map.fire_temple_name
        assert(saves.write_data(w.folder .. "/map", w.map))
    end
    enter_temple(1)
    return true
end

-- Straight to the lost city, as quick_start goes to a dungeon: false if the world has none.
function quick_city()
    quick_start()
    if not city_place(1) then
        return false
    end
    enter_city(1)
    return true
end

-- Straight to the necromancer's tower, as quick_start goes to a dungeon: false if the world
-- has none.
function quick_tower()
    quick_start()
    if not tower_place(1) then
        return false
    end
    enter_tower(1)
    return true
end

-- To the first settlement's guild, as quick_start goes to a dungeon, with its window open:
-- for checking the guild's window through Sonde.
function quick_guild()
    quick_start()
    enter_settlement(camps()[1].number, true)
    keep.board = game.settlement
    return game.settlement
end

-- The screens before play (D5, D9), by keys as well as their buttons: left and right
-- choose, E or Space takes the choice. What the buttons ask is done here, in a tick.
local function take(choice)
    if choice.what == "open" then
        local w, err = worlds.open(choice.folder)
        if w then
            keep.open_failed = nil
            open_world(w)
        else
            keep.open_failed = "That world can't be opened: " .. tostring(err)
        end
    elseif choice.what == "new" then
        open_world(new_world())
    elseif choice.what == "remove" then
        saves.remove(choice.folder)
        show_worlds()
    elseif choice.what == "camp" then
        begin_at(camps()[choice.camp])
    elseif choice.what == "worlds" then
        show_worlds()
    elseif choice.what == "history" then
        keep.chronicle = history.chronicle(choice.name, choice.folder)
    end
end

local function screen_tick()
    local count = keep.screen == "camps" and #camps() or #keep.worlds + 1
    local way = input.pressed("east") and 1 or (input.pressed("west") and -1 or 0)
    if way ~= 0 then
        keep.choice = (keep.choice - 1 + way) % count + 1
        if keep.screen == "camps" then
            look_at_camp()
        end
    end
    if input.pressed("use") or input.pressed("jump") then
        if keep.screen == "camps" then
            take({ what = "camp", camp = keep.choice })
        elseif keep.choice <= #keep.worlds then
            take({ what = "open", folder = keep.worlds[keep.choice].folder })
        else
            take({ what = "new" })
        end
    end
end

-- On the map (D6): a tile a step, by the four ways' actions, held to keep going;
-- each step takes the land's minutes, half on a road. E enters a dungeon.
local function step_party(dx, dy)
    local w = here()
    local t = w.map
    local x, y = game.tile.x + dx, game.tile.y + dy
    local land = map.kinds[map.land(t, x, y)].name
    local minutes = map.minutes(t, x, y)
    if not minutes then
        game.message = "You can't cross the " .. land .. " on foot."
        return
    end
    map.draw_tile(t, game.tile.x, game.tile.y, false, blighted_tile(game.tile.x, game.tile.y))
    game.tile = { x = x, y = y }
    w.index.clock = w.index.clock + minutes
    local day = w.index.day
    tick_days()
    if w.index.day ~= day then
        draw_blight() -- a new day's blight, as the party travels
    end
    mark_party()
    local p = map.place_at(t, x, y)
    if p then
        discover(p.name, p.kind == "settlement" and settlement_words(p) or p.name)
        game.message = (p.kind == "dungeon" and ("The mouth of " .. p.name .. ": E to enter."))
            or (p.kind == "temple" and ("The foot of " .. p.name .. ": E to climb it."))
            or (p.kind == "city" and ("The edge of " .. p.name .. ": E to enter it."))
            or (p.kind == "tower" and ("The foot of " .. p.name .. ": E to climb it."))
            or (settlement_words(p) .. ": E to enter.")
    else
        game.message = (map.road(t, x, y) and "A road through the " or "The ") .. land .. "."
    end
end

local ways = { { "west", -1, 0 }, { "east", 1, 0 }, { "north", 0, -1 }, { "south", 0, 1 } }
local function map_tick()
    local held
    for _, way in ipairs(ways) do
        if input.pressed(way[1]) then
            step_party(way[2], way[3])
            keep.held = 0
            return
        elseif input.down(way[1]) then
            held = { way[2], way[3] }
        end
    end
    keep.held = held and (keep.held or 0) + 1 or 0
    if held and keep.held > 15 and keep.held % 6 == 0 then
        step_party(held[1], held[2])
    end
    if input.pressed("use") then
        local p = map.place_at(here().map, game.tile.x, game.tile.y)
        if p and p.kind == "dungeon" then
            game.following = game.following or {}
            enter_dungeon(p.number)
        elseif p and p.kind == "temple" then
            enter_temple(p.number)
        elseif p and p.kind == "city" then
            enter_city(p.number)
        elseif p and p.kind == "tower" then
            enter_tower(p.number)
        elseif p then
            enter_settlement(p.number)
        end
    end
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
-- Learns `runes` for life; each new one in the history, learnt from `from` (design 0057,
-- D6). Returns those that were new.
local function learn_runes(runes, from)
    local new = magic.learn(game, runes)
    for _, rune in ipairs(new) do
        history.add(here(), { kind = "rune", run = game.run, who = game.name, place = game.at,
                              text = game.name .. " learnt the rune of " .. rune .. " from " .. from
                                  .. " on " .. where_words() .. "." })
    end
    return new
end

local function use()
    local item = game.pack[game.chosen]
    if not item then
        game.message = "Slot " .. game.chosen .. " is empty."
        return
    end
    if item.class == "amulet" then
        game.message = game.depth == 0 and "The amulet is yours." or "The amulet: carry it up to the first level."
        return
    elseif item.class == "keepsake" then
        local from = "the tome among " .. item.name
        local new = item.runes and learn_runes(item.runes, from) or {}
        if #new > 0 then
            game.message = "You read the tome among " .. item.name .. ": you learn the rune"
                .. (#new > 1 and "s" or "") .. " of " .. table.concat(new, ", ") .. "."
            return
        end
        game.message = item.name:sub(1, 1):upper() .. item.name:sub(2) .. ": take it to the guild of "
            .. (item.home or "their home") .. "."
        return
    elseif item.class == "torch" then
        game.message = "You hold the torch up. Carried, it lights your way; thrown, it lights where it lands."
        return
    elseif gear.is(item) then
        -- Worn or wielded, out of the pack (design 0055, D1); the shop's must be paid for.
        if item.owner then
            game.message = "The shopkeeper: \"Pay for it before you put it on.\""
            return
        end
        game.message = gear.wear(game, game.chosen)
        gear.dress(game)
        return
    end
    game.pack[game.chosen] = nil
    if item.owner then
        people.charge(game, item) -- used up, unpaid for (design 0018, D7)
    end
    local was = items.name(game, item)
    if item.class == "potion" then
        local harm = potions.drink(potions.kind(item.kind), game.stains)
        game.health = game.health - harm
        if harm > 0 then
            game.hurt_by = "a potion of " .. item.kind
        end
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
    items.throw(game, item, game.player, aim()) -- from the hand (design 0058, D5)
end

-- The tablet within reach whose rune the adventurer doesn't know (design 0057, D6), or nil.
local function tablet_near()
    local me = world.character(game.player)
    if not me then
        return nil
    end
    for id, t in pairs(game.tablets or {}) do
        local b = world.body(id)
        if b and not game.runes[t.rune] and (b.x - me.x) ^ 2 + (b.y - me.y) ^ 2 <= items.reach ^ 2 then
            return id, t
        end
    end
    return nil
end

-- Reads the tablet.
local function read_tablet(t)
    learn_runes({ t.rune }, "a tablet")
    return "You read the tablet, and learn the rune of " .. t.rune .. ". Write it into your tome "
        .. "at a guild or a shrine."
end

-- Casts the tome's open page toward the pointer (design 0057, D10).
local function cast()
    local spell = game.tome.pages[game.tome.open]
    if not spell then
        game.message = "Page " .. game.tome.open .. " of your tome is empty."
        return
    end
    local mana, why = magic.cast(game, spell, game.player, aim(), game.mana, game.worn)
    if not mana then
        game.message = why
        return
    end
    game.mana = mana
end

-- The aim, shown (design 0058, D7, D8): an arrow at the hand along it, while something
-- aims; and while the throw is held, the arc of what is chosen, from where it would
-- start, stepped under the world's gravity as a body falls, to the first cell that isn't
-- a gas or the first body, for at most two seconds.
local arrow = { shaft = 5, head = 2 }
local arc = { ticks = 120, every = 3 }
local function show_aim()
    if not alive() or not keep.aiming then
        return
    end
    local angle = aim()
    local hx, hy = creatures.hand(game, game.player, angle)
    if not hx then
        return
    end
    local dx, dy = math.cos(angle), math.sin(angle)
    for k = 0, arrow.shaft - 1 do
        world.emit(hx + dx * k, hy + dy * k, "aim", 1)
    end
    local tx, ty = hx + dx * (arrow.shaft - 1), hy + dy * (arrow.shaft - 1)
    for _, side in ipairs({ 0.75 * math.pi, -0.75 * math.pi }) do
        local bx, by = math.cos(angle + side), math.sin(angle + side)
        for k = 1, arrow.head do
            world.emit(tx + bx * k, ty + by * k, "aim", 1)
        end
    end
    local item = game.pack[game.chosen]
    if not (input.down("throw") and item) then
        return
    end
    local x, y, vx, vy = items.throw_start(game, item, game.player, angle)
    if not x then
        return
    end
    local step, g = 1 / 60, world.gravity()
    for t = 1, arc.ticks do
        vy = vy + g * step
        local nx, ny = x + vx * step, y + vy * step
        local hit = world.cast(math.floor(x), math.floor(y), math.floor(nx), math.floor(ny),
            { through = game.player })
        if hit or world.state_at(math.floor(nx), math.floor(ny)) ~= "gas" then
            return
        end
        x, y = nx, ny
        if t % arc.every == 0 then
            world.emit(x, y, "aim", 1)
        end
    end
end

-- Turns to the tome's next written page.
local function turn_page()
    local tome = game.tome
    for k = 1, magic.pages do
        local n = (tome.open - 1 + k) % magic.pages + 1
        if tome.pages[n] then
            tome.open = n
            return
        end
    end
end

local function at_stairs()
    return stands_in(game.stairs_at)
end

local function at_way_up()
    return stands_in(game.up_at)
end

local function at_shrine()
    return game.temple ~= nil and stands_in(game.shrine_at)
end

-- The pointer aims, and M shows the minds: a key for debugging, not an action.
function on_event(e)
    if e.type == "mouse_move" then
        keep.mouse_moved = true -- the mouse aims now (design 0058, D4)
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
    keep.aiming = aiming_with()
    -- The run ends first, so that R on the tick of a death still lays the remains and
    -- gives the jobs back.
    if not alive() or game.retired then
        end_run()
    end
    if input.pressed("restart") and game.over then
        show_camps() -- the next adventurer, in the same world (design 0049, D6)
        return false
    end
    -- A run that is over does nothing more: retired, the adventurer is still alive, and
    -- would have walked on, talked and taken jobs.
    if game.over or not alive() then
        return true
    end
    if input.pressed("talk") then
        game.message = people.talk(game)
    end
    if input.pressed("swing") then
        -- The swing's cut starts on its "hit" frame (on_animation).
        if not sword.on(game.swing) then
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
    -- Held, the throw shows its arc; let go, it throws (design 0058, D8).
    if input.released("throw") then
        throw()
    end
    if input.pressed("cast") then
        cast()
    end
    if input.pressed("page") then
        turn_page()
    end
    if input.pressed("use") then
        local _, tablet = tablet_near()
        if at_shrine() then
            keep.shrine = true -- its window (design 0052, D5)
        elseif tablet then
            game.message = read_tablet(tablet)
        else
            use()
        end
    end
    if game.temple and input.pressed("climb") and at_way_up() then
        game.ignored.jump, game.ignored.climb = true, true
        leave_temple()
        return false
    end
    if game.city and input.pressed("climb") and at_way_up() then
        game.ignored.jump, game.ignored.climb = true, true
        leave_city()
        return false
    end
    if game.tower and input.pressed("climb") and at_way_up() then
        game.ignored.jump, game.ignored.climb = true, true
        leave_tower()
        return false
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

-- A body that went while the world went on (design 0076): burnt or dissolved away, out
-- of the world, or taken by a script. A creature is forgotten by the others, and an item
-- leaves the lists it lay in. What the game takes itself, it has already tidied.
function on_body_gone(e)
    if game.creatures[e.body] then
        creatures.forget(game, e.body)
    end
    for _, lying in ipairs({ game.bottles, game.scrolls, game.amulets, game.coins,
                             game.torches, game.gear or {} }) do
        lying[e.body] = nil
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
    elseif e.type == "hit" and e.body ~= 0 and magic.element_of(e.name) then
        -- A spell's bolt hurts what it hits, by its element (design 0057, D4); not who
        -- cast it, whom the event names (design 0062, D1).
        local harm = magic.elements[magic.element_of(e.name)].harm
        if harm > 0 and e.body ~= e.by then
            creatures.hurt(game, e.body, harm, e.by)
        end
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
        game.swing = sword.start(game.swing, game.aim or aim(), gear.weapon(game))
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

-- What the chronicle's window asked, in the frame before (design 0051, D4).
local function chronicle_tick()
    local asked = keep.chronicle_asked
    keep.chronicle_asked = nil
    if not asked or not keep.chronicle then
        return
    end
    if asked.what == "tab" then
        keep.chronicle.tab = asked.tab
    elseif asked.what == "run" then
        keep.chronicle.run = keep.chronicle.run ~= asked.run and asked.run or nil
    else
        keep.chronicle = nil
    end
end

function on_tick()
    chronicle_tick()
    show_minimap()
    if keep.pending then -- what a screen's button asked, in the frame before
        local choice = keep.pending
        keep.pending = nil
        take(choice)
        return
    end
    if keep.screen then
        screen_tick()
        return
    end
    if not keep.world then
        return
    end
    if game.at == "map" then
        map_tick()
        return
    end
    -- The world's clock (design 0049, D7): a minute every 3,600 ticks in a place.
    local index = here().index
    index.ticks = index.ticks + 1
    if index.ticks >= 3600 then
        index.ticks = 0
        index.clock = index.clock + 1
        tick_days()
    end
    if keep.board_asked then -- what the guild's window asked, in the frame before
        local asked = keep.board_asked
        keep.board_asked = nil
        if asked.what == "take" then
            game.message = guild.take(game, asked.id)
        elseif asked.what == "pay" then
            game.message = guild.pay(game, keep.board) or "The guildmaster: \"You have done "
                .. "nothing I owe you for.\""
        elseif asked.what == "mend" then
            game.message = gear.mend(game)
        elseif asked.what == "write" then
            magic.write(game.tome, game.runes, asked.page, asked.change)
        elseif asked.what == "copy" and game.settlement == keep.board then
            game.message = magic.copy(game, asked.slot)
        elseif asked.what == "records" then
            local w = here()
            keep.chronicle = history.chronicle(w.index.name, w.folder, w.history, w.index.honours,
                w.index.retired)
        elseif asked.what == "retire" then
            keep.retiring = true
        elseif asked.what == "retire_no" then
            keep.retiring = nil
        elseif asked.what == "retire_yes" and alive() and game.settlement == keep.board then
            keep.retiring, keep.board = nil, nil
            game.retired = true -- end_run, at the start of the next tick, retires them here
        elseif asked.what == "close" then
            keep.board, keep.retiring = nil, nil
        end
    end
    if keep.shrine_asked then -- what the shrine's window asked, in the frame before
        local asked = keep.shrine_asked
        keep.shrine_asked = nil
        if asked.what == "bless" and at_shrine() then
            game.message = bless(asked.blessing)
        elseif asked.what == "write" and at_shrine() then
            magic.write(game.tome, game.runes, asked.page, asked.change)
        elseif asked.what == "close" then
            keep.shrine = nil
        end
    end
    if not act() then
        return
    end
    show_aim()
    if game.temple then
        local outdoors = temple_light()
        if keep.shrine and not at_shrine() then
            keep.shrine = nil -- walked away from the shrine
        end
        keep.look_depth = outdoors and 0 or temple.threat
        keep.vents = keep.vents or {}
        temple.pour(game.floor, keep.vents) -- the fire temple's (design 0081, D2)
    elseif game.city then
        local outdoors = city_light()
        if stands_in(game.sanctum_at) then
            reach_sanctum()
        end
        keep.look_depth = outdoors and 0 or city.threat
    elseif game.tower then
        local outdoors = tower_light()
        keep.look_depth = outdoors and 0 or tower.threat
    else
        keep.look_depth = nil
    end
    if game.settlement then
        -- The road out, at either end of the street (design 0050, D1).
        local me = world.character(game.player)
        if me and alive() and not game.over and (me.x < settlement.edge or me.x > world.width() - settlement.edge) then
            leave_settlement()
            return
        end
        local post = game.floor.guild.post
        if keep.board and me and math.abs(me.x - post.x) > 60 then
            keep.board, keep.retiring = nil, nil -- walked away: the board closes
        end
    end
    if game.depth and game.depth ~= 0 then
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
        + (game.blessing == "darkvision" and sight_of_player.blessed or 0)
    camera:look(look_of(keep.look_depth or game.depth or 0, game.stains.darkvision))
    -- Back on the first level with an amulet, a deed, and the run goes on (design 0054,
    -- D2); it counts once a guild records it (D7).
    if game.depth == 0 and alive() then
        carried_out()
    end

    local lost = stains.update(game.stains, me.touching, game.blessing, gear.against_stains(game))
    -- What is worn is learnt, and worn by fire and acid (design 0055, D6, D7); and the
    -- player is seen in it, a cloak burnt away and all (D8).
    game.message = gear.tick(game) or game.message
    if me.figure ~= gear.figure_name(game) then
        gear.dress(game)
    end
    if lost > 0 then
        game.hurt_by = (game.stains.burning > 0 and "fire") or (game.stains.acid > 0 and "acid")
            or "poison"
    end
    game.health = math.max(0, game.health - lost)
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
    -- Jump held in the air rises, once a jump has slowed to the rise's speed, while the
    -- amulet's meter lasts (design 0053, D4). The engine doesn't rise in liquid, where Jump
    -- swims; the meter drains only while it rises.
    local jump = held("jump")
    local lift = game.lift or 1
    local slowed = me.rising or me.vy > -player.levitate_speed
    local rise = jump and not me.on_ground and slowed and lift > 0
    if me.rising then
        lift = math.max(0, lift - lift_drain)
    elseif me.on_ground then
        lift = math.min(1, lift + lift_fill)
    end
    game.lift = lift
    game.mana = magic.tick(game.mana) -- full again in 20 seconds (design 0057, D5)
    -- Down dives, held, away from the stairs (design 0014, D2); in the air it does nothing.
    world.steer(game.player, throttle, jump, held("dive") and not at_stairs(), rise)
    -- The weapon hurts a creature once a swing (design 0013, D5; design 0055, D2), and it
    -- holds a grudge (design 0018, D9). Fire and venom stain it (D5).
    local weapon = gear.weapon(game)
    for _, id in ipairs(sword.update(game.swing, game.player)) do
        game.swing.hurt = game.swing.hurt or {}
        if not game.swing.hurt[id] then
            game.swing.hurt[id] = true
            local c = game.creatures[id]
            if weapon.stain and c and c.stains then
                c.stains[weapon.stain] = 1
            end
            monsters.hurt(game, id, weapon.harm, game.player)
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
-- The screens before play (design 0049, D5, D9): their buttons are taken in the next tick.
local function show_screen()
    if keep.screen == "worlds" then
        ui.window("Worlds", 10, 10)
        for i, w in ipairs(keep.worlds) do
            ui.text((i == keep.choice and "> " or "  ") .. w.name .. ", " .. worlds.time(w.clock)
                .. (w.adventurer and ", an adventurer in it" or ""))
            if ui.button("Play " .. w.name) then
                keep.pending = { what = "open", folder = w.folder }
            end
            if ui.button("The history of " .. w.name) then
                keep.pending = { what = "history", name = w.name, folder = w.folder }
            end
            if keep.removing == w.folder then
                if ui.button("Remove " .. w.name .. ": sure?") then
                    keep.pending = { what = "remove", folder = w.folder }
                    keep.removing = nil
                end
            elseif ui.button("Remove " .. w.name) then
                keep.removing = w.folder
            end
        end
        ui.text((keep.choice == #keep.worlds + 1 and "> " or "  ") .. "A new world")
        if keep.open_failed then
            ui.text(keep.open_failed) -- shown here: the screens draw no game.message
        end
        if ui.button("Make a new world") then
            keep.pending = { what = "new" }
        end
        ui.text("Left and right choose, E or Space plays")
        return
    end
    ui.window("Where to start, in " .. here().index.name, 10, 10)
    for i, camp in ipairs(camps()) do
        if ui.button((i == keep.choice and "> " or "  ") .. settlement_words(camp)) then
            keep.choice = i
            look_at_camp()
        end
        ui.text("    " .. camp.line)
    end
    if ui.button("Set out") then
        keep.pending = { what = "camp", camp = keep.choice }
    end
    if ui.button("Other worlds") then
        keep.pending = { what = "worlds" }
    end
    ui.text("Left and right choose, E or Space sets out")
end

local function show_travel()
    local w = here()
    ui.window("You", 10, 10)
    ui.text(w.index.name .. ", " .. worlds.time(w.index.clock))
    ui.text(game.name .. ", on the map")
    ui.bar("Health", game.health / 100)
    ui.text("Gold: " .. game.gold)
    if game.following and #game.following > 0 then
        ui.text(#game.following .. " following you")
    end
    ui.text("The arrows travel, E enters a dungeon or a settlement")
    for _, job in ipairs(guild.held(game)) do
        ui.text("Job: " .. days.describe(job) .. (job.done and ", done" or (", "
            .. guild.left(job, here().index))))
    end
    if game.message then
        ui.text(game.message)
    end
end

function on_ui()
    if keep.chronicle then -- the world's history (design 0051, D4)
        keep.chronicle_asked = history.window(keep.chronicle) or keep.chronicle_asked
    end
    if keep.screen then
        show_screen()
        return
    end
    if not keep.world or not game.at then
        return
    end
    if game.at == "map" then
        show_travel()
        return
    end
    if game.show_minds then
        show_minds()
    end
    ui.window("You", 10, 10)
    ui.text(here().index.name .. ", " .. worlds.time(here().index.clock))
    if game.settlement then
        ui.text(game.name .. ", in " .. settlement_words(settlement_place(game.settlement)))
    elseif game.temple then
        ui.text(game.name .. ", at " .. temple_place(game.temple).name)
    elseif game.city then
        ui.text(game.name .. ", in " .. city_place(game.city).name)
    elseif game.tower then
        ui.text(game.name .. ", in " .. tower_place(game.tower).name)
    else
        ui.text(game.name .. ", in dungeon " .. game.dungeon .. ", " .. (game.depth == 0
            and "the first level" or ("floor " .. game.depth)))
    end
    ui.bar("Health", game.health / 100)
    ui.bar("The guild's amulet", game.lift or 1)
    ui.bar("Mana", (game.mana or 0) / magic.mana) -- design 0057, D10
    local page = game.tome and game.tome.pages[game.tome.open]
    ui.text("Tome, page " .. (game.tome and game.tome.open or 1) .. ": " .. magic.name(page)
        .. (page and (", " .. magic.cost(page, game.worn) .. " mana") or ""))
    local on = stains.on(game.stains)
    ui.text(#on > 0 and ("Stains: " .. table.concat(on, ", ")) or "Stains: none")
    for _, slot in ipairs(gear.slots) do -- design 0055
        local item = game.worn and game.worn[slot]
        if item then
            ui.text(capital(slot) .. ": " .. gear.name(item))
        end
    end
    local owed = game.floor and game.floor.shop and people.owed(game, game.floor.shop.keeper) or 0
    ui.text("Gold: " .. game.gold .. (owed > 0 and (", owing " .. owed) or ""))
    local reputation, untold = history.reputation(here().history, game.run)
    ui.text("Reputation: " .. reputation .. (untold > 0 and (", and " .. untold .. " not yet told to a guild")
        or ""))
    for slot = 1, items.slots do
        local item = game.pack[slot]
        if item or slot == game.chosen then
            ui.text((slot == game.chosen and "> " or "  ") .. slot .. " "
                .. (item and items.name(game, item) or "(empty)")
                .. (item and item.owner and (", unpaid, " .. item.price .. " gold") or ""))
        end
    end
    ui.text("1-9 choose, G picks up, E uses or wears, Q throws, T talks, C casts, X turns the page,"
        .. " Tab shows the map")
    if game.message then
        ui.text(game.message)
    end
    if at_stairs() then
        ui.text("Stairs down: press Down or S.")
    end
    if at_way_up() then
        ui.text((game.depth == 0 or game.temple or game.city or game.tower) and "The way out: press Up or W."
            or "Stairs up: press Up or W.")
    end
    if at_shrine() then
        ui.text("The shrine: press E.")
    elseif tablet_near() then
        ui.text("A tablet with a rune you don't know: press E to read it.")
    end
    if keep.shrine and at_shrine() then
        keep.shrine_asked = temple.window(game, items.slots) or keep.shrine_asked
    end
    if game.blessing then
        ui.text("Blessed: " .. temple.said(game.blessing) .. ".")
    end
    for _, job in ipairs(guild.held(game)) do
        ui.text("Job: " .. days.describe(job) .. (job.done and ", done" or (", "
            .. guild.left(job, here().index))))
    end
    if keep.board and keep.board == game.settlement then
        keep.board_asked = guild.window(game, keep.board, keep.retiring) or keep.board_asked
    end
    if type(game.retired) == "table" then
        ui.text("You retired, " .. game.retired.title .. ", with a reputation of " .. game.retired.reputation
            .. ". Press R for the next adventurer.")
    elseif not alive() then
        ui.text("You died. Press R for the next adventurer.")
    end
end
