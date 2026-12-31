// Steps the world and watches a value (design 0059, D3):
//
//   sonde --app roguelike run tools/sonde/watch.js TICKS EVERY 'LUA'
//
// steps TICKS ticks, EVERY at a time, and after each prints the tick and what the Lua
// LUA gives: an expression, such as `world.character(game.player).y`, or code with its own
// `return`. It runs against the game as it is, and leaves it paused, as sim_stats.step
// does. One process and one session for the whole loop.
//
// object_invoke's result reaches a script only as its text, "Invoked step -> 1109", so
// the value is read from after the arrow (a rough edge of Sonde's, in docs/rough-edges.md).

const usage = "usage: sonde run tools/sonde/watch.js TICKS EVERY 'LUA'";
if (args.length !== 3)
  throw new Error(usage);
const ticks = Number(args[0]);
const every = Number(args[1]);
if (!Number.isInteger(ticks) || !Number.isInteger(every) || ticks < 1 || every < 1)
  throw new Error(usage + ": TICKS and EVERY are whole numbers from 1");
const code = /\breturn\b/.test(args[2]) ? args[2] : "return " + args[2];

// The value in "Invoked NAME -> VALUE", a string unquoted.
function value(result) {
  const text = result.text;
  const arrow = text.indexOf(" -> ");
  if (arrow < 0)
    throw new Error("no value in: " + text);
  const raw = text.slice(arrow + 4);
  try {
    const parsed = JSON.parse(raw);
    return typeof parsed === "string" ? parsed : raw;
  } catch (e) {
    return raw;
  }
}

for (let done = 0; done < ticks; done += every) {
  const n = Math.min(every, ticks - done);
  const tick = value(object_invoke({ object: "sim_stats", method: "step", args: { ticks: n } }));
  const seen = value(object_invoke({ object: "lua", method: "run", args: { code } }));
  log("tick " + tick + ": " + seen);
}
