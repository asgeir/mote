#pragma once

// Timing marks (design 0002, D4): MOTE_MARK(name, id) records a named point in time for
// `sonde marks` when the engine is built with Sonde, and compiles to nothing otherwise.
// Its arguments are not evaluated in a build without Sonde, so give it no side effects.
//
//     MOTE_MARK("frame.start", tick);

#if MOTE_WITH_SONDE
#  include <sonde/marks.h>
#  define MOTE_MARK(name, id) ::Sonde::mark((name), (id))
#else
#  define MOTE_MARK(name, id) \
      do {                    \
          (void)sizeof(name); \
          (void)sizeof(id);   \
      } while (false)
#endif
