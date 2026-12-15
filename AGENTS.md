# AGENTS.md

Guidance for coding agents that work in the Apfelkern repository.
Read this file first. Read [PLAN.md](PLAN.md) before you start a phase, because it holds the order of the work and the test that ends each phase.

## Project overview

Apfelkern runs the x86_64 user space of macOS on x86_64 Linux, inside a native Qt window, without processor emulation.
It builds on `ikernel`, the XNU stand-in of the iDroid project (<https://github.com/tiann/iDroid>, GPL-3.0-or-later).
iDroid runs arm64 code of iOS and macOS on arm64 Android. Apfelkern ports the same kernel to x86_64 and replaces the Android app with a desktop window.

The project has three parts:

- The kernel side (`kernel/`): `ikernel` for x86_64, a static program. It maps the macOS programs, runs their code on the processor and answers their system calls.
- The window (`shell/`): `apfelkern`, a Qt 6 program. It starts `ikernel` as a child process and shows the guest screen through the panel link.
- The firmware tool (`tools/fwprep/`): a copy of the iDroid tool, with an x86_64 path. It unpacks the firmware and prepares the shared cache.

## State of the work

Phases 0 to 6 of PLAN.md work, and phase 7 is in progress. Two roots exist under `work/`.
`work/root` is the x86_64 part of the universal firmware (macOS 27.2.1). It runs command line programs only, because its desktop programs have arm64 code only.
`work/root-intel` is Intel macOS 26.7.3 (25G342, model `MacBookPro16,2`). `launchd` boots about 140 processes in it.
The window shows the menu bar, the Sonoma wallpaper, the desktop of the Finder with the disk icon, the Dock with its icons, and the mouse pointer.
The Finder opens windows and lists folders with their icons. The menus and the keys work. Terminal starts from the Dock and runs commands. Icons in a Finder window take clicks and double clicks. Activity Monitor shows the process list and the CPU values. The to-do list is in PLAN.md, "Phase 7: The desktop in the window".
Read [docs/desktop-debugging.md](docs/desktop-debugging.md) before you continue the desktop work.

| Part | State |
| --- | --- |
| `shell/` (`apfelkern`) | Works. It starts `ikernel` on `work/root-intel`, shows the frames, and sends the mouse and the keys. |
| `kernel/stub/` (`ikernel-stub`) | Works. It serves the panel link with a test picture. It runs no guest code. |
| `kernel/arch/x86_64/start.c` | Works. It moves the host stack and reserves the high guest range before the C library starts. |
| `spikes/p0probe.c` | All probes pass in a static build, on 30 runs in a row. |
| `tools/fwprep/` | `fwprep install -arch x86_64` creates the root folder with the x86_64 cache. Its unit tests pass. |
| `kernel/` (`ikernel`) | `scripts/test-guest.sh` (8 static programs) and `scripts/test-root.sh` (20 firmware commands, on both roots) pass. |
| `guest/session/` (`apfelkern-session`) | Works. It replaces `loginwindow`, opens the user session and starts the Dock and the Finder. `fwprep` installs it under the name `loginwindow`, because `WindowServer` asks for this name. |
| Keys, wheel, right mouse button | Work with scripted input (`scripts/dev/input.py`). Not tested in the real window. |
| `thread_get_state` | Written, not reached by a test. |
| AVX machine context for the guest | Not written. |

## Rules that do not change

- Nothing of Apple. Never commit firmware, shared caches, plists, device trees, keys, or anything that comes out of a firmware image. `work/` holds such files and Git ignores it.
- Clean-room code. Do not copy code from the APSL sources of Apple (XNU, dyld, libdispatch). Read them to understand behavior, then write new code. Interface names, call numbers and struct layouts are permitted when the file states their origin.
- License. Every new source file starts with `SPDX-License-Identifier: GPL-3.0-or-later` (line 2 after a `#!` line). Files under `tools/fwprep/aea/` keep `MIT`.
- Copies from iDroid keep their path, their SPDX line and their notices. The commit message states the iDroid commit, for example "from iDroid bb5e85d kernel/ipc.cpp".
- A change inside a copied file is small and has a comment that starts with `Apfelkern:`. Put new x86_64 code in a new file where that is possible (`kernel/arch/x86_64/`, `tools/fwprep/x86_64.go`).
- Match XNU and the firmware. Judge a change by what the firmware does. Use iDroid `tests/abi/` to compare with real XNU.
- `tools/fwprep` is the one place that prepares firmware. Do not write a second tool or a script that changes the root.
- The panel link protocol (`link/panel_link.h`, from iDroid `kernel/hostlink.h`) stays compatible with iDroid. Add messages, do not change the existing ones.
- Commit only when the user asks. Never commit anything under `work/` or `build/`.

## Repository map

| Path | Role |
| --- | --- |
| `PLAN.md` | The phases, the copy table for each `ikernel` file, the differences between arm64 and x86_64, the risks |
| `kernel/CMakeLists.txt` | The kernel side, its own CMake project, built with the Android NDK for x86_64 |
| `kernel/*.cpp`, `kernel/gen/` | The `ikernel` sources of iDroid `bb5e85d`, with x86_64 code under `#ifdef __x86_64__`. The kernel parts of later iDroid commits are merged, up to `9fdb11a` (14 December 2026). The commit message of each merge names the iDroid commits that it takes and the ones that it leaves out. |
| `kernel/arch/x86_64/` | Processor code: `start.c` (ELF entry point of every kernel-side program), `entry.S`, `trap.cpp`, `regs.h`, `commpage.cpp`, `sidt.cpp` (the processor number of malloc with no trap). Also `hostnet.cpp`, which writes the network of the host to a file of the root. `hosttime.cpp` points the two time zone links of the root at the zone of the host. `rootless.cpp` tells a daemon the storage class of a protected folder. `mappedpath.cpp` finds the path of a file that the process mapped or holds open. |
| `guest/session/` | `apfelkern-session`: Apfelkern code that runs inside macOS. `session.c` opens the graphical session of the user in the place of `loginwindow`. `clipboard.c` is the guest side of the shared clipboard, which the program runs in a second process. `network.c` gives `configd` the address and the DNS servers of the host. |
| `tests/guest/` | Static x86_64 test programs in assembly. Exit status 0 means pass. |
| `kernel/stub/` | `ikernel-stub`, built with the host compiler |
| `shell/` | The Qt window: `MainWindow` (process, log), `PanelLink` (protocol), `PanelView` (picture, input), `Configuration` and `ConfigurationDialog` (what the user chose, kept in `~/.config/Apfelkern/Apfelkern.conf`), `ClipboardShare` (the host side of the shared clipboard), `SetupAssistant` (downloads the installer package of macOS 26 and runs `fwprep intel` on it) |
| `link/panel_link.h` | The message numbers of the panel link, plain C, for both sides |
| `scripts/dev/` | Debug tools for a running boot: picture, input, named stacks, code of a cache image |
| `docs/desktop-debugging.md` | The debug methods and the findings of the desktop work |
| `tools/fwprep/` | The firmware tool (Go, cgo for LZFSE). Apfelkern files: `x86_64.go` (x86_64 cache, Rosetta cryptex), `intel.go`, `intel_cryptex.go`, `intel_registry.go`, `intel_session.go`, `intel_hardware.go` and `intel_rootless.go` (the Intel installer package, its cryptex, the registry of the Intel Mac, the install step of the session program with the desktop defaults, the parts for missing hardware that it disables, and the storage classes of the protected folders), and their tests. `appimage.go` reads a disk image with compressed chunks and its HFS+ or APFS volume, and installs the applications of it (`fwprep app`). `xip.go` does the same for a `.xip` archive (xar, pbzx, cpio), the form of Xcode. `simruntime.go` installs a simulator runtime of Xcode from its encrypted asset archive (`fwprep simruntime`). `intel_jobs.go` keeps the `launchd` jobs that the Mac firmware path of iDroid disables and that the Intel root needs (`mobileassetd`). |
| `spikes/p0probe.c` | The host probe: trap, `gs` base, address space, threads, `fork` |
| `scripts/` | Build and test scripts, the firmware download, `macho-archs.py`, `mkmacho.py` |
| `work/`, `build/` | Firmware and build outputs. Git ignores both. |

## Commands

```sh
scripts/build.sh                 # window and stub -> build/bin/apfelkern, build/bin/ikernel-stub
scripts/build-kernel.sh          # kernel side with the NDK -> build/kernel/ikernel, build/kernel/p0probe
scripts/build-fwprep.sh          # firmware tool -> build/host/fwprep
scripts/build-guest.sh           # tests/guest -> build/guest (needs clang and llvm-objcopy, no SDK)
scripts/test-guest.sh [test...]  # run the guest tests under ikernel, in the empty root work/testroot
scripts/test-root.sh             # run firmware commands under ikernel (needs work/root)
build/kernel/ikernel --root work/testroot --log trap /hello   # one program, with each system call in the log
build/kernel/ikernel --root work/root --scratch work/scratch /bin/zsh -c 'ls / | wc -l'   # a firmware program

build/bin/apfelkern                 # open the window (starts ikernel, or ikernel-stub if there is none)
QT_QPA_PLATFORM=offscreen build/bin/apfelkern --grab /tmp/x.png   # test with no display: save the first frame, quit
build/bin/apfelkern --setup         # open the setup assistant (it also opens when the window has no system to start)
QT_QPA_PLATFORM=offscreen build/bin/apfelkern --no-start --test-setup DIR --test-setup-package work/intel/InstallAssistant.pkg   # test: the whole setup into DIR with no user (3 minutes, 26 GB), exit status 0 when DIR/root exists
QT_QPA_PLATFORM=offscreen build/bin/apfelkern --grab-setup /tmp/s.png   # test: save a picture of the second page of the setup assistant, quit
QT_QPA_PLATFORM=offscreen build/bin/apfelkern --grab-configuration /tmp/c.png   # test: save a picture of the configuration dialog, quit
build/kernel/p0probe             # the host probe, exit status 0 when all probes pass
(cd tools/fwprep && go test .)   # unit tests of the firmware tool

scripts/fetch-firmware.py --out work/firmware            # download the firmware members (about 19 GB)
build/host/fwprep ls work/firmware/IMAGE.aea /PATH       # look into an image
build/host/fwprep extract IMAGE DIR PATH                 # unpack PATH of an image (PATH has no leading slash)
build/host/fwprep cacheinfo FILE                         # header facts of a shared cache
build/host/fwprep intel -root work/root-intel work/intel/InstallAssistant.pkg   # the Intel root of macOS 26 (26 GB, 3 minutes)
scripts/test-root.sh work/root-intel   # the same checks on the Intel root
build/host/fwprep intel -registry work/root-intel   # write the registry, the identity and the storage classes of the Intel root again
build/host/fwprep app -root work/root-intel IMAGE.dmg   # put the applications of a disk image or of a .xip archive into Applications of the root (-ls: only list them)
build/host/fwprep simruntime -root work/root-intel -key KEY ASSET.aar   # put a simulator runtime of Xcode into the root (KEY: the ArchiveDecryptionKey of the asset catalog, also: a .dmg with no key, -ls)
scripts/build-session.sh          # guest/session -> build/guest-session/apfelkern-session (clang, ld64.lld, python3, no SDK)
scripts/boot.sh --log trap --only loginwindow   # then: grep -a 'apfelkern-session:' work/boot/boot.log (display, spaces, windows)
scripts/sign-entitlements.py PROGRAM ENTITLEMENTS.plist   # ad hoc signature with entitlements (build-session.sh runs it)
build/host/fwprep intel -session build/guest-session/apfelkern-session -desktop work/root-intel   # make it the loginwindow job
scripts/boot.sh --log missing     # boot launchd of work/root-intel, log in work/boot/boot.log
build/bin/apfelkern --share DIR     # for one run: show this folder of the host as "Shared" on the Desktop of the guest
build/bin/apfelkern --kernel-arg --log --kernel-arg missing   # the same boot in the window: screen, log, guest processes
scripts/sym.py 0x7ff8053987e7     # name a guest address of the shared cache of work/root-intel
scripts/boot.sh ps                # the guest processes that run
scripts/boot.sh stop              # stop every process of the boot (always do this before the next boot)
build/host/fwprep install -device MacBookAir10,1 -arch x86_64 -keep \
  -firmware work/firmware -root work/root -ikernel build/kernel/ikernel   # make the root (29 GB, one minute)
scripts/macho-archs.py FILE...                           # the processor slices of Mach-O files
scripts/dev/grab.py OUT.png       # save one frame of a running boot
scripts/dev/input.py click 0.675 0.95   # send a click to a running boot (also: dclick, rclick, wheel, move, ptr, key, combo, type)
scripts/dev/stacks.py work/boot/boot.log scripts/sym.py Finder 16   # name the stacks after kill -30 HOSTPID
```

## How the kernel side is built

The kernel side uses the Android NDK with `ANDROID_ABI=x86_64`, as iDroid uses it for arm64.
A static bionic program needs only the Linux kernel, so it runs on desktop Linux unchanged.
This choice lets the `ikernel` sources of iDroid compile with the C library that they already use.
Fedora does not install a static glibc by default.

Every kernel-side program links `kernel/arch/x86_64/start.c` and uses `-static -Wl,-e,apfelkern_start`.
The result is a non-PIE program at `0x200000`, so all host code stays below 4 GiB.
The `seccomp` filter depends on this fact: it traps a system call by the address of its instruction.

## Facts about x86_64 that cost time

- The address space. macOS for x86_64 has its shared region at `0x7FF800000000` and its commpage at `0x7FFFFFE00000`. Linux puts the stack of a new process in the same range. `start.c` copies the start block to a new stack below `0xE0000000`, unmaps the whole range and reserves it with no access. If the vDSO is in the range, `start.c` hides it from the C library.
- The guest ranges. The filter traps instructions in two ranges: from 4 GiB to `0x700000000000`, and from `0x7FF800000000` up. Host code and host mappings must stay outside both.
- The trap. A Darwin call has `rax` = class << 24 or number (class 1 Mach, 2 BSD, 3 machine dependent). The `SIGSYS` handler finds the number in `si_syscall` and in `REG_RAX`. It returns the result in `REG_RAX` and clears or sets the carry flag in `REG_EFL`.
- The thread pointer. macOS code reads thread data through `gs`. Linux and bionic use `fs`. Set the `gs` base with `arch_prctl(ARCH_SET_GS)` or `wrgsbase`. `fork` and new threads keep the filter. A forked child also keeps the `gs` base.
- Pages are 4 KiB on both sides. `ikernel` on arm64 uses 16 KiB guest pages (`vm::kPage`).
- The memory manager. `vm::in_guest` accepts the low range (4 GiB to 96 GiB), the high range, and the range of the nano allocator of libmalloc at `0x600000000000` (32 GiB). The page bitmap of `vm.cpp` covers the low range only, so `vm::mark` ignores the high range.
- The shared folder. `ikernel --share HOSTDIR GUESTPATH` makes one folder of the host a folder of the guest. `path::resolve` maps the guest path to the host folder, and `path::to_guest` maps a host path back. Use `path::to_guest` and not a comparison with `path::root()`, because a file of the shared folder is not under the root. Its files belong to the user 501.
- Storage classes. macOS protects some folders, and each has a storage class (a name for the programs that can write to it). `fwprep intel` reads the classes from `System/Library/Sandbox/rootless.conf` of the root and writes each one into the attribute `user.com.apple.rootless` of the host folder. `rootless.cpp` answers the question of a daemon from that attribute. `xpcroleaccountd` needs the class `RoleAccountStaging`, or no XPC service with a role account starts. Run `fwprep intel -registry` on a root that an older `fwprep` made.
- Exec in place. `xpcproxy` starts each XPC service with `posix_spawn` and the flag `POSIX_SPAWN_SETEXEC`. `proc.cpp` forgets the work threads of the old program there, as `execve` does. The other threads of the old program are not stopped.
- Scripts. `proc.cpp` starts a file that begins with `#!` through its interpreter, as XNU does (`kernel/arch/x86_64/script.cpp`). The installer of macOS runs the scripts of a package this way.
- The volume group. The System volume and the Data volume have the same `VolGroupUUID` in the registry. The installer of macOS reads it and then puts the system files of a package under `/Library/Apple`. Without it, the installer moves them into `/System` and gets `EROFS`.
- Firmlinks. Some folders under `/System` and `/usr` are on the Data volume of a Mac (`/usr/share/firmlinks`). `d::is_macos_sealed_guest_path` lets a program write to them.
- The disk layout. The Intel root has the layout of an Intel Mac: the physical store `disk0s1`, an `AppleAPFSContainerScheme`, the container disk `disk1` (`AppleAPFSMedia`), and the volumes `disk1s1` to `disk1s6` (`intelDiskLayout` in `intel_registry.go`). The identity key `apfs_container=disk1` makes the kernel use these names in its mount table. `storagekitd` looks for the physical store two levels above the whole disk of a volume. With the iDroid layout it found none and tried again without end, which cost 70% of one core on an idle desktop. Each APFS volume has a `VolGroupUUID` (the zero UUID outside the System and Data group), or libAPFS fails and `storagekitd` crashes.
- The color space of the display. The display of the Intel root has an EDID with the primaries of Display P3 (`intelEDID` in `intel_registry.go`). Without it, QuartzCore converts each P3 picture, such as the wallpaper, to 16-bit floats, and WindowServer converts each pixel in software when it draws. The Sonoma wallpaper then cost about 35 seconds of CPU time in each boot, half of the CPU time of the whole boot.
- Disk Arbitration. `diskarbitrationd` drops a medium that lacks one of 12 properties, an `IOMediaIcon`, a valid `UUID`, or a parent of the class `IOBlockStorageDevice`. `completeMedia` and `addDiskDevice` in `intel_registry.go` give the registry these parts. A program that gets no description of its volume can stop at its start, as Xcode does.
- The probe of a volume. `diskarbitrationd` runs `apfs.util` for each volume and marks the volume as mounted only after that. The probe needs four things. The volume has a `Content Hint` in the registry. The kernel fires the kevent signal filter for `SIGCHLD` (`kevent.cpp`, the other signals never fire). `fskitd` runs, which needs the registry node `com_apple_filesystems_lifs`. The kernel answers each call to that driver with zeroes. Without a finished probe, the installer of macOS shows no destination disk.
- Send rights. A message that a task sends through a send right holds one send right of its destination port. The receive path gives it back (`prepare_copyout_msg` in `ipc.cpp`), so the port can reach zero send rights and `MACH_NOTIFY_NO_SENDERS` fires. `diskarbitrationd` needs this notice to drop the session of a client. `storagekitd` opens about 30000 sessions after each boot. Without the notice, the kevent table (`kMaxKnotes`) was full after two minutes.
- The main port of IOKit. Each process has one (`io_main_port` in `mig.cpp`). IOKit does not release it after each call, so a new port for each request filled the port table (`ipc: out of ports`).
- Read events of a socket. `kevent.cpp` arms a socket again as soon as a level event leaves, so the knote can become active a second time for data that the program then reads. `produce` drops such an event when the socket has nothing to read. Without this, two `getaddrinfo` calls at the same time in one process did not return, because libinfo reads with a blocking call after the event.
- `sendfile`. `bsd_net.cpp` answers it with the `sendfile` of Linux. It returns `ENOTSOCK` when the target is not a socket. Node needs this error to copy a file, because libuv tries `sendfile` first.
- The responsible process. `tccd` asks the Quarantine policy for the responsible process of each client, with an audit token (`__mac_syscall`, call `0xb6` in `bsd.cpp`). Without an answer, `tccd` refuses the request and CoreSimulator cannot start `launchd_sim`.
- The iOS simulator. `fwprep simruntime` installs the runtime. `xcrun simctl boot` then starts `launchd_sim` and the iOS processes, and `xcrun simctl io booted screenshot` saves the screen. Five parts of the kernel serve it. `fcntl` 83 tells dyld the signed range of `dyld_sim`. An allocation can use the whole low range, because a simulator process maps several hundred libraries one by one. `task_threads` and `thread_info` answer for the own task (`mig.cpp`), or each daemon stops with "task_threads failed". `fsgetpath` finds a mapped file (`mappedpath.cpp`), because dyld reads a null string when the path of the simulator cache is unknown. `O_SYMLINK` opens a folder as a normal folder (`darwin.cpp`), because the helper of `installd` lists the folder of the app through such a descriptor. With an `O_PATH` descriptor the list was empty, and the install failed with "Info.plist missing".
- Ending a job. `launchd` ends a job with `proc_terminate` or `proc_terminate_delegate` (`proc_info` calls 7 and 20 in `bsd_proc.cpp`). Both send SIGTERM and return the signal. A daemon often ignores SIGTERM and waits for it with a dispatch source (`EVFILT_SIGNAL`). Linux drops an ignored signal, so `signals.cpp` catches a watched signal on the host and counts it for the knote. `kill` of a process that ended and was not collected succeeds, as on XNU. Without these three parts, `xcrun simctl shutdown` did not return.
- Debug probes. `--probe ADDR:HITS` with `--only NAME` and `--probe-after 60` prints the registers when a program reaches an address. This works on x86_64.
- Static programs. `proc.cpp` starts a program with `LC_UNIXTHREAD` at its own entry point, with no dyld and no shared cache. iDroid has no such path.
- The time of day. `commpage.cpp` writes one time stamp for `gettimeofday` when a process starts, and the stamp has no end. The guest computes the time from it with no system call. A step of the host clock does not reach a process that runs.
- The time base. `mach_absolute_time` counts nanoseconds on x86_64 (`commpage.h`, timebase 1/1). libsystem computes it from the time stamp counter and the commpage. `commpage.cpp` measures the counter rate once at start, and `commpage::absolute_time` uses the same formula.
- Fast system calls. The loader rewrites the `syscall` sites of libsystem_kernel and the cache dyld to jump to `idroid_fast_syscall_entry` (`entry.S`). The offsets in `entry.S` match `ThreadHost` and the bionic `ucontext_t`. `signals.h` asserts them. `APFELKERN_NO_FAST_SYSCALL=1` turns the rewrite off.
- Fast system calls in the iOS simulator. `dyld_sim` maps the simulator cache itself with `mmap`. `do_mmap` calls `loader::note_code_mapping` for each code mapping, and that function rewrites the stubs of the simulator `libsystem_kernel` when the text that holds them is mapped. The trampolines are at the end of the hole after that text. A program that `xpcproxy` starts in place keeps the trampolines of the old program, and the rewrite writes them again. The rewrite saves about 10% of the boot time of the simulator and about 20% of its CPU time after the boot.
- The processor number of malloc. `libsystem_malloc` reads the processor number with `sidt` at each allocation. A host processor with UMIP traps this instruction, and Linux emulates it in 866 ns with the limit 0. The loader rewrites the 20 sites of the shared cache into `and dword m, 0`, which has the same length and gives the same 0 with no trap (`kernel/arch/x86_64/sidt.cpp`). This cut the CPU time of a boot by 40%. Where the host has `rdpid` and each possible processor number is below the processor count of the guest, the two forms of the nano allocator and `rack_get_thread_index` read the true processor number with `rdpid` instead, because Linux keeps it in `TSC_AUX`. `APFELKERN_NO_RDPID=1` keeps the 0, and `APFELKERN_NO_SIDT_REWRITE=1` turns the whole rewrite off.
- The limit of open files. `main.cpp` raises the soft limit of open files to the hard limit. The kernel keeps its own descriptors at numbers from 900 and from 2000 (`fileport_makeport`). A program that the desktop starts has a soft limit of 1024, and no descriptor could then pass in a message. `diagnosticd` got no socket from `launchd`, `biomed` crashed with an exception, and `usbmuxd` ended. A test from a shell with a high limit does not show this. Use `ulimit -Sn 1024` to test as the desktop does.
- Agents of missing hardware. `fwprep` takes `WiFiAgent` and `cloudpaird` out of the Intel root (`intelDisabledAgents` in `intel_jobs.go`). Each one ended at its start, because `wifid` and `bluetoothd` do not run, and `launchd` started it again every 10 seconds.
- XPC activities. The Mac path of iDroid takes `LaunchEvents` out of each agent outside `macCoreAgents`, and with it the `com.apple.xpc.activity` events (the criteria of its background activities). `diagnostics_agent` checks in to its activity and reads the criteria with no test for NULL, so libxpc stopped it with `SIGILL` in each boot. `intelActivityJobs` in `intel_jobs.go` gives such a job its activity events back.
- `ILOG` does not evaluate its arguments when its log group is off. Never put a call with an effect into its argument list. The `sidt` rewrite once ran only with `--log load`, so each test boot had it and the window did not. Measure a change in a boot without `--log` as well.
- Large copies of memory. `mach_vm_copy` of a large range makes one copy-on-write snapshot (`memobj::vm_copy`), and a memory entry of the target then shares it. The source can be several readable host mappings. Before, a source of two mappings took a plain byte copy, and each memory entry of the target copied the bytes again. `lsd` gives its 9 MB database to each client this way, and this cost it 215,000 page faults in each boot.
- Close-on-exec. An exec here loads the new program in place, so the host closes no descriptor. `cloexec.cpp` notes each descriptor that the guest marks close-on-exec, and `exec_image` closes those. The host flag alone does not tell, because the kernel sets it on its own descriptors too. Without this, `git clone` over HTTPS stopped: the child kept the write end of the pipe with which git waits for the exec of its helper.
- Host calls in the dispatch path are expensive. Each one passes the `seccomp` filter. Do not add one to `trap::dispatch`.
- Claims of fixed addresses. A fixed `vm_map` and an `mmap` with an address hint take their pages with `vm::claim`, which tests and marks the page bitmap in one step under its lock. With `is_free` and `mark` apart, an allocation of another thread got the same pages. libmalloc of `SWBBuildService` grew a block in place, and the release of that block took the memory of another block away. Xcode builds then failed with a crash of the build service.
- `execve`. `vm::reset_keeping` must not walk the kept cache ranges of the high range. The page bitmap ends at `kGuestHi`.
- The page size answers. iDroid has the constant 16384 in some answers to the guest (`hw.pagesize`, `host_page_size`). Use `vm::kPage`. A guest that believes in 16 KiB pages unmaps its own memory.
- The identity. `hw.machine` is `x86_64`, `hw.cputype` is 7. What a translated process reads on a real Mac is not recorded yet.
- Signal frames. `signals.cpp` gives the guest the FXSAVE image (x87 and SSE). It keeps the upper halves of the AVX registers in its own part of the frame (`DarwinSigFrame.ymmh`) and restores them in `sigreturn`.
- Guest assembly. Labels in `tests/guest/*.S` start with `L`. Other labels leave relocations that `mkmacho.py` does not resolve.
- A dynamic host program does not work with the filter. Its libraries map above 4 GiB and its own system calls trap.

## Facts about the tools

- A pipe hides the exit status. `command | tail` returns the status of `tail`. Write the output to a file under `work/` and print the status.
- `scripts/fetch-firmware.py` compares the stored (compressed) size of each ZIP member. The device tree is 43125 bytes stored and 43208 bytes after inflation.
- The firmware is the universal Mac IPSW (macOS 27.2.1, 26B131). The image `141-12278-177.dmg` (`Cryptex1,RosettaOS` in the build manifest) holds the x86_64 cache and libraries. The image `141-12293-176.dmg.aea` (`Cryptex1,SystemOS`) holds arm64e code only.
- The x86_64 cache is `dyld_shared_cache_x86_64` with six subcaches, 6.4 GB. `fwprep install -arch x86_64` unpacks it to `System/Volumes/Preboot/Cryptexes/OS/System/Library/dyld` in the root and leaves out the `aot_shared_cache` files.
- Always pass `-keep` to `fwprep install`. Without it, the command deletes the downloaded images.
- A guest fault prints the registers and a backtrace. To read the code at a cache address, subtract the base of the subcache mapping (`--log load` prints them) and disassemble the file with `objdump -D -b binary -mi386:x86-64`.
- The firmware download takes long (about 19 GB). The script resumes a `.part` file. Do not delete `work/firmware/`.
- The cache rebase is not idempotent. `fwprep` writes `apfelkern-prepared` beside a prepared x86_64 cache and refuses a second run.
- `gofmt -l` reports `macos.go`. That file comes from iDroid unchanged. Leave it.
- Toybox, `adb` and the Android app gotchas of iDroid `AGENTS.md` do not apply here.
- Read the iDroid sources in a local clone of the iDroid repository. Do not change that clone.
- `scripts/build.sh` builds the window only. After a kernel change, run `scripts/build-kernel.sh`.
- After `scripts/build-session.sh`, install the session program in the root with `fwprep intel -session` (see the commands).
- The window and `scripts/boot.sh` use the same root and scratch folder. Run only one of them at a time.
- The window reads the configuration of the user. In a test, set `XDG_CONFIG_HOME` to an empty folder, so that the test has the defaults and does not read or change the file of the user. `--kernel SCRIPT` with a script that writes its arguments to a file shows what the window gives the kernel.
- Run all four test commands after a kernel change: `go test .` in `tools/fwprep`, `scripts/test-guest.sh`, `scripts/test-root.sh`, and `scripts/test-root.sh work/root-intel`.
- The setup assistant makes the root as `DIR/root.part` and renames it to `DIR/root` at the end. So a folder with the name `root` is always complete. `--setup-url URL --setup-size BYTES` point the download at a test server. Run a setup test in a folder under `work/`, with `XDG_CONFIG_HOME` set, because the assistant writes the new root folder into the configuration.
- Web requests use a generic client name and carry no name of the user or the project.

## Where to read more

| Task | Read |
| --- | --- |
| The order of the work, the to-do list, what to copy from iDroid | [PLAN.md](PLAN.md) |
| How to debug the desktop, what the login needs, the known state of the picture | [docs/desktop-debugging.md](docs/desktop-debugging.md) |
| How `ikernel` works, file by file | iDroid `docs/architecture.md` |
| `ikernel` options (`--log`, `--probe`, `--scratch`) | iDroid `docs/development.md` |
| The panel link and the other host links | iDroid `kernel/hostlink.h` |
| How to compare a kernel behavior with real XNU | iDroid `tests/abi/README.md` |
| License and clean-room policy | iDroid `CONTRIBUTING.md` |
| The Mac firmware path of `fwprep` | iDroid `tools/fwprep/macos.go`, `install.go` |

## Writing style

Write documents, commit messages and user-visible text in plain English: short sentences, active voice, simple tenses.
Use "make sure that" for check and verify. Use "configuration" for config and settings.
Do not use bold text, semicolons or em-dashes in documents.
