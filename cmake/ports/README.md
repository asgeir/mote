# Overlay ports

vcpkg uses a port here in place of the one at `vcpkg.json`'s baseline (the presets set
`VCPKG_OVERLAY_PORTS` to this directory). Each is a copy of the baseline's port with one
change, said below. When the baseline moves, copy the port again from
`.cache/vcpkg/ports/` and make the same change, or delete the overlay if upstream no
longer needs it.

| Port | Change | Why |
|------|--------|-----|
| `imgui` | `sdl3-binding`, `sdl3-renderer-binding` and `sdlgpu3-binding` depend on `sdl3` without its default features | Otherwise vcpkg builds SDL3's defaults on Linux whatever `vcpkg.json` says: PipeWire, PulseAudio, JACK, D-Bus and systemd, about 30 ports, some from `gitlab.freedesktop.org`, which serves PipeWire's archive with the wrong content. See design 0002's implementation notes. |
