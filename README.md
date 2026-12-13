# Apfelkern

Apfelkern runs the x86_64 user space of macOS on x86_64 Linux in a Qt window, without processor emulation.
It builds on `ikernel` from the [iDroid](https://github.com/tiann/iDroid) project. `ikernel` answers the system calls of Apple programs in place of XNU.
The name is the German word for the seed of an apple. "Kern" is also the German word for kernel.

![The macOS desktop in the Apfelkern window: menu bar, wallpaper, disk icon and Dock](docs/images/desktop.jpg)

The picture shows the guest screen of Intel macOS 26.7.3 on Fedora Linux, on 2026-12-13.
The desktop in the picture is the work of Apple. It comes from the firmware that the user supplies. The repository contains no part of it.

## Features

These parts of macOS work in the window:

- The desktop with the menu bar, the wallpaper and the disk icon
- The Dock with its icons and labels
- Finder windows with folders, icons and menus
- Clicks, double clicks, the right mouse button and the wheel
- The keyboard, with typed text and Command keys
- Terminal with `zsh` and the command line programs
- TextEdit and System Settings
- Activity Monitor with the process list and the CPU values
- The time zone of the Linux host in the menu bar clock
- The login keychain of the user
- The network, with name resolution through the DNS servers of the host
- Copy and paste of plain text between Linux and macOS
- Drag and drop install: drop a `.dmg` or a `.xip` on the window, and its application goes into Applications
- Shared folders: a folder of Linux shows as "Shared" on the macOS Desktop
- Google Chrome, installed from its disk image
- A setup assistant that downloads macOS and makes the system
- A configuration dialog for the root folder, the screen size, the refresh rate and the shared folder

Sound, Spotlight search, `ping` and programs that draw with Metal do not work yet.

## What works today

- `apfelkern`: the Qt window. It starts a kernel process, shows its screen, sends input and shows its log.
- `ikernel`: the kernel for x86_64. It runs command line programs of the macOS firmware, for example `zsh`, `perl`, `ruby` and `curl`. It boots `launchd` of Intel macOS to about 140 processes.
- The desktop: the menu bar, the Finder with its windows, the Dock and Terminal work. The work on the desktop is in progress.
- `apfelkern-session`: a program that runs inside macOS. It opens the user session in place of `loginwindow`.
- `ikernel-stub`: a stand-in for `ikernel`. It sends a test picture and logs the input. It runs no guest code.
- `fwprep`: the firmware tool. It unpacks the firmware images and prepares the x86_64 shared cache.
- `p0probe`: a probe that tests what the Linux host permits.

## Build

The window needs CMake, Ninja, a C++20 compiler and the Qt 6 development packages.
On Fedora, the packages are `cmake`, `ninja-build`, `gcc-c++` and `qt6-qtbase-devel`.
The kernel needs the Android NDK. `scripts/build-kernel.sh` finds it under `$ANDROID_HOME`.
The firmware tool needs Go. The guest tests need `clang` and `llvm-objcopy`.

1. Run `scripts/build.sh` in this folder.
2. Run `build/bin/apfelkern` to open the window with the stub kernel.
3. Run `scripts/build-kernel.sh`, then `build/kernel/p0probe` to repeat the host probe.
4. Run `scripts/build-guest.sh`, then `scripts/test-guest.sh` to run the test programs under `ikernel`.
5. Run `scripts/build-fwprep.sh` to build the firmware tool.
6. Run `scripts/fetch-firmware.py --out work/firmware` to download the firmware (about 19 GB).
7. Run `build/host/fwprep install -device MacBookAir10,1 -arch x86_64 -keep -firmware work/firmware -root work/root -ikernel build/kernel/ikernel` to make `work/root`.
8. Run `scripts/test-root.sh` to run firmware commands under `ikernel`.

## Set up the desktop system

The desktop needs the system of macOS 26 for Intel Macs. The setup assistant of the window makes it.
The assistant needs the kernel, the firmware tool and the session program.

1. Run `scripts/build.sh`, `scripts/build-kernel.sh`, `scripts/build-fwprep.sh` and `scripts/build-session.sh`.
2. Run `build/bin/apfelkern`. If the window has no system to start, the setup assistant opens. You can also open it with "Set up a system…" in the toolbar.
3. Choose the download from Apple (18.4 GB), or give an `InstallAssistant.pkg` of macOS 26 that you have.
4. Choose the folder for the system. The default is `~/.local/share/Apfelkern`. The system needs 28 GB in it.
5. Wait for the download and the unpack step. If the connection breaks, the download continues. If you stop the setup, the next setup continues the download.
6. Select "Finish". The window keeps the root folder in its configuration and starts the system.

The installer package stays in the folder of the system. Apfelkern does not need it after the setup, so you can delete it.
The license of macOS permits its use on Apple-branded computers only. You decide if and where you use the software.

## Options of the window

`apfelkern` starts `ikernel` from its own folder. If that file does not exist, it starts `ikernel-stub`.

| Option | Meaning |
| --- | --- |
| `--kernel PATH` | The kernel binary to start |
| `--root DIR` | The prepared firmware folder (`ikernel --root`) |
| `--panel WxH` | The size of the guest screen. The default is `1280x800`. |
| `--port N` | The TCP port of the panel link. The default is `27042`. |
| `--kernel-arg ARG` | One more argument for the kernel. Repeat the option for more. |
| `--no-start` | Do not start the kernel when the window opens |
| `--share DIR` | For one run: show this folder of the host as "Shared" on the Desktop of the guest |
| `--setup` | Open the setup assistant |
| `--grab FILE` | For tests: save the window with its first frame to `FILE` and quit |

The last argument is the first guest program. The default is `/sbin/launchd`.

## Support the project

If Apfelkern is useful to you, you can support the work on it.
You can become a sponsor on [GitHub Sponsors](https://github.com/sponsors/m1ga).
You can also give a single amount on [Buy Me a Coffee](https://www.buymeacoffee.com/miga).

## Origin and license

Apfelkern is a changed version of parts of iDroid (<https://github.com/tiann/iDroid>).
The copies come from iDroid commit [`bb5e85d`](https://github.com/tiann/iDroid/commit/bb5e85dde574eee6d9bfb25d044f6c4ae754efa7) of 2026-12-12. The changes started in December 2026.

These parts come from iDroid:

- `kernel/` (without `kernel/arch/x86_64/` and `kernel/stub/`): the `ikernel` sources, with x86_64 code added.
- `link/panel_link.h`: from iDroid `kernel/hostlink.h`.
- `tools/fwprep/`: the firmware tool. The files `x86_64.go` and `intel*.go` are new.
- `scripts/fetch-firmware.py` and `scripts/build-fwprep.sh`: from the iDroid scripts of the same name, with changes.

A copied file keeps its path, its license line and its notices. A comment that starts with `Apfelkern:` marks each change in a copied file.
The Git history states the source of each file.

Copyright (C) 2026 the iDroid authors, for the parts that come from iDroid.
Copyright (C) 2026 the Apfelkern authors, for the changes and the new files. The Git history names the author of each commit.

Apfelkern is free software. You can redistribute it and modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. See [LICENSE](LICENSE).
Apfelkern is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY, without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
Each source file names its license on its first line (`SPDX-License-Identifier`).

`tools/fwprep/aea/` is the work of blacktop, under the MIT license. See [its LICENSE](tools/fwprep/aea/LICENSE).

`kernel/gen/` holds names of system calls and MIG routines from the tables in the open source XNU of Apple.
The repository contains no firmware and no code of Apple. Do not add firmware, keys or code from the APSL sources of Apple.

## Names and trademarks

The license of iDroid gives no right to the name "iDroid" or to its picture (iDroid `TRADEMARKS.md`). For this reason, the project has its own name and uses no picture of iDroid.
Apfelkern is not affiliated with iDroid, and the iDroid project did not make, test or endorse it.

Apple, Mac, macOS and Finder are trademarks of Apple Inc. Linux is a trademark of Linus Torvalds. Qt is a trademark of The Qt Company Ltd.
Apfelkern is not affiliated with Apple and Apple does not endorse it.
You get the macOS firmware from the servers of Apple. It is software of Apple under the license of Apple. You are responsible for compliance with that license.
