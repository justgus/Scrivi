# Scrivi — Linux Rig Setup (Oathkeeper), v0.1

**Status:** Living document · **Created:** 2026-08-29 (EP-038 / SP-123, T-0476 DoD)
**Scope:** the **runnable steps** that stand up a native Linux test rig for Scrivi.

⚠️ **This document exists so the NEXT rig EXECUTES these steps rather than re-deriving them**
(Porting Outline §9). ⚠️ **It is written AS RUN, on 2026-08-29, not reconstructed from memory** —
reconstructing setup steps a sprint later is how a "reusable procedure" becomes fiction.

⚠️ **INCOMPLETE BY DESIGN.** §7 (drive dismount) is **not yet written** — it is SP-124's work
(T-0477), and writing it now would be from documentation rather than from a real drive pull, which is
the entire reason EP-038 exists.

> ⚠️ **NO credentials in this file.** Passwords, private keys, hostnames and IPs are infrastructure,
> not documentation. Where a step needs one, it says so and stops.

---

## 0. What this rig is FOR, and what a container cannot do

✅ **A container is faster for build + smoke work and never touches a real display.** Use it for that.

⚠️ **The rig exists for what the container is STRUCTURALLY BLIND TO:**

| | Real USB unplug | Docker bind-mount stop |
| - | --------------- | ---------------------- |
| Open file descriptors | ⚠️ **`EIO` / `ESTALE`** | cleanly gone |
| `/proc/mounts` entry | ⚠️ **vanishes, possibly leaving a stale mount point** | never existed as a volume |
| Kernel events | ⚠️ **udev / uevent traffic** | none |
| Partial writes in flight | ⚠️ **may be torn** | not exercised |

⚠️ **Plus: a real display.** ⚠️ **`Xvfb`/`x11vnc` are the CONTAINER's headless answer and are NOT
installed on the rig.**

---

## 1. Host — as built

| | |
| - | - |
| **Hostname** | `oathkeeper` |
| **OS** | Ubuntu **26.04.1 LTS** |
| **Arch / CPU** | x86_64, **12 cores** |
| **Network** | same /24 as the workstation |
| **Remote desktop** | GNOME **Remote Login** (`gnome-remote-desktop --system`) over **RDP** |
| **Client** | **FreeRDP** (`sdl-freerdp`) on macOS — `brew install freerdp` |

⚠️ **Remote Login, NOT Desktop Sharing.** ✅ **Remote Login spawns its OWN session and leaves whoever
holds `seat0` undisturbed** — that is why it was chosen. ⚠️ **Do not switch to user-level Desktop
Sharing, which mirrors the physical screen.**

⚠️ **The box SLEEPS.** ⚠️ **A failed ping, closed port 22, and an incomplete ARP entry mean ASLEEP,
not broken.** ⚠️ **Do not diagnose it as down.**

---

## 2. Access — the four things that each blocked this once

⚠️ **Every one of these cost a debugging session. They are listed in the order they bit.**

1. ⚠️ **Apple's Windows App CANNOT connect at all.** GNOME Remote Login answers with an RDP *server
   redirection* PDU (`LB_TARGET_CERTIFICATE`); the macOS Windows App does not follow it and the
   handoff dies as `ERRINFO_LOGOFF_BY_USER`. ✅ **FreeRDP follows it.** ⚠️ **The binary is
   `sdl-freerdp`** (SDL/Metal, no XQuartz); there is no `xfreerdp3`.
2. ⚠️ **RDP credentials are SEPARATE from the system login.** Passwordless SSH is irrelevant to them.
   `sudo grdctl --system rdp set-credentials <user> <pw>`; verify with
   `sudo grdctl --system status --show-credentials`. ⚠️ **`(null)` means every client is denied.**
   ✅ **The RDP username is arbitrary and need not be a system account.**
3. ⚠️ **The daemon reads credentials ONLY at startup.** After `set-credentials`,
   `sudo systemctl restart gnome-remote-desktop` — otherwise it keeps logging
   *"Credentials are not set, denying client"*.
4. ⚠️ **Two-stage login is BY DESIGN.** The RDP credentials authenticate to the machine; GDM then
   asks which account's session to start and wants the real system password.

### 2.1 ⚠️ SSH: a DEDICATED key is not offered by default

⚠️ **The rig's key was created with a non-default filename** (e.g. `~/.ssh/id_ed25519_Oathkeeper`).
⚠️ **`ssh` only offers its DEFAULT names** (`id_rsa`, `id_ed25519`, …), so without a config entry it
falls through, the server rejects the defaults, and it **prompts for a password** — ⚠️ **which looks
exactly like key auth having regressed. It had not; it had never been offered.**

✅ **Fix, on the CLIENT:**

```
Host oathkeeper
    HostName oathkeeper
    User <account>
    IdentityFile ~/.ssh/<the dedicated key>
    IdentitiesOnly yes
```

⚠️ **`IdentitiesOnly yes` matters** — otherwise ssh offers the other keys first and those failures
count toward the server's `MaxAuthTries`.

⚠️ **A key's COMMENT is a label, not evidence of origin.** ⚠️ **Compare FINGERPRINTS against
`~/.ssh/*.pub`** — a comment reading another machine's name proves nothing.

### 2.2 ✅ THE CONNECT COMMAND — ⚠️ **the one you will come back for**

✅ **This is the command. Everything it needs lives in the file:**

```bash
sdl-freerdp /args-from:file:$HOME/.scrivi-rdp-creds
```

⚠️ **`/args-from` CANNOT be combined with any other argument** — not even `/clipboard`. FreeRDP
rejects the whole line with *"can not be used in combination with other arguments"*. ✅ **Anything you
want added goes IN THE FILE.**

⚠️ **The file takes ONE ARGUMENT PER LINE.** ⚠️ **A single space-separated line FAILS**, and the error
names only the first option, which reads like `/v:` being malformed rather than the format being
wrong:

```
[ERROR] parse_command_line: Command line parsing failed at 'v' value
        '192.168.1.165 /u:rdp-user /p:Grindelwald /cert:ignore /size:2560x1440 /smart-sizing'
```

✅ **`~/.scrivi-rdp-creds` (mode `0600` — it holds the password):**

```
/v:192.168.1.165
/u:rdp-user
/p:Grindelwald
/cert:ignore
/size:2560x1440
/smart-sizing
/clipboard
```

⚠️ **Corrected 2026-09-08.** ⚠️ **The file had been one-line since it was created (2026-08-27) and had
therefore NEVER worked** — every real connection in shell history used the explicit form below. ⚠️ **So
a `/args-from` failure is not a regression; it had simply never run.**

✅ **Known-good fallback**, if the file form ever misbehaves:

```bash
sdl-freerdp /v:oathkeeper /ipv4 /u:rdp-user /p:Grindelwald /cert:ignore \
  /size:2560x1440 /smart-sizing /clipboard
```

⚠️ **`/v:` in the file is the IP, not the hostname.** ⚠️ **If the rig's address moves, the failure will
look like the rig being DOWN rather than the address being stale** — ✅ **check `ping oathkeeper`
before diagnosing anything else.**

⚠️ **Expect the two-stage login** (§2, item 4 — GDM asks for the real system password after the RDP
credentials) and ⚠️ **do NOT quit with `Cmd+Q`** (§2.3).

---

### 2.3 ⚠️ Right-Shift + D DISCONNECTS the session

⚠️ **`sdl-freerdp`'s shortcut modifier defaults to `KMOD_RSHIFT` ALONE**, with single-letter actions:
⚠️ **`D` disconnect**, `M` minimize, `G` grab, `Return` fullscreen. ⚠️ **In a writing application,
where capitals are constant, this fires by accident.** Observed 2026-08-29:

```
[handleEvent]: <KMOD_RSHIFT>+<SDL_SCANCODE_D> pressed, disconnecting RDP session
```

✅ **It disconnects the CLIENT, not the session** — reconnecting resumes where you were.

✅ **Fix — `~/.config/freerdp/sdl-freerdp.json` on the CLIENT** (⚠️ **these are JSON-config options,
NOT command-line flags**):

```json
{ "SDL_KeyModMask": ["KMOD_RSHIFT", "KMOD_RCTRL"] }
```

⚠️ **When a session dies mid-pass, SUSPECT THIS FIRST and read the client log** — it names the
keypress explicitly.

⚠️ **`Cmd+Q` freezes the client** (SDL's quit path deadlocks against a live redirected session).
✅ **Close the window, or `Ctrl+C` in the launching terminal**; `pkill -f sdl-freerdp` if hung.

---

## 3. Toolchain — as installed 2026-08-29

⚠️ **`sudo` requires a password on this rig**, so ⚠️ **the package install must be run BY A HUMAN at
the machine**, not over SSH.

```bash
sudo apt-get update && sudo apt-get install -y \
    build-essential cmake ninja-build git ca-certificates libssl-dev \
    qt6-base-dev qt6-declarative-dev qt6-svg-dev qt6-pdf-dev \
    qml6-module-qtquick qml6-module-qtquick-controls \
    qml6-module-qtquick-templates qml6-module-qtquick-layouts \
    qml6-module-qtquick-window \
    qml6-module-qtqml-workerscript qml6-module-qtqml-models \
    libgl1-mesa-dev
```

⚠️ **`libssl-dev` is NOT optional** — `EncryptedFileSecureStore` needs it, and omitting it is what
failed the first SP-122 container attempt.

⚠️ **DROP `xvfb`, `x11-utils`, `x11vnc`** — those are the container's headless answer. ⚠️ **The rig
has a real display; installing them invites a headless run that does not satisfy the AC.**

### ✅ Versions that actually landed

| | Container (24.04) | **Oathkeeper (26.04.1)** |
| - | ----------------- | ------------------------ |
| CMake | 3.28.3 | **4.2.3** |
| GCC | 13.3.0 | **15.2.0** |
| Qt | 6.4.2 | **6.10.2** |
| OpenSSL | — | **3.5.5** |

⚠️ **The rig is SIX Qt minor versions and TWO GCC generations ahead of the container**, and the CMake
pin is a `6.4` floor (`platforms/linux/CMakeLists.txt:17,20`).

✅ **RULED 2026-08-29: install the distro's Qt and TREAT THE DELTA AS A FINDING.** ⚠️ **The pin is NOT
raised** — that would break the 24.04 container. ✅ **The divergence is a feature: it exercises
version-sensitivity the container can never show.** ⚠️ **Any behavioural difference between rig and
container is an ISSUE TO FILE, never a discrepancy to reconcile away.**

⚠️ **CMake 4 dropped support for `cmake_minimum_required` below 3.5, and nlohmann/json 3.11.3 declares
`VERSION 3.1...3.14`.** ✅ **The RANGE syntax saved it** — CMake read the upper bound as the policy
version. ⚠️ **A future dependency without a range WILL fail here.**

---

## 4. Source, build, test

⚠️ **Working trees live under `~/Dev/`, NEVER in `$HOME`** (user instruction 2026-08-29).

```bash
# Repo at ~/Dev/Scrivi
cd ~/Dev/Scrivi
cmake -S . -B build-native -G Ninja \
      -DSCRIVI_BUILD_LINUX=ON -DSCRIVI_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-native --parallel
ctest --test-dir build-native            # expect 571/571, run NON-ROOT
```

⚠️ **Debug, on every platform, until Scrivi reaches its release state** (user, 2026-10-17: *"all builds on all platforms
should be Debug until we actually reach the release state."*). Until 2026-10-17 this step said Release.

✅ **Linux smokes** (each needs its `.sh` wrapper, not the bare binary):

```bash
for sh in platforms/linux/tests/*.sh; do
  n=$(basename "$sh" .sh)
  bash "$sh" "./build-native/platforms/linux/scrivi_linux_${n}"
done                                     # expect 18/18
```

⚠️ **Run `ctest` NON-ROOT.** ⚠️ **"The image built" has never meant the suite ran**, and root masks
real permission behaviour.

⚠️ **A CMake build tree does NOT survive being moved** — `CMakeCache.txt` bakes absolute paths, so
`ctest` keeps reporting the OLD directory after a `mv`. ✅ **`rm -rf` the build dir and reconfigure**
(~2 minutes on 12 cores). ⚠️ **Never try to patch the cache.**

### ⚠️ Transferring source without git credentials on the rig

✅ **Executables and sources can be shipped over SSH**, which avoids putting git credentials on the
rig. ⚠️ **Include UNTRACKED files** — `git ls-files` alone silently omits work in progress and the
configure then fails on missing sources:

```bash
{ git ls-files; git ls-files --others --exclude-standard; } | sort -u > /tmp/filelist.txt
tar -czf payload.tgz -T /tmp/filelist.txt
```

⚠️ **macOS `tar` recreates AppleDouble `._*` files from extended attributes even after you delete
them.** ✅ **Strip them ON THE RIG after extracting**, then verify by checksum:

```bash
find <dest> \( -name '._*' -o -name '.DS_Store' \) -delete
```

⚠️ **A Mac-side build does NOT satisfy the native-build AC** — the transfer path is for iteration only.

---

## 4a. ⚠️ Confirming WHICH BUILD is on the rig

⚠️ **This has bitten once already.** On 2026-08-30 the rig was found running a **day-old binary that
predated an entire sprint** — a live pass against it would have reported on the wrong code, and there
was no way to tell from inside the app.

✅ **The app names the commit it was built from** ([T-0622], 2026-10-24): `1.0.<commits on HEAD> (<hash>)`, read
from git on every build, `-dirty` when the tree has uncommitted changes. The Apple build shows the same numbers for the
same commit.

```bash
~/Dev/Scrivi/build-native/platforms/linux/scrivi_linux --version
# Scrivi (Linux) 1.0.296 (a566a30), Qt 6.10.2
```

✅ **Also in the GUI: Help ▸ About Scrivi** — ⚠️ **deliberately NOT gated on a project being open**,
because the moment you most want to ask "is this the right build?" is at the landing screen.

⚠️ **`--version` is handled BEFORE `QApplication` is constructed**, so it works over plain SSH where
there is no `DISPLAY`.

### ✅ The deploy loop — ⚠️ **GIT IS THE DEFAULT TRANSPORT**

⚠️ **USE GIT. It is the normal way to update the rig.**

```bash
# 🍎  Mac
git push

# 🐧  rig
cd ~/Dev/Scrivi && git pull && cmake --build build-native --parallel
```

✅ **The rig stays CLEAN, so `git pull` always works and NO RESET IS EVER NEEDED.**

⚠️ **For work that is not ready for `main`, use a WIP BRANCH — NOT a file copy:**

```bash
# 🍎  Mac
git checkout -b wip/<task> && git commit -am "wip" && git push -u origin wip/<task>

# 🐧  rig
git fetch && git checkout wip/<task> && git pull && cmake --build build-native --parallel
```

✅ **Squash into a real commit on `main` when the work lands.** ⚠️ **Still no reset.**

#### ⚠️ `deploy-to-rig.sh` — the EXCEPTION, not the default

```bash
platforms/linux/deploy-to-rig.sh            # push + build + verify
platforms/linux/deploy-to-rig.sh --test     # …and ctest + the 19 smokes
```

It packages the **working tree** (⚠️ **including uncommitted and untracked files**), ships it, builds
natively, and ⚠️ **fails loudly if the deployed binary does not carry the build number it just
shipped.** Host defaults to `oathkeeper` (`SCRIVI_RIG`); path to `~/Dev/Scrivi` (`SCRIVI_RIG_PATH`).

⚠️ **IT UNTARS OVER THE CHECKOUT WITHOUT TOUCHING GIT'S INDEX.** ⚠️ **So it leaves the rig's working
tree DIRTY BY DESIGN** — tracked files overwritten, HEAD unmoved — ✅ **which is correct for its
purpose and a trap for everything else.**

⚠️ **THE FAILURE THIS CAUSES, observed 2026-09-08:**

1. ⚠️ A deploy ships the working tree; the rig's tree now diverges from its HEAD.
2. ⚠️ The work is committed **on the Mac** and pushed.
3. ⚠️ **`git pull` on the rig ABORTS** — the incoming commit touches files the deploy locally
   modified, ⚠️ **and git will not overwrite local changes it cannot reconcile.**
4. ⚠️ **The only way out is a RESET**, ⚠️ **which is exactly what git exists to make unnecessary.**

✅ **RULE: DO NOT MIX THE TWO IN ONE SESSION.** ⚠️ **Deploying uncommitted work means never pulling on
the rig; pulling means never deploying.**

⚠️ **Reserve the script for when git genuinely cannot be used** — ⚠️ **no network to the remote, or
debugging something that will never be committed.** ⚠️ **Whoever runs it should SAY SO**, because the
dirty tree it leaves is a surprise to the next person — ⚠️ **or to the same person the next day.**

✅ **Crossing back to git afterwards** (⚠️ **commit on the Mac FIRST — the reset discards the rig's
copy, and after a deploy that copy may be the only one**):

```bash
# 🐧  rig
git reset --hard origin/main
git pull
```

⚠️ **KEEP THE VERSION CHECK EITHER WAY.** ⚠️ **`git pull` does NOT rebuild, and neither does a
reset** — ⚠️ **the tree moves while `build-native/` does not.** ✅ **Rebuild, then confirm with
`scrivi_linux --version` or Help ▸ About** (`feedback_confirm_the_build_under_test`).

### ✅ The version — from git, at build time ([T-0622], 2026-10-24)

✅ **`rig-build.sh` checks that the rig's binary reports the commit just pushed**: `--version` must carry
`(<hash>)` of the Mac's HEAD, or it stops with *"DO NOT run a live pass against it"*. **Help ▸ About Scrivi** shows
the same line (⚠️ **not gated on a project being open**).

✅ **`deploy-to-rig.sh`** ships a tree without git history, so the Mac's numbers travel with it in
`.scrivi-version-override` (git-ignored); the binary reports `1.0.<count> (<hash>-dirty)` and the script checks for
exactly that. `rig-build.sh` deletes a leftover override before it builds. With neither git nor an override (the
Docker image), the version reads `1.0.0 (unknown)`.

⚠️ **Retired 2026-10-24:** the build counter (`~/.scrivi-rig-build-number`), `bump-build-stamp.sh` and the
checked-in `platforms/linux/generated/ScriviBuildStamp.hpp`. The header is now generated in the build tree by
`platforms/linux/cmake/ScriviVersion.cmake`. Two CMake-side attempts at a build-time stamp failed on 2026-08-30; why
this shape avoids both is recorded in `platforms/linux/CMakeLists.txt` ("The version").

---

## 5. Running the app

⚠️ **Launch from a terminal INSIDE the RDP session.** ⚠️ **Over SSH there is no `DISPLAY` and it will
not start** — and forcing one from SSH pushes onto someone else's session, which does not satisfy the
AC anyway.

```bash
~/Dev/Scrivi/build-native/platforms/linux/scrivi_linux
```

✅ **A desktop launcher is installed** at `~/.local/share/applications/scrivi.desktop` (and copied to
`~/Desktop/`), using the Inkwyn icon `platforms/linux/resources/inkwyn-256.png` installed to
`~/.local/share/icons/hicolor/256x256/apps/scrivi.png` (2026-11-24, [EP-060]; it replaced the Scrivi art at `512x512/`, which must
not stay: `main.cpp` asks the theme for `scrivi` BEFORE the bundled icon). Then `gtk-update-icon-cache -f -t ~/.local/share/icons/hicolor`.
✅ **Its `Name=` is `Inkwyn`** ([SP-229], the rename). The file names and the icon name stay `scrivi` (the app sets that desktop
file name, `main.cpp:82`; [EP-056] renames them with the package). On an existing launcher:
`sed -i 's/^Name=.*/Name=Inkwyn/' ~/.local/share/applications/scrivi.desktop ~/Desktop/scrivi.desktop`.

⚠️ **GNOME requires a Desktop launcher be marked trusted**, or it renders as a text file:

```bash
gio set ~/Desktop/scrivi.desktop metadata::trusted true
```

⚠️ **Running `update-desktop-database` while a session is live can cause a brief icon refresh** —
harmless, but warn the user first.

### 5.1 ✅ Measuring a load — `SCRIVI_LOAD_LOG` (permanent diagnostic, ruled 2026-10-10, SP-173 Q2)

```bash
SCRIVI_LOAD_LOG=1 ~/Dev/Scrivi/build-native/platforms/linux/scrivi_linux 2> ~/load.log
grep SCRIVI-LOAD ~/load.log
```

Each line is a load phase in **ms since launch**: the core open, the scene texts, the timeline read (all in the worker), then the
UI-thread steps, the total time spent waiting on the project lock, and "event loop idle". Off unless the variable is set; it costs
nothing then. `SCRIVI_NO_PRESENTER=1` also skips the manuscript presenter, so one build compares with and without it.
✅ Use it to answer "did this change make loading slower?" ([I-0285] AC2). For the core alone, with per-phase `strace`
attribution, use `platforms/linux/tools/sp173-load-cost-probe.sh <project>` (quit Scrivi first).
Reference (dumas over `/mnt/scrivi-net`, build 67): open ~9 s, scene texts ~5 s, timeline ~0.2 s.

---

## 6. Test data on the rig

| | |
| - | - |
| **Projects** | `~/ScriviProjects/` |
| **Worlds** | `~/ScriviWorlds/` |

⚠️ **Copies of REAL WRITING WORK.** ⚠️ **Verify a transfer by CHECKSUM, not by file count** — an
AppleDouble infestation matches on neither, but a truncated file matches on count alone.

⚠️ **A project's world binding stores an ABSOLUTE path** (`reference.lastKnownAbsolutePath`). ⚠️ **A
project copied from another machine will therefore open with its world UNAVAILABLE and links held
pending** — ✅ **correctly**, because that path does not exist on the rig.

⚠️ **There is NO relink UI on Linux as of 2026-08-29.** `relinkWorld` is bridged and unreached
(EP-035 **AC3**). ⚠️ **So a moved world cannot currently be repaired from the app** — that is
`capability_without_surface` in its exact form.

⚠️ **Opening a project WRITES to it** (a `generation` bump and a world `cachedIndex` reconcile). ✅ **It
is not a risk and touches no prose** — it is how a shared world propagates between projects — ⚠️ **but
it means "I only opened it to look" is not a read-only operation.**

⚠️ **NEVER drive the app with synthetic input (`xdotool`) while real work is open.** ⚠️ **A `ctrl+q`
that silently fails sends the next typed string INTO THE MANUSCRIPT**, and the idle-save persists it
(I-0175). ✅ **The live pass is a HUMAN pass; that is the point of it.**

---

## 7. ✅ Drive dismount and share loss — **WRITTEN FROM THE RIG (2026-09-07)**

⚠️ **Written from THREE OBSERVED EVENTS on `oathkeeper`, not from documentation.** ⚠️ **Where a
prediction failed, the prediction is recorded alongside the result** — that contrast is the point.

**Findings in full:** `platforms/linux/tools/T-0477-FINDINGS-S3.md` (physical yank) ·
`platforms/linux/tools/T-0477-FINDINGS-S2.md` (share killed at source, ⚠️ **two passes**).

### 7.1 ⚠️ The three events are DIFFERENT. Do not infer one from another.

| | **S1** clean `umount` | **S3** ⚠️ **physical USB yank** | **S2** ⚠️ **server killed** |
| - | --------------------- | ------------------------------- | --------------------------- |
| Mountpoint dir | removed | ⚠️ **REMOVED by udisks2** | ⚠️ **SURVIVES** |
| `mountpoint -q` | honest | honest | ⚠️ **LIES — says YES** |
| Directory listing | gone | gone | ⚠️ **SUCCEEDS, sizes ZEROED** |
| Call latency | normal | normal | ⚠️ **~10 s per call** |
| Core verdict | `unavailable` | ✅ **`unavailable`** | ✅ **`unavailable`** |
| Recovery | remount | replug | ✅ **AUTOMATIC, no `umount -l`** |

### 7.2 ⚠️ What a PHYSICAL YANK actually does (S3)

⚠️ **It is SILENT.** ⚠️ **No error, no warning, no kernel complaint reached the user** — the drive
*"just unmounted, which is what USB is supposed to do."*

✅ **udisks2 REMOVES the mountpoint it created** (`/run/media/<user>/<label>` vanished entirely).
⚠️ **This was NOT predicted** — the working assumption was that Linux KEEPS the mountpoint where macOS
removes it. ✅ **For an automounted volume that assumption is FALSE**, and it matters: the core's
`missing` rule needs *parent exists*, so ⚠️ **a false `missing` is NOT REACHED on this path.**

⚠️ **A HAND-MOUNTED `/mnt/<name>` behaves the OPPOSITE way** — ✅ **the directory is yours and nothing
deletes it** — ⚠️ **so the false `missing` IS reachable there.** ⚠️ **Which path you mount on changes
which defect you can hit.**

⚠️ **A read SUCCEEDED against the removed volume** for a short window (page cache / unreaped dentries),
⚠️ **long enough that the app reported the world available and an object opened successfully.**
✅ **The steady state is correct** — ⚠️ **the transient is not.** ⚠️ **Whether it decays or persists is
STILL UNMEASURED** (needs sampling ACROSS a yank).

### 7.3 ⚠️ What a SERVER GOING AWAY does (S2) — ⚠️ **the ~10-second block**

⚠️ **THE MOST IMPORTANT OPERATIONAL FINDING OF THE WHOLE SPRINT.**

⚠️ **Every filesystem call against a dead SMB share BLOCKS for ~10 s before returning `EHOSTDOWN`
(errno 112).** ⚠️ **Measured identically under `cache=strict` AND `cache=none`, with `soft` set in
both.**

⚠️ **`soft` prevents an unkillable hang. It does NOT prevent a ten-second stall.** ⚠️ **The pre-run
assumption — that hangs were an NFS-hard-mount problem and `cifs` was the safe choice — IS WRONG.**

✅ **Healthy call: 0.090 s. Degraded call: ~10 s. ⚠️ ~110× slower**, so a timeout is cheap to
discriminate. ⚠️ **The cost COMPOUNDS**: a probe making several core calls degraded to ⚠️ **43-second
intervals.**

⚠️ **CONSEQUENCE FOR ANY PLATFORM LAYER: do NOT call the core synchronously on the UI thread for world
status.** ⚠️ **A frozen UI is worse than a wrong status.**

### 7.4 ⚠️ The signals that LIE — ⚠️ **name them, as Apple's did**

| Signal | ⚠️ Verdict |
| ------ | ---------- |
| ⚠️ **`mountpoint -q`** | ⚠️ **LIES on server loss** — reported YES throughout S2 |
| ⚠️ **A directory listing** | ⚠️ **LIES** — succeeded one level deep with **ZEROED sizes**; the level below failed `EHOSTDOWN`. ⚠️ **"The world folder is still there" is DEFEATED** |
| ⚠️ **`statvfs`** | ⚠️ **LIES** — ✅ **measured SUCCEEDING on an unmounted path**, reporting the ROOT filesystem's block counts. ⚠️ **A confident success with a plausible number** |
| ⚠️ **A successful `read`** | ⚠️ **LIES transiently** — ⚠️ **S3's page-cache window**, and ⚠️ **a held FD survived `umount -l` + `losetup -D` ENTIRELY** in the container pass |
| ✅ **`st_dev` vs the parent's** | ✅ **WORKS** — ⚠️ **but proves "not a mount NOW", NOT "a volume went away"**; a directory that never held a mount matches identically |
| ✅ **`errno` — `EHOSTDOWN` (112)** | ✅ **SPECIFIC to a dead server** — ⚠️ **and currently UNUSED by `resolve`.** ⚠️ **This is the strongest unexploited signal for `offline`** |

### 7.5 ✅ `WorldStatus::offline` — ⚠️ **was never observed, then WAS.** ✅ **RULED and SHIPPED.**

⚠️ **AS FIRST WRITTEN (2026-09-07), this section read "`offline` has NEVER been observed":** ⚠️ **S2 is
the network case that DEFINES `offline`, and the core returned `unavailable`** — both passes, within
~1 s. ⚠️ **It said the finding must be RULED on, not quietly omitted.**

✅ **IT WAS RULED, AND THE RULING WAS TO MAKE IT REAL** (T-0478, 2026-09-08). ⚠️ **The reason `offline`
had never appeared was NOT that the case does not happen** — ✅ **it was that no code path could produce
it.** ⚠️ **`offline` was a documented lie: an enum value with no emitter.**

| Phase | `status` | `statusReason` | ⏱ |
| ----- | -------- | -------------- | -- |
| **BEFORE** | `available` | — | ✅ **0.087 s** |
| ⚠️ **share killed** | ✅ **`offline`** | ✅ **`hostUnreachable`** | ⚠️ **1m42.2 s** |
| ⚠️ **repeat** | ✅ **`offline`** | ✅ **`hostUnreachable`** | ⚠️ **1m42.4 s** |

✅ **Emitted from a REAL killed `cifs` share on this rig, reproducibly, at BOTH endpoints**
(`scrivi_list_worlds` and `scrivi_get_world_status`), ⚠️ **on a positive `EHOSTDOWN` (112)** — ✅ **the
strongest signal §7.4 found UNUSED.** ⚠️ **First time `offline` has ever been emitted in this project.**

⚠️ **THE SAME PASS CONDEMNED THE FEATURE IT PROVED.** ⚠️ **102 s is not a detail — it is ~1,175× the
healthy path**, ⚠️ **and the app called this SYNCHRONOUSLY on the UI thread**, so an ordinary scene
click froze the app to Force Quit ([I-0193], now fixed and verified). ⚠️ **Anything reading world status
on Linux MUST be off the UI thread and MUST have a timeout** — ✅ **see `platforms/linux/src/AsyncCall.hpp`.**

⚠️ **The 102 s is MOUNT-TUNING DEPENDENT** (`cache=none,actimeo=1,closetimeo=1`) — ⚠️ **§7.3's earlier
"~10 s" is NOT a ceiling.**

### 7.6 ⚠️ Cache options trade one failure for another

| | ⚠️ `cache=strict` | ⚠️ `cache=none` |
| - | ----------------- | --------------- |
| Phantom/stale listing | ⚠️ **YES** (§2c's defect) | ✅ **Suppressed** |
| Core's answer while down | ✅ **honest `unavailable` in ~1 s** | ⚠️ **NO ANSWER AT ALL** — every call blocked |
| ⚠️ **Project OPEN, share HEALTHY** | ✅ **baseline** | ⚠️ **~10× SLOWER** (user-reported 2026-09-08) |

⚠️ **The client cache was the ONLY thing answering fast enough for a prompt honest verdict.**
⚠️ **Neither setting is safe alone** — ✅ **the app needs its own timeout regardless.**

### 7.6.1 ⚠️ **The THIRD cost of `cache=none` — measured 2026-09-08, and NOT predicted**

⚠️ **§7.6 was written expecting `cache=none` to cost the OFFLINE VERDICT. It also costs EVERYDAY
SPEED, on a perfectly healthy share** — ⚠️ **which is the cost a writer actually feels, every single
open.**

⚠️ **Measured on the rig, `Eskandar.scrivworld`, share UP:**

| | ⏱ |
| - | -- |
| Recursive listing (`ls -R`) | ⚠️ **0.47 s** |
| Reading all **57** files | ⚠️ **1.49 s** |
| World resolve (core only) | ✅ **0.05–0.08 s** — ⚠️ **so the core is NOT the cost** |

⚠️ **The user reported project open as ~10× slower and was RIGHT to call it a defect** — ⚠️ **an
earlier reading of mine dismissed it as "mount configuration, not an app defect." ⚠️ THAT WAS WRONG,
and the correction is the useful part:** ✅ **the app blocks the UI for the whole read regardless of
WHY the I/O is slow**, ⚠️ **so a slow mount does not CAUSE the defect — it EXPOSES one.**

⚠️ **The cost is UNBOUNDED and grows on three axes:** ⚠️ **worlds accumulate objects** (57 files is a
TEST world), ⚠️ **a project may bind SEVERAL worlds**, and ⚠️ **project and worlds may BOTH be on slow
network storage.**

✅ **Recorded as [I-0195]** — ⚠️ **a PERFORMANCE defect (the data always loads correctly)** requiring
⚠️ **an async read plus a determinate progress indicator**, ✅ **which is achievable because the FILE
COUNT is known early enough to drive a real percentage rather than a spinner.**

⚠️ **For ordinary rig use, prefer `cache=strict`** — ⚠️ **but understand you are MASKING [I-0195], not
fixing it**, ✅ **and re-earning §2c's phantom listing.**

### 7.7 ✅ Runnable steps — reproducing all three on a fresh rig

⚠️ **Every command is tagged 🐧 `oathkeeper` (the rig) or 🍎 the workstation.** ⚠️ **Not saying which
machine cost an entire S3 attempt on 2026-09-07** — the probe was run on the Mac against a Linux path
and watched nothing.

```bash
# 🍎  Build the Qt-free probe, then deploy source to the rig (it compiles THERE —
#     the two machines are different architectures; never copy binaries).
cmake --build build-tests --target scrivi_world_probe
git push        # 🐧 then on the rig:  git pull && cmake --build build-native --parallel
#     (⚠️ deploy-to-rig.sh only for UNCOMMITTED work — it leaves the rig dirty; see §5)
```

**S3 — physical yank** (⚠️ needs a real removable device):

```bash
# 🐧  Note where it lands, and WHICH mountpoint owner you are testing:
lsblk -f -o NAME,SIZE,TYPE,FSTYPE,LABEL,MOUNTPOINT,TRAN,RM
#     /run/media/<user>/<label>  = udisks2  → mountpoint REMOVED on yank
#     /mnt/<name>                = yours    → mountpoint SURVIVES
platforms/linux/tools/s3-baseline-capture.sh /run/media/$USER/<label> ~/ScriviProjects/<p>.scrivi
platforms/linux/tools/volume-loss-probe.sh   /run/media/$USER/<label> S3-physical-yank
#     …then PULL THE DRIVE BY HAND. Do NOT eject first — a clean eject is S1.
```

**S2 — share killed at the source** (✅ **no drive needed, no console needed**):

```bash
# 🍎  Serve a COPY of a world from LOCAL disk, and mount WITHOUT the removable share:
cp -a <world>.scrivworld ~/ScriviLinux/worlds/
./scripts/mount-shares-on-rig.sh --no-worlds

# 🐧  ⚠️ VERIFY ISOLATION FIRST — the share also carries projects/ and appsupport/.
#     The project and appSupportRoot MUST be on LOCAL disk, or the kill removes
#     them too and you measure "everything vanished" instead of "a world went away".
ls ~/ScriviProjects/            # project: local
echo "${XDG_DATA_HOME:-<unset>}"  # appSupportRoot: ~/.local/share/Scrivi, local

# 🐧  Point the project's binding at /mnt/scrivi-net/worlds/<world>.scrivworld,
#     then CONFIRM the world reads "available" before touching anything:
~/Dev/Scrivi/build-native/ScriviCore/scrivi_world_probe ~/ScriviProjects/<p>.scrivi

# 🐧  Sample the CORE's verdict every 2 s (this is the input to WorldVolumeStatus):
while true; do printf '%s ' "$(date +%H:%M:%S)"; \
  ~/Dev/Scrivi/build-native/ScriviCore/scrivi_world_probe ~/ScriviProjects/<p>.scrivi \
  2>&1 | grep -m1 '"status"'; sleep 2; done | tee ~/scrivi-probe/S2-world-status.txt

# 🍎  THEN: System Settings ▸ General ▸ Sharing ▸ File Sharing → OFF.  Wait ~60 s.
```

⚠️ **Read the gaps between samples, not just the values.** ⚠️ **The loop sleeps 2 s; anything longer is
the CALL BLOCKING**, and that latency is the finding.

⚠️ **`sudo` on the rig needs a TTY.** ⚠️ **`ssh oathkeeper 'sudo …'` FAILS with *"a terminal is required
for reauthentication"*** — ✅ **use `ssh -t`, or run it in an interactive session.**

### 7.8 ⚠️ Still owed — ⚠️ **and what is DELIBERATELY NOT owed**

⚠️ **These are OPEN QUESTIONS, not gaps blocking anything.** ✅ **SP-124 closed without them by user
ruling (2026-09-10); record them as unknowns and do not treat any as a prerequisite.**

- ⚠️ **The "network off / black hole" S2 variant** — ⚠️ **only "File Sharing OFF" (a REFUSED connection)
  was run.** ⚠️ **A black hole is where hangs live; ⚠️ the measured block is already 102 s on a REFUSED
  connection, so the black-hole figure could be far worse.** ✅ **`AsyncCall`'s timeout is the defence
  and does not depend on knowing the number.**
- ⚠️ **NFS** — ⚠️ **`cifs` only so far.** ⚠️ **They fail DIFFERENTLY; an NFS `hard` mount is the known
  hazard** — ✅ **and `soft` is the load-bearing premise of AsyncCall's "parked, not leaked" claim.**
- ⚠️ **A held-open FD across a yank** — ⚠️ **the probes re-open by path each time.**
- ⚠️ **Torn writes** — ⚠️ **no write was in flight.**
- ⚠️ **Whether S3's successful read DECAYS or PERSISTS** — ⚠️ **needs sampling ACROSS a yank.**

#### ⚠️ **NOT OWED — retired 2026-09-10 by user ruling**

⚠️ **"BEFORE / DURING / AFTER capture for every scenario" is RETIRED as a PHANTOM REQUIREMENT.**
⚠️ **It cannot be accurately measured for a PHYSICAL YANK:** ✅ **the event is instantaneous and
operator-driven**, ⚠️ **and the during-window is exactly when the machine is least able to report on
itself.** ⚠️ **S3 was observed BY HAND with no probe running** (the probe was started on the wrong
machine) — ✅ **and the finding it produced was CORRECT and load-bearing anyway**: ⚠️ **udisks2 removes
the mountpoint, so I-0181 is not reached on the automounted path.**

✅ **THE LESSON THAT SURVIVES IS ABOUT EVIDENCE, NOT CADENCE:** ⚠️ **a finding must state HOW it was
gathered** — ✅ **"the user watched the screen" is legitimate evidence, and is stronger than instrumented
output pointed at the wrong machine.** ⚠️ **Do not re-add a before/during/after checkbox to a future
platform's rig work.**

---

## 8. Per-platform rig status

| Platform | Rig | Status |
| -------- | --- | ------ |
| **Linux** | `oathkeeper` (Ubuntu 26.04.1) | ✅ **Built, green, app launches** (2026-08-29) |
| **Linux (VM)** | `scrivi-vm` (Ubuntu 26.04.1 arm64, UTM on the Mac) | ✅ **Built, ctest 804/804 (`-j6`, ×3), smokes 38/38, app launches** — build 1.0.314 (`225470d`), 2026-11-02 — §9 |
| **Windows** | — | ⚠️ **Not started.** ✅ **It must EXECUTE §§1–6, not re-derive them** |
| **macOS** | the workstation | ✅ Existing |
| **iPad / iPhone / visionOS** | — | ⚠️ Not started |


## 9. ✅ The Linux VM on the Mac — `scrivi-vm` (EP-057, written as-run 2026-11-02)

✅ **A pass on this VM counts for an EP-057 Task** (user, 2026-11-02), **except** an AC about **x86_64**, the **NVIDIA GPU
stack**, or the **real network path** — those stay held for Oathkeeper. Record a VM pass as *"VM, build N"*. Rule:
`Sprints/Sprint-GUIDELINES.md`, *"The rig pass never holds a Sprint open"*, item 6.

| | **scrivi-vm** | Oathkeeper |
| - | - | - |
| Host | UTM 5.0.8, **Apple Virtualization** backend, on the Mac (M5 Max) | own hardware |
| OS / arch | Ubuntu **26.04.1** Desktop, **aarch64** | Ubuntu 26.04.1, x86_64 |
| CMake / GCC / Qt / OpenSSL | 4.2.3 / 15.2.0 / **6.10.2** / 3.5.5 — identical | same |
| CPU / RAM / disk | 6 cores / 12 GB / 64 GB | — |
| Graphics | ⚠️ **software rendering** (no 3D in Apple Virtualization; `ZINK: failed to choose pdev` in the log is expected) | RTX 3060 |
| Network | UTM **Shared Network**: the VM is `192.168.64.2`, the Mac `192.168.64.1` | LAN |

### 9.1 Building it (what was actually run)

1. ISO: `cdimage.ubuntu.com/releases/26.04.1/release/ubuntu-26.04.1-desktop-arm64.iso`, checked against that folder's
   `SHA256SUMS` (kept in `~/Downloads/ubuntu-26.04.1-arm64/`).
2. UTM ▸ Create ▸ Virtualize ▸ Linux ▸ **Use Apple Virtualization**; 12288 MiB, 6 cores, 64 GiB; no shared directory.
3. ⚠️ **Network must be SHARED, not Bridged.** Bridged gave the VM a LAN address (`192.168.1.192`) the Mac could ARP but
   never reach — ping and SSH both failed. Shared Network fixed it at once.
4. Installer defaults; user `justgus`. ⚠️ The installer names the machine `justgus-Apple-Virtualization-Generic-Platform`:
   `sudo hostnamectl set-hostname scrivi-vm`.
5. Packages: §3's list **plus `openssh-server cifs-utils`**, then `sudo systemctl enable --now ssh`. ⚠️ **Give these to the
   user as SHORT lines, one command each** — a long line wraps when copied and runs as two broken commands.
6. ✅ **Passwordless sudo — on the VM ONLY** (user, 2026-11-02): `/etc/sudoers.d/vm`. Oathkeeper keeps its password.
7. SSH from the Mac: `ssh scrivi-vm` (`~/.ssh/config`; dedicated key `~/.ssh/id_ed25519_scrivivm`, installed with
   `ssh-copy-id`). ⚠️ Shared Network assigns the address by DHCP — if `ssh scrivi-vm` stops working, check it first.

### 9.2 Source, build, test, run

Same as §4–§5: `git clone https://github.com/justgus/Scrivi.git ~/Dev/Scrivi` (public; no credentials), Debug, Ninja.
⚠️ **The VM's checkout stays clean, like the rig's** — `git pull`, never edit there.

- Build: 890 targets in **2 m 32 s**. ctest non-root `-j6`: **804** tests. Smokes **38/38** — ⚠️ `dumas_world_fixture.sh`
  is a fixture generator (it needs a project argument), not a smoke; skip it in the loop.
- ✅ **Its first `ctest -j6` found a racy test the Mac never showed** ([T-0400] crash section 1; fixed 2026-11-02, see
  [SP-200]). The VM's smaller, loaded CPU reorders the write queue against the test thread — run ctest **in parallel** here.
- Launcher: §5's recipe — `~/.local/share/applications/scrivi.desktop` + `~/Desktop/scrivi.desktop`, icon
  `~/.local/share/icons/hicolor/512x512/apps/scrivi.png`, `gio set … metadata::trusted true` (needs
  `DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus` over SSH). ✅ The user launches from the Desktop icon.
- Over SSH the app can be put on the VM's own screen (it is the VM's only session, so nobody else's is disturbed):
  `XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY=wayland-0 setsid nohup …/scrivi_linux &`.

### 9.3 The shares and the delay

- `SCRIVI_RIG=scrivi-vm ./scripts/mount-shares-on-rig.sh --setup-creds` (once, the **Mac** password, in the Mac's
  Terminal), then `SCRIVI_RIG=scrivi-vm ./scripts/mount-shares-on-rig.sh` — `/mnt/scrivi-net`, `/mnt/scrivi-worlds`,
  `/mnt/scrivi-other`, the same mount points as the rig. The VM resolves `Flitwick-5.local` to `192.168.64.1`.
- ⚠️ **An EJECTED drive's share serves the Mac's ROOT folder** (`Applications`, `System`, `Users`…) in its place, and the
  mount still reads MOUNTED (seen 2026-11-02 on `/mnt/scrivi-other`). After the drive returns, **remount** it
  (`SCRIVI_RIG=scrivi-vm ./scripts/mount-shares-on-rig.sh --only ScriviOther`) and check the listing before trusting it.
  ⚠️ **After the drive came back, the stale mount once listed ANOTHER share's contents** (ScriviLinux's `appsupport projects
  worlds` under `/mnt/scrivi-other`, 2026-11-02) while `/proc/fs/cifs/DebugData` still named `ScriviOther`. Only an unmount and
  a fresh mount fixes it; a listing check is the only reliable test.
- ✅ **To take a project's location away, eject or pull the drive** — never stop the share: on macOS that means deleting the
  share in System Settings ▸ Sharing ▸ File Sharing ⓘ and re-creating it (user, 2026-11-02).
- ✅ **5 ms one way on SMB only** — `scrivi-smb-delay.service` (systemd, enabled at boot): a `prio` qdisc on `enp0s1` with
  `netem delay 5ms` on band 3 and a `u32` filter for `dport 445`. Measured TCP connect to the Mac's port 445: **~2.0 ms →
  ~6.8 ms**; SSH and ping untouched (0.4 ms). This is the Docker share's figure (`reference: 5 ms ≈ the rig`), so a timing
  taken here is an **approximation of the rig**, never the rig's number. Off: `sudo systemctl stop scrivi-smb-delay`.

---

*v0.2 — 2026-09-07. ✅ **§7 WRITTEN from three observed events on the rig** (S1 clean `umount`, S3
physical yank, S2 server killed — ⚠️ **two cache passes**), closing the deliverable SP-124 / T-0477
owed. ⚠️ **Two pre-run assumptions FELL and are recorded as such**: udisks2 REMOVES an automounted
mountpoint on a yank (so I-0181's false `missing` is not reached there), and ⚠️ **`cifs` with `soft`
BLOCKS ~10 s per call against a dead server** — hangs are not an NFS-only concern. ⚠️ **`WorldStatus::offline`
has never been observed and needs a ruling.** ⚠️ **T-0479 must correct Porting Outline §9 from this
document**, not from memory.*

*v0.1 — 2026-08-29. Written as-run during SP-123.*

*2026-11-02 — §9 added: the Linux VM on the Mac (`scrivi-vm`), as-run (EP-057).*

- ⚠️ **The SMB connection can degrade to ~1.7 MB/s after hours of use (measured 2026-11-02).** With the 5 ms delay on, a
  36 MB file that read in 0.33 s at 20:30 took 21.6 s at 21:10 — on every share (they share ONE TCP connection to the Mac),
  with large reads too, and 0.25 s with the delay off. Unmounting a single share does not reset it; **unmount all three and
  mount again** (`sudo umount /mnt/scrivi-net /mnt/scrivi-worlds /mnt/scrivi-other`, then
  `SCRIVI_RIG=scrivi-vm ./scripts/mount-shares-on-rig.sh`): 0.34 s again. ✅ **Before a timing pass, check:**
  `time cat <a 30+ MB file on the share> > /dev/null` should be well under a second.

### 9.4 DNS and the clock (as-run 2026-11-11)

- ⚠️ **The Mac's vmnet DNS forwarder (`192.168.64.1`) returned SERVFAIL for every name** while the network itself worked
  (the gateway and `1.1.1.1` answered pings; `1.1.1.1` and `8.8.8.8` answered DNS). `apt-get update` failed with
  *"Temporary failure resolving"*. ✅ Fixed with public resolvers beside the forwarder —
  `/etc/systemd/resolved.conf.d/scrivi-public-dns.conf`: `[Resolve]` / `DNS=1.1.1.1 8.8.8.8`, then
  `sudo systemctl restart systemd-resolved`. The shares are unaffected: `Flitwick-5.local` resolves through mDNS
  (`mdns4_minimal` in `/etc/nsswitch.conf`), never DNS.
- ✅ **The clock: `systemd-timesyncd`** (the user replaced chrony with it on 2026-11-11; chrony had not corrected the drift).
  Why the VM drifts where a laptop does not: it runs on Apple's Virtualization framework, so while the Mac sleeps or UTM
  pauses it, Linux is FROZEN, not suspended — its clock (`arch_sys_counter`) stops and it gets no resume event. Only the next
  NTP poll catches it. ✅ `/etc/systemd/timesyncd.conf.d/scrivi-poll.conf`: `[Time]` / `PollIntervalMaxSec=64` (default max
  34 min), then `sudo systemctl restart systemd-timesyncd` — a reopened VM is right within about a minute (2026-11-17).
  Check: `timedatectl timesync-status` (Poll interval max 1min 4s, Offset in ms).
  ✅ 2026-11-17: the VM down for hours, then started — the clock was right as soon as the user logged in (offset −4.8 ms).
  ⚠️ 2026-11-17: found 26 h slow with timesyncd running but NOT answering (`timesync-status` timed out; off D-Bus; last log
  2026-11-13). A restart fixed it, and a clock set back 1 h was corrected within 30 s. Cause not found — if `timesync-status`
  times out again, investigate before restarting.
*2026-11-17 — §9.4 clock: timesyncd, the 64 s poll cap, why the VM drifts, the 11-17 hang.*

*2026-11-11 — §9.4 added: DNS (the Mac's forwarder SERVFAIL) and the clock (chrony's step rule) on `scrivi-vm`.*
