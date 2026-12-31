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
| D | Show or hide the details (or drag their handle) |
| L | Show or hide the log |
| Ctrl+S | Save in the editor |
| Esc | Back |
| ? | Show or hide the shortcuts |
| Q | Quit |

## Install on Arch Linux

1. Install the dependencies:

   ```sh
   sudo pacman -Syu --needed base-devel cmake git qt6-base qt6-declarative qt6-svg qt6-wayland openssl networkmanager wireguard-tools polkit xdg-desktop-portal-gtk
   ```

   `xdg-desktop-portal-gtk` draws the import and export dialogs. Any other portal backend with a file chooser does too.

2. NetworkManager has to be the service that runs your network. Omarchy and most desktops have it running already; check with:

   ```sh
   systemctl is-active NetworkManager
   ```

   If it says `inactive`, something else (systemd-networkd, iwd, dhcpcd) may be managing your connection. Move over to NetworkManager before you enable it, since running two at once breaks the network.

3. Download, build and install, for your user only:

   ```sh
   git clone https://github.com/Alikhalaj/wiremoon.git
   cd wiremoon
   bin/build
   cmake --install build --prefix ~/.local
   ```

   Wiremoon is now in your app launcher. To start it from a terminal too, `~/.local/bin` has to be in your `PATH`. For every user of the machine, install with `sudo cmake --install build --prefix /usr/local` instead.

To update, run `git pull`, then the last two commands again. To uninstall, run `xargs rm < build/install_manifest.txt` (with `sudo` if you installed with it); your tunnels stay in NetworkManager.

## Omarchy bar plugin

A moon in the Omarchy bar: full when a tunnel is active, new when none is. Click it to switch tunnels and see their traffic; right-click it to open Wiremoon. From the `wiremoon` folder:

```sh
mkdir -p ~/.config/omarchy/plugins
cp -r omarchy-plugin/alikhalaj.wiremoon ~/.config/omarchy/plugins/
omarchy plugin validate ~/.config/omarchy/plugins/alikhalaj.wiremoon
omarchy bar put alikhalaj.wiremoon --section right
```

To remove it, run `omarchy plugin remove alikhalaj.wiremoon`.

## Development

```sh
bin/test -j3
node omarchy-plugin/alikhalaj.wiremoon/tests/model.test.js   # needs nodejs
```

`build/wiremoon --demo` shows made-up tunnels and leaves the real ones alone. `cmake --build build --target live_check && build/live_check` tries a throwaway tunnel in the real NetworkManager.

The file picker is adapted from [Omacut](https://github.com/omacom/omacut) (MIT, © 2026 David Heinemeier Hansson).
