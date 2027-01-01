-- The necromancer's tower's rooms (design 0072, D2): as the temple's, 12 rows of 20 tiles
-- of 8 by 8 cells, with the same exits, so the floor's generator lays them on its path,
-- which climbs; its climbs are rises on the guild's amulet (design 0053), as the temple's
-- are: out through the top, from a ledge under the hole no more than 4 tiles below it, and
-- in through the bottom, onto a tile beside the hole no more than 4 tiles above it. The
-- bottom row of the tower is the blighted marsh at its foot, outdoors (place.lua's
-- blight).
--
--   #  stone outdoors, brick in the tower    .  air
--   =  a platform of wood                    ~  still water
--   i  an item      m  a monster             b  a brazier, standing on the tile below (in
--   o  a heap of bone, standing on the          the tower only: none outdoors)
--      tile below (D3)                       c  the necromancer
--   (i, m, o, b and c are air)
--
-- `ends` are the necromancer's rooms, the last on the path, at the top: in from below or
-- a side, out at a side, where his tablet is.

local tower_rooms = {
    -- A hall with a ledge under the way up, and bones along its floor.
    {
        "#########..#########",
        "###..............###",
        "##b................#",
        "#####............###",
        "#........==........#",
        "#..................#",
        "....................",
        "....................",
        "..o.m...........i.o.",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
    -- Balconies either side, and a ledge between them.
    {
        "#########..#########",
        "##b................#",
        "#####............###",
        "#..................#",
        "#.====...====...===#",
        "#..................#",
        "....................",
        "....................",
        ".i..o............m..",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
    -- An ossuary: a pillar of bone-niches in the middle, the way up on its top.
    {
        "#########..#########",
        "###b.............###",
        "####...............#",
        "#..................#",
        "#.......####.......#",
        "#........##........#",
        ".........##.........",
        "....................",
        "..m..o...##..o...i..",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
    -- A cell-block: a shelf to the left, with bones on it.
    {
        "#########..#########",
        "#####............b##",
        "##...............###",
        "#..i.o.............#",
        "#=====.............#",
        "#..................#",
        "....................",
        "....................",
        "......m.....i....o..",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
    -- Steps up to the right.
    {
        "#########..#########",
        "##b................#",
        "###.........m......#",
        "#..........===.....#",
        "#..........#.......#",
        "#..................#",
        "...............#####",
        "..............######",
        "...i....o....#######",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
    -- A flooded crypt: still water in the floor either side of the way down.
    {
        "#########..#########",
        "###..............###",
        "#..b............b..#",
        "#####..........#####",
        "#........==........#",
        "#..................#",
        "....................",
        "....................",
        "..m.....o.......i...",
        "####~~~~#..#~~~~####",
        "####~~~~#..#~~~~####",
        "#########..#########",
    },
}

tower_rooms.ends = {
    -- The necromancer's study: a high hall, heaps of bone about him.
    {
        "#########..#########",
        "###..............###",
        "#b................b#",
        "###..............###",
        "#........==........#",
        "#..................#",
        "....................",
        "....................",
        "..o....c......o..o..",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
    -- His study under a gallery.
    {
        "#########..#########",
        "#b................b#",
        "##====........====##",
        "#..................#",
        "#........==........#",
        "#..................#",
        "....................",
        "....................",
        "...o...c......o..o..",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
}

return tower_rooms
