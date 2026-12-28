# NuPhy Control for Linux

[Русская документация](../README.md) · [User guide in Russian](GUIDE.md) · [Troubleshooting](TROUBLESHOOTING.md)

A desktop configurator for the **NuPhy Air96 V2 ANSI running Rust Custom 4.9.2**. Edit eight layers, 16 hardware macros and RGB lighting. Side and newer builds add live side lighting and a local JSON library. The Presets build adds 32 onboard lighting slots, direct key bindings and a favorites cycle.

The editor expects USB `19f5:3266` with release `0492`, VIA 12 and the private Air96 protocol. Stock firmware and other keyboards are unsupported. This repository contains the Linux editor. It does not include or flash firmware. Use the offline preview to explore without connecting hardware.

## Arch Linux and Omarchy

Use a regular desktop account. Install Qt 6.10 or later, CMake 3.21 or later and a C++17 compiler. Install `qt6-wayland` for a Wayland session if needed.

```bash
sudo pacman -Syu --needed git base-devel cmake qt6-base qt6-declarative qt6-svg dbus ttf-dejavu usbutils
git clone https://github.com/zod1ak/nuphy-control.git
cd nuphy-control
QT_QUICK_BACKEND=software bin/test
cmake --install build --prefix "$HOME/.local"
"$HOME/.local/bin/nuphy-control" --offline
```

Close the preview. If your account needs access to the VIA interface, install the included udev rule.

```bash
sudo install -Dm644 udev/70-nuphy-control.rules /etc/udev/rules.d/70-nuphy-control.rules
sudo udevadm control --reload-rules
```

Reconnect the keyboard in wired mode without holding Esc. Close VIA and any other editors.

```bash
"$HOME/.local/bin/nuphy-control" --check
"$HOME/.local/bin/nuphy-control"
```

The check compares two USB snapshots without writing. `presets 32` means 32 slots are supported. `presets 0` means your firmware lacks that extension. The receiver and Bluetooth provide no editor connection. Saved assignments work on the keyboard without the editor.

## Bind a lighting preset

1. Set the main effect with Ctrl + 3 and the side bars with Ctrl + 4.
2. Press Ctrl + 5. Select an empty slot, enter a name and click **Save to P01**. Star slots to include them in rotation.
3. Press Ctrl + 1. Select **Win Fn** or **Mac Fn**, click Num 1 and assign P01 under **Presets**. Assign ★ ↻ to another key to cycle favorites.
4. Press Ctrl + S, review the changes and confirm. Keep USB connected until verification finishes. Press Fn + Num 1 to try the saved effect.

Use **New copy** to save the current lighting on the computer. Open **JSON folder**, copy [this sample](../examples/lilac.json) into it and click ↻ to import. **Restore** loads the latest automatic backup into the draft. Review it before applying. Backups may contain plain text macros. Keep them private.

The editor code and the embedded Air96 profile have separate [license](../LICENSE) [files](../LICENSE.air96).
