# Wiremoon

A WireGuard client for the Linux desktop, in the spirit of WireGuard for Windows: your tunnels on the left, the selected one on the right, one click to switch.

![Wiremoon showing an active tunnel](docs/screenshot.png)

- Activate, deactivate and switch tunnels. As on Windows, activating one deactivates the others.
- Live traffic, and a hint when the peer never answers.
- Import `.conf` files (picker, drag and drop, or `wiremoon file.conf`), export them, or write one in the editor.
- The tunnels' part of the system log.
- Follows the Omarchy theme and language.

Tunnels are NetworkManager profiles, so no root is needed, tunnels made with `nmcli` show up too, and closing the window leaves them connected. Only **Check handshake** asks for a password, because the kernel tells handshakes to root alone.

Not supported: `PreUp`, `PostUp`, `PreDown`, `PostDown` and `SaveConfig`, which NetworkManager doesn't run (an import says so), and Windows' "block untunneled traffic" kill switch.

## Shortcuts

| Key | Action |
| --- | --- |
| Space | Activate or deactivate |
| ↑ ↓ | Select a tunnel |
| N | New tunnel |
| I | Import tunnels |
| E | Edit tunnel |
| X | Export tunnel |
| C | Copy the public key |
| Delete | Delete tunnel |
| L | Show or hide the log |
| Ctrl+S | Save in the editor |
| Esc | Back |
| ? | Show or hide the shortcuts |
| Q | Quit |

## Build

Needs CMake, a C++17 compiler, Qt 6 (base, declarative, svg, wayland), OpenSSL, NetworkManager and wireguard-tools.

```sh
bin/build
bin/test -j3
cmake --install build --prefix ~/.local
```

`build/wiremoon --demo` shows made-up tunnels and leaves the real ones alone. `cmake --build build --target live_check && build/live_check` tries a throwaway tunnel in the real NetworkManager.

The file picker is adapted from [Omacut](https://github.com/omacom/omacut) (MIT, © 2026 David Heinemeier Hansson).
