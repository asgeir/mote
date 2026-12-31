// Steps the world and watches a value (design 0059, D3):
//
//   sonde --app roguelike run tools/sonde/watch.js TICKS EVERY 'LUA'
//
// steps TICKS ticks, EVERY at a time, and after each prints the tick and what the Lua
// LUA gives: an expression, such as `world.character(game.player).y`, or code with its own
// `return`. It runs against the game as it is, and leaves it paused, as sim_stats.step
// does. One process and one session for the whole loop.
//
// object_invoke gives the method's value as data, in `value` (Sonde 1.32.0).

const usage = "usage: sonde run tools/sonde/watch.js TICKS EVERY 'LUA'";
if (args.length !== 3)
  throw new Error(usage);
const ticks = Number(args[0]);
const every = Number(args[1]);
if (!Number.isInteger(ticks) || !Number.isInteger(every) || ticks < 1 || every < 1)
  throw new Error(usage + ": TICKS and EVERY are whole numbers from 1");
const code = /\breturn\b/.test(args[2]) ? args[2] : "return " + args[2];

for (let done = 0; done < ticks; done += every) {
  const n = Math.min(every, ticks - done);
  const tick = object_invoke({ object: "sim_stats", method: "step", args: { ticks: n } }).value;
  const seen = object_invoke({ object: "lua", method: "run", args: { code } }).value;
  log("tick " + tick + ": " + seen);
}
