# Security

## Reporting a vulnerability

Report it privately, through GitHub: on the repository's
[Security tab](https://github.com/asgeir/mote/security), choose "Report a
vulnerability". Please don't open a public issue for one. Say what you did and what
happened, with a file or the steps that show it.

## What counts

- **Save and world files.** Mote reads a save or a world's file as if it came from a
  stranger: a file is trusted for nothing that could harm the process ([design
  0069](docs/design/0069-how-far-a-save-file-is-trusted.md)). A file that makes reading
  it crash, read or write out of bounds, or ask for far more memory than its size
  warrants is a vulnerability.
- **Not scripts.** A game's Lua scripts are the game's own code, trusted as its C++ is.
  They have no `io`, `os`, `ffi` or `debug`, but that guards against mistakes, not against
  hostile scripts ([design 0006](docs/design/0006-scripting.md)). Mote doesn't run mods
  from strangers.
- **Not Sonde in a development build.** Sonde is only in the `dev` build, where it
  listens on a local socket and on 127.0.0.1, for the developer's own tools. A
  vulnerability in Sonde itself goes to [Sonde](https://github.com/asgeir/sonde).

## Versions

Before 1.0, fixes go into the next release, from `main`; older releases get none.
