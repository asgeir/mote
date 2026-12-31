-- The temple's rooms (design 0052, D4): as rooms.lua's, 12 rows of 20 tiles of 8 by 8
-- cells, with the same exits, so the floor's generator lays them on its path; but the
-- temple's path climbs, and the climbs are rises on the guild's amulet (design 0053):
-- out through the top, from a ledge under the hole no more than 4 tiles below it, and in
-- through the bottom, onto a tile beside the hole no more than 4 tiles above it.
--
--   #  stone              .  air                =  a platform: wood in the halls, ice on
--   i  an item            m  a monster             the mountain's flank
--   b  a brazier, standing on the tile below   %  ice
--      (in the halls only: none outdoors, on the flank)
--   (i, m and b are air)

local temple_rooms = {
    -- A hall with a ledge under the way up.
    {
        "#########..#########",
        "###..............###",
        "##b................#",
        "#####............###",
        "#........==........#",
        "#..................#",
        "....................",
        "....................",
        "...m............i...",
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
        "..i..............m..",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
    -- A pillar in the middle, with the way up on its top.
    {
        "#########..#########",
        "###b.............###",
        "####...............#",
        "#..................#",
        "#.......####.......#",
        "#........##........#",
        ".........##.........",
        "....................",
        "..m......##......i..",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
    -- Ice underfoot, and a high shelf to the left.
    {
        "#########..#########",
        "#####............b##",
        "##...............###",
        "#..i......%%.......#",
        "#=====.............#",
        "#..................#",
        "....................",
        "....................",
        "......m.....i.......",
        "####%%%%%..%%%%%####",
        "#########..#########",
        "#########..#########",
    },
    -- Steps up to the right, a shrine room's shape.
    {
        "#########..#########",
        "##b................#",
        "###.........m......#",
        "#..........===.....#",
        "#..........#.......#",
        "#..................#",
        "...............#####",
        "..............######",
        "...i.........#######",
        "#########..#########",
        "#########..#########",
        "#########..#########",
    },
}

return temple_rooms
