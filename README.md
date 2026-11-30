<img src="web/public/assets/linear-mark.svg" width="88" height="88" alt="The Linear mark: an L and the sun on a tile of sky over water" align="right">

# Linear

A block-building sandbox built from scratch in C++17: a player client, an authoritative game
server with its own scripting language, a Studio world editor, a source editor, and a website
that owns accounts, avatars, games and game-server launch.

Everything runs on one machine and needs no runtime to install. It is a prototype meant for
local experimentation, not a production service — see [Known limitations](#known-limitations)
before pointing it at the internet.

| Executable | What it is |
| --- | --- |
| `Client.exe` | The game: player list, chat, shift lock, health and respawn, driving, the bundled games |
| `Server.exe` | The authoritative game server: world, physics, scripts, players, movement guard |
| `Studio.exe` | World editor: build, colour, texture, script and publish |
| `LinearCode.exe` | Source editor for this repository, the way VS Code is the editor for its own sources |
| `WebApp.exe` | The website: accounts, sessions, avatars, friends, games, coins, moderation, launching servers |
| `LinearProxy.exe` | Front door for the site: listens on one address and forwards every request to `WebApp.exe` |
| `AiTrainer.exe` | Signs in with a developer token, learns to play an AI-compatible game, and can draw the run in a window while it trains |
| `LinearHosts.exe` | Keeps N game servers running on one machine — ports, logs, restarts, control panel — see [HOSTING.md](HOSTING.md) |
| `LinearGuard.exe` | The anti-cheat guard service: watches the game from outside `Client.exe`, for cheat tools running on the machine and modules loaded into the client from a folder any program can write to |
| `LinearCert.exe` | Puts the signing certificate into the Windows trust stores, or takes it out again, so a signed build starts without Windows asking who published it; double-clicked, or started with just `--machine`, it opens a window that offers both |
| `LinearDocs.exe` | The documentation as a window: this README and the topic files beside it — SECURITY, HOSTING, LINEARBUILD, CONTRIBUTING, the code of conduct, AGENTS — read from `docs/`, with the sections of the open page listed next to it |

`LinearGame.dll` is not a program in that list: it is the game simulation — world files, parts,
physics bodies, the character, the camera and the avatar — which `Client.exe`, `Server.exe`,
`Studio.exe` and `AiTrainer.exe` all load. It ships beside them.

```powershell
build\linearbuild-tool\bin\linearbuild --preset windows-release
build\linearbuild-tool\bin\linearbuild --build --preset windows-release
build\windows-release\Release\WebApp.exe        # then open http://localhost:3000
```

Sign in as `defaultuser0` with the password `local-starter-account`, pick a game, press **Play**.
The website starts a game server and launches the client for you.

## Contents

- [Quick start](#quick-start) · [What's in the box](#whats-in-the-box) · [Requirements](#requirements)
- [Building](#building) · [Running](#running) · [How it fits together](#how-it-fits-together)
- [Anti-cheat and moderation](#anti-cheat-and-moderation) — the ladder, machine bans, appeals
- [The website](#the-website) — configuration, accounts, captchas, coins, admin, themes
- [Web API](#web-api) — every route, grouped
- [Scripting](#scripting) — Linear Script and the world API
- [Controls](#controls) — client, Studio, LinearCode
- [AI Trainer](#ai-trainer) · [Repository layout](#repository-layout)
- [LinearBuild and vendored dependencies](#linearbuild-and-vendored-dependencies)
- [CI and prebuilt packages](#ci-and-prebuilt-packages)
- [Known limitations](#known-limitations) · [Troubleshooting](#troubleshooting) · [Credits](#credits)
- [SECURITY.md](SECURITY.md) — the security model, and how to report a problem

## Quick start

### The unzip-and-run package

The `Build` workflow packages every push into `linear-windows-release` (see
[CI and prebuilt packages](#ci-and-prebuilt-packages)). Unzip it and double-click `WebApp.exe`: it
serves the site on <http://localhost:3000>, uses the `Server.exe` and `Client.exe` beside it, and
**Open site** in its window opens the page in the browser.

The guided tour is at <http://localhost:3000/welcome>: nine steps through the website, the client and
game servers, Studio, LinearCode and the trainer, each one checking itself against the running site
where it can. **Tour** in the site navigation reopens it. `Studio.exe` opens the world editor,
`LinearCode.exe` the source editor, `Client.exe` the game on its own, and `LinearUpdater.exe` checks for
an update before starting it. `LinearHosts.exe` is in the same folder: `LinearHosts.exe up` keeps a pool
of `Server.exe` processes alive on their own ports and prints a loopback address for its control
panel, where you can watch the pool and start, stop or restart a server ([HOSTING.md](HOSTING.md)).
`ServerSetup.exe` is for a machine that other people play on: it asks for the port, the public URL
and the owner password, writes `server.conf` and starts the site in production ([Setting up a
server](#setting-up-a-server)). `LinearProxy.exe` is the site's front door: it listens on
`127.0.0.1:8080`, forwards each request to
`WebApp.exe`, and adds the `X-Forwarded-*` headers the site cannot learn from its own socket, so the
site can be reached through one address of your choosing. `LinearProxy.exe --listen 0.0.0.0:80
--upstream 127.0.0.1:3000` puts it on port 80; the listener stays on loopback until you say
otherwise, and the site then answers whoever can reach that port. `LinearDocs.exe` opens the
documentation that ships with the build: it reads the Markdown in the package's `docs/` folder —
this README and the topic files it links to — and draws it as a page, with every document listed
down the left and the headings of the open one under them, each one a jump. It reads the files
where they are, so the window always shows the text that shipped and a correction needs no build.

There are no `.bat` files anywhere, in the package or in an install: every program looks for its data
in the folder it runs from, which is where Explorer starts it, so a console wrapper added nothing.

Nothing else needs installing. The executables link the C++ runtime statically, so neither Visual
Studio nor the VC++ redistributable is required at runtime. Keep the folder layout intact: the
executables load `shaders/`, `sounds/`, `ServerWorld.world` and `web/` relative to the working
directory, and
`LinearGame.dll` is loaded from the folder the program starts in, so it travels with them.

### The installer, and how a copy updates itself

`LinearSetup.exe` is the installer, and it is this project's own code: no installer tool to download,
nothing vendored that never ships. It is built with everything else and travels inside the package,
where a player runs it from the folder they unpacked:

```powershell
LinearSetup.exe                                  # install into %LOCALAPPDATA%\Linear
LinearSetup.exe --dir D:\Games\Linear --launch
LinearSetup.exe --guard                          # also install the anti-cheat service
LinearSetup.exe --uninstall                      # keeps worlds and account data
LinearSetup.exe --uninstall --purge              # removes those too
```

Double-clicked, with no arguments, it opens its own window instead of a console: the Linear mark and
the three passes it is about to make — copying the files, recording them for updates, finalising the
shortcut and the uninstall entry — down the left, an art panel beside them that takes turns between
four drawn scenes (islands, a city skyline, dunes and a night sky), each with something moving in it,
and one bar along
the bottom naming the job, counting the bytes copied and their rate, and showing the percentage. The
pass that is running has an accent ring, the ones behind it a tick, and a failure is a red line in
the list underneath them, so a setup that fails still says why. The folder field, the shortcut
checkbox, the guard-service checkbox and the buttons live in the same window; ticking the guard
raises Windows' administrator prompt after the copy, for that one step. Leaving it unticked still
leaves a complete install, and so does a prompt that is dismissed or that the machine cannot
answer at all: the guard then starts at sign-in as your user instead. `--no-ui` refuses the window for a script that
wants the console, and a machine that cannot give the window a graphics context keeps the console it
always had.

It copies the folder with its layout intact and leaves anything already identical alone, so running
it over an existing install is an upgrade rather than a clobber. It records what it installed as
`manifest.json` — the same document the updater diffs against — which means an installed copy can
update and uninstall itself file by file. Then it adds **Play Linear** to the Start menu and the
desktop, lists the program in Settings → Apps → Installed apps and in Control Panel → Programs and
Features with its own `UninstallString`, and copies itself into the install so that entry works.
Shortcuts are COM's `IShellLink` and the entry is the per-user
`HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\Linear`, carrying the version,
publisher, install date, size and icon those two pages display. Uninstalling removes exactly the
recorded files and leaves worlds, saves and account data unless `--purge` is given.

The shortcut points at `LinearUpdater.exe` rather than `Client.exe`, so an update is checked every
time somebody plays and nobody has to run a second program. The updater asks the URL in `update.json`
for `manifest.json`, compares it with the manifest it saved in the install folder, and downloads only
the files whose SHA-256 differs. Each download is checked against its hash before it is written, and
each replacement goes through a rename with the old file moved aside first, so an interrupted update
leaves the previous file in place; the manifest is written last, which is what marks the update
complete. A machine that is offline, whose release server has published nothing yet (the usual state
of a fresh copy, and of every build that has never been put on a server), or whose build is newer
than the published one, still starts the game; a 404 for `manifest.json` is reported as "nothing is
published yet" rather than as a failure. Nothing is published until a release is put where the site
serves it: `/updates/` is `web/public/updates`, and `./scripts/package-build.ps1 -Publish` copies a
finished package there, replacing whatever the folder held before, so the default
`http://127.0.0.1:3000/updates/manifest.json` answers with the manifest the updater expects.

The update channel is plain HTTP, so the manifest is signed rather than trusted: a release is signed
with an RSA-2048 key and the public half is pinned in `update.json`, a file that belongs to the
machine and that an update never rewrites. `LinearUpdater` verifies the signature over the exact
bytes of the manifest before it plans a single download and refuses an unsigned or altered
release, so intercepting the request no longer buys the ability to write into the install folder.
A copy with no key pinned is only allowed to use a loopback release URL, which is what keeps a
fresh checkout and the packaging step working without one.

Every window this project opens — the installer and updater, the server console, Studio, LinearCode and
the client's menus — takes its palette and spacing from `include/UiTheme.h`, so they read as one
program rather than five. The client draws that palette in its own language: square plates with a
hairline outline and at most one accent edge each, no rounding and no shadows, so the only soft
thing on screen is the world behind them; the mint is spent on those edges and on the score rail
instead of on fills, health is ten notches rather than a bar with a number written inside it, and
the labels are sentence case at one size, because a tracked capital above every heading is a label
that says nothing. There are two palettes, a dark one and a light one built on the same mint
accent, and a single settings file chooses between them for every window:

```ini
# %APPDATA%\Linear\ui.settings
theme = light
```

Nothing is written until somebody makes that file, and without it every window draws the dark
palette. `LINEAR_THEME=light` or `LINEAR_THEME=dark` overrides the file for one launch, and
`LINEAR_UI_SETTINGS` points at a different file, which is how the tests below run without touching the
user's settings. Lines starting with `#` or `;` are comments, both the key and the value are
case-insensitive, and an unknown key or value is ignored rather than treated as an error, so a
settings file written for a later version still loads. LinearCode's own editor palette starts out
matching the window and stays switchable from its View menu.

The release side is one command on the machine that produced the package:

```powershell
LinearUpdater.exe manifest --dir dist\linear-windows-release --version 1.2.0
```

Leave `-Version` off and the package is stamped with its build time instead —
`1.0.20261109.143205` — so no two packages share a number and each sorts after the one before
it. A deliberate `-Version 1.1.0` still outranks every automatic build, because only the
components after the minor carry the stamp.

`LinearUpdater.exe install --manifest <url> --dir <folder>` fills a folder from scratch, and `check`
(exit 10 when an update exists, 0 when current) is there for a scheduled task or a monitor. The rules the updater applies are covered by
`UpdaterTests`: version order, manifest parsing, paths that try to leave the install folder, which
files a plan touches, and the rename that replaces a file.

### From source

```bash
mkdir -p build/linearbuild-tool && cd build/linearbuild-tool
../../linearbuild/bootstrap --parallel 4       # once; builds the vendored build tool
cd ../..
build/linearbuild-tool/bin/linearbuild --preset windows-release
build/linearbuild-tool/bin/linearbuild --build --preset windows-release
build/linearbuild-tool/bin/lineartest --preset windows-release
```

The MinGW and manual configure forms are under [Building](#building).

### Setting up a server

An install other people play on needs seven settings, two of them secrets, and the site reads them
from the environment because that is what a service or a container can set. `ServerSetup.exe` is for
the other case: the folder was unzipped and nobody wants to open a terminal first.

Double-click it, or run it with no arguments, and it asks for the port, the public URL and the owner
password, generates the signing secret and the data key, writes `server.conf` beside `WebApp.exe` and
starts the site in production. It refuses a folder with no `web/public/index.html` or no
`WebApp.exe`, a port something is already listening on, an owner password shorter than twelve
characters, and a URL that is not a plain `http(s)://host:port` — before it writes anything.

```powershell
ServerSetup.exe                                         # ask in a window, then start
ServerSetup.exe --port 8080 --url http://play.example.com:8080
ServerSetup.exe --password "<12+ characters>" --no-start  # write the settings and stop
```

`server.conf` is a `key = value` file of the environment variables below — `NODE_ENV`, `PORT`,
`PUBLIC_BASE_URL`, `ADMIN_USERNAMES`, `STARTER_PASSWORD`, `JWT_SECRET`, `DATA_KEY` — with `#` for
comments, read by `WebApp.exe` at start-up. Two things follow from that, and they are why the file
exists at all:

- **The environment still wins.** A service or a script that sets `PORT` runs on that port whatever
  the file says, so the file is the install's default rather than an override of what was asked for.
- **Running the setup again keeps what the file has**, secrets included: regenerating them would sign
  everyone out and, because the account data is sealed with one of them, leave it unreadable. Clear a
  field to have that value made again, or delete its line to fall back to the site's own default.

`--no-start` writes the settings and stops, which is what an unattended setup wants. `SERVER_SETTINGS`
points `WebApp.exe` at a settings file somewhere else. The file is where the secrets live, so it stays
out of anything shared or published; [SECURITY.md](SECURITY.md) says the same in its own words.

## What's in the box

**The client** is a third-person game: WASD and mouse, shift lock, a player list, chat, a debug
overlay, health and a death overlay, and sound. The camera orbits the character and pulls in
when a wall is behind it, so it never ends up on the far side of the level's geometry. The mouse
is captured while you look around and while shift lock is on, and handed back for the Esc menu
and the respawn countdown; neither a respawn nor the server moving you gives it back. Health and
respawning are decided by the game server, not the
client: the server keeps each player's health, kills anyone who falls below the world or takes
damage, and returns them to the world's `SpawnLocation` after a three-second countdown every
client sees. The client draws the bar and stops taking movement input while dead; **Reset
Character** asks the server rather than respawning locally. Scripts damage players with
`player:TakeDamage(amount)`.

**The game server** owns the world and everything that matters in it — positions it accepts,
collisions, scripts, damage, spawns — and is the only side whose word counts. It loads a `.world`
file plus an optional `.rbx` script, runs the script's `Heartbeat`, streams part changes to
clients, and reports detections to the website.

**Studio** uses LINEARWindow/OpenGL/LINEARUI/LinearGizmo and has a basic world editing path: a toolbox of parts,
move/rotate/scale tools with snapping, an Explorer that lists the services a script sees with the
world's parts under Workspace, a properties panel (surface material, optional tiled texture), a
script panel with a VS Code-style editor, and publish. Scale operations assign the
decomposed absolute scale from the gizmo and clamp it to a positive range; they do not multiply
scale every frame.

**Three games ship with the build**, each a `.world` and a `.rbx`:

- **Sky Platformer** (`games/sky-platformer.world` and `games/sky-platformer.rbx`) — the scripting introduction:
  moving platforms, lava that teleports you back to the spawn.
- **Turbo Circuit** (`games/turbo-circuit.world` and `games/turbo-circuit.rbx`) — a driving game. A world part named
  `Car` is the vehicle: the server integrates it from client throttle and steer input
  (`include/Vehicle.h`) and broadcasts its position, so a modified client cannot teleport the car
  any more than a character. Walk up to it and press `E` to get in or out; the driver's character
  rides in the car, the camera follows behind and the HUD shows km/h. The driver's own client
  predicts the car forward from its keys between packets and is corrected by the server, so steering
  answers on the frame it is pressed rather than a round trip later. A `.rbx` script counts laps at
  the finish line. The car stops at the world's collidable parts and slides along a wall it only
  clips, so a lap cannot be finished by driving through the edge of the track; the finish line and
  the checkpoints are non-colliding triggers, because a car that bumps into a checkpoint flag would
  never score the lap.
- **Doors Hotel** (`games/doors-hotel.world` and `games/doors-hotel.rbx`) — a horror game of the *Doors* kind:
  a lobby and then 100 rooms down a corridor that turns, all generated by the script
  rather than painted into the world file, which keeps only the spawn, the sign and the entity's
  body. The rooms are seeded — each one is a plain room, a room split by a wall you have to walk
  around, a room with a pillar you pick a side of, or a corner where the corridor turns a quarter
  turn and the next door is in the side wall; the wardrobe side, the lighting, the paint and what
  furniture is stacked in a room all come from a seed and the room's number, so a run is the same
  every time and a different seed builds a different hotel. They are streamed as well: the script
  builds two rooms ahead of the deepest player and destroys the two behind them, so a hundred-door
  hotel only ever holds the handful of rooms someone can see, and the way back closes behind you.
  Each room gets a door that slides up when you walk into the invisible pad in front of it, a
  wardrobe on one side or the other that you step into to hide, and a lamp; every dozen seconds or
  so an entity starts behind the deepest player and runs past them, killing anyone still standing
  in the open, and a few seconds before it comes the sign and the lobby lamp above the door turn
  red. The whole hotel is under fog — the colour and density sit on the world file's header line,
  and the server sends them to every client as it joins, because a client is only ever handed the
  parts and never the file — so a room fades into the dark a few doors down instead of ending in a
  hard edge. A death sends you back to the last door you opened instead of to the lobby, and
  reaching the elevator past door 100 ends the run. Building a room the world file never had is
  what `workspace:CreatePart` is for, so the game is still only those two files.

Starter games are checked on every start, not just on an empty database: any starter game the data
file is missing is published then, so an install created before a game existed picks it up after
restarting the website. Starter games already present are never duplicated. The assets are read
from the repo root during development and from next to `WebApp.exe` in a packaged build (`games/`,
`web/seed-worlds/`, `ServerWorld.world`).

## Requirements

Client, Server, Studio, the website and the tools build on Windows only. Socket calls go through
`include/Network.h` and website calls through `include/HttpClient.h`, both of them WinSock now that
the POSIX branch is gone, so there is no platform split left in the game code. The anti-cheat library
is compiled into the client.

**Windows**

- Visual Studio 2022 with "Desktop development with C++", or MinGW + Ninja.
- No CMake install: the build tool is vendored in `linearbuild/` and bootstrapped from source.
- An OpenGL-capable GPU and drivers.
- LINEARWindow, LinearMath, LINEARUI, LinearGizmo, LinearTextEdit, LinearPhysics, LinearStb and LINEARGL are
  vendored in their own trees at the top of the repository, so configuring needs no network. The
  trees carry the code, not the upstream release notes around it: generated API docs, example
  programs, their own test suites, screenshots and CI files are not part of the snapshot because
  nothing here builds or reads them.

**The website** is built from the same tree and needs nothing beyond it: no Node.js, npm or SQLite.

`LinearAntiCheat` is compiled into the client; `-DLINEAR_BUILD_ANTICHEAT=OFF` leaves it out.
Two of its steps - writing over a function inside `ntdll.dll` and re-mapping its own
settings section as read-only - are left out by default, because an unsigned executable
that does them is quarantined as malware by anti-virus engines; `-DLINEAR_ANTICHEAT_INVASIVE=ON`
puts them back for a build that is code-signed.

## Building

### Bootstrap the build tool once

```bash
mkdir -p build/linearbuild-tool
cd build/linearbuild-tool
../../linearbuild/bootstrap --parallel 4
cd ../..
```

That leaves `build/linearbuild-tool/bin/linearbuild`, which every command below uses.

### Windows (Developer PowerShell or Command Prompt)

```powershell
build\linearbuild-tool\bin\linearbuild --preset windows-release
build\linearbuild-tool\bin\linearbuild --build --preset windows-release
build\linearbuild-tool\bin\lineartest --preset windows-release
```

Manual configure works too, with Visual Studio or a portable MinGW/Ninja toolchain:

```powershell
# Visual Studio
build\linearbuild-tool\bin\linearbuild -S . -B build/windows-release -G "Visual Studio 17 2022" -DLINEAR_BUILD_TESTS=ON
build\linearbuild-tool\bin\linearbuild --build build/windows-release --config Release
build\linearbuild-tool\bin\lineartest --test-dir build/windows-release -C Release

# MinGW + Ninja
build\linearbuild-tool\bin\linearbuild -S . -B build/ninja -G Ninja `
  -DLINEARBUILD_C_COMPILER=C:\path\to\gcc.exe -DLINEARBUILD_CXX_COMPILER=C:\path\to\g++.exe -DLINEAR_BUILD_TESTS=ON
build\linearbuild-tool\bin\linearbuild --build build/ninja
build\linearbuild-tool\bin\lineartest --test-dir build/ninja --output-on-failure
```

### Build options

| Option | Effect |
| --- | --- |
| `LINEAR_BUILD_CLIENT` | Build the game client |
| `LINEAR_BUILD_SERVER` | Build the game server |
| `LINEAR_BUILD_STUDIO` | Build the world editor |
| `LINEAR_BUILD_TESTS` | Build the C++ test suite (`lineartest` runs it) |
| `LINEAR_BUILD_ANTICHEAT` | Compile LinearAntiCheat into the client |
| `LINEAR_ANTICHEAT_INVASIVE` | Let the anti-cheat patch `ntdll` and remap its settings (anti-virus engines flag it; off by default) |
| `LINEAR_BUILD_HOSTS` | Build the game server supervisor (`LinearHosts`) |
| `LINEAR_BUILD_GIT` | Build the git command line (`LinearGit`) |
| `LINEAR_BUILD_HUB` | Build the repository browser (`LinearHub`) |
| `LINEAR_ENABLE_WARNINGS` | Turn on the warning set |

Windows builds compile the vendored LinearAntiCheat into the client (see `LinearAntiCheat/`); on other
platforms that target is skipped.

## Running

After a Release build with the preset:

```powershell
.\build\windows-release\Release\Studio.exe
.\build\windows-release\Release\LinearCode.exe
.\build\windows-release\Release\Server.exe
.\build\windows-release\Release\Client.exe
.\build\windows-release\Release\WebApp.exe
```

`LinearCode.exe .` opens the source editor on the checkout it is launched from.

Start the website before using authenticated client login. A game server can also be started by
hand, with or without a script:

```powershell
.\build\windows-release\Release\Server.exe --world games/sky-platformer.world --script games/sky-platformer.rbx
```

## How it fits together

```
                 ┌──────────────┐        HTTP        ┌──────────────┐
   Client.exe ───┤  WebApp.exe  ├────────────────────┤  web/public  │
        │        │ accounts,    │                    └──────────────┘
        │        │ games, coins │
        │ UDP    │ moderation   │  starts when you press Play
        │        └──────┬───────┘
        │               │ CreateProcess
        ▼               ▼
   Server.exe ◄───────  Server.exe --port … --world … --script … --web …
   (join, snapshots, positions, chat — over one UDP socket)
```

- **The server is authoritative.** Positions it accepts, damage, spawns and world contents come from
  it, not from the client. That is what makes cheating cost an account rather than a packet.
- **The protocol is compact binary over UDP.** Positions, rotations and world updates travel as
  plain datagrams, so a lost update costs one frame instead of stalling the connection; the join
  handshake, world snapshot, chat, and join/leave events ride a reliability layer with
  acknowledgements, retransmission and fragmentation (`include/UdpTransport.h`). It is still a
  prototype protocol: the binary layout depends on matching C++ structs, so a client and server
  must be built from the same source. The handshake carries a protocol revision and a layout
  signature derived from the packet sizes; a mismatched pair refuses the join and prints which build
  to rebuild instead of misreading packets.
- **The website is native.** `WebApp.exe` is a C++ service (`WebApp`, `WebHttp`, `WebJson`,
  `WebCrypto`, `WebStore`) that serves `web/public`, owns accounts and sessions, and orchestrates
  local game servers. There is no Node.js service.
- **One shared copy of each asset set.** Shaders, textures (a world's own images and the four
  material surfaces), world files and the script the server runs all live beside the checkout, and a
  packaged build carries them next to the executables.
- **One simulation, one DLL.** Worlds, parts, physics bodies, the character, the camera, picking
  and the avatar are compiled into `LinearGame.dll`, which the client, the server, Studio and the
  trainer all load (`include/LinearGameApi.h` holds the boundary). Nothing in it touches a window
  or OpenGL: `linearwin` keeps its platform state per module, so the renderer and the window stay
  in each executable. The split is what makes an update cheap — the updater hashes every file, so
  a change to movement or a world file downloads one library instead of four executables.

### Materials and surfaces

A part's look is its colour, its material and an optional image of its own. The material is one of
eight: plastic (the studded brick look), smooth plastic, neon, metal, wood, grass, concrete and
brick. The last four take their surface from `textures/material-<name>.png` — tileable, 256×256, one
tile per two studs, multiplied by the part's colour — so replacing the file re-skins every wall of
that material, in the game and in Studio, with no rebuild. The first four are a colour and a
reflectance rather than a pattern, and have no image. A part can also name an image of its own from
`textures/`, tiled across it at the same scale; a part that does both multiplies the two. Every
image repeats, so a wall is one tile rather than one file per face, and a missing file draws the
plain surface with the name of what it wanted in the log.

## Anti-cheat and moderation

Cheating costs the account, not just the packet.

### What the client can prove

`Client.exe` embeds **LinearAntiCheat**, a usermode anti-cheat compiled into the client process
(vendored from [UltimateAntiCheat](https://github.com/AlSch092/UltimateAntiCheat) and renamed,
GNU AGPL v3 — see `LinearAntiCheat/LICENSE`). It starts with the client, writes
`LinearAntiCheat.log`, and a failed start is logged instead of stopping the game.

The client's own `client_log.txt` and `client_error_log.txt` are opened shared, so they can be
read while the client is still running — a client that has stopped answering is exactly when
they are worth opening, and `startup_trace.txt` next to them names the stage it stopped at. A crash,
or an exception nobody caught in a worker thread, also writes `crash.txt` with its code, the faulting
module and offset, and the last stage reached. A process that calls `abort()` cannot be caught
that way at all - Windows ends it with a fail fast that runs no exception handler - so the same
file is also written from a `SIGABRT` handler, naming the thread that aborted and the frames that
led to it. The anti-cheat's open-handle check looks only at
process handles, and duplicates exactly the handle value the snapshot names, read from the extended
system handle table so a busy process's handle values are not truncated, so its once-a-tick pass
costs a few hundred calls instead of one to the kernel for every handle on the machine. The client
does not adopt the strict handle check policy: it makes any invalid handle reference anywhere in
the process a fatal error with no message and no log, so one driver hook mishandling one handle
would close the game mid-match. Asking
the client to close gives the anti-cheat's threads four seconds to stop and then ends the process,
so a wedged check cannot leave a hidden process behind that refuses to be closed.

Its identifying strings (log name, startup messages, accepted parent processes) are stored
XOR-masked at compile time through `include/Obfuscated.h` so they do not show up in `strings`, and
MSVC Release builds link the client with control-flow guard, full ASLR and identical-code folding.
That raises the cost of finding and patching the checks; it is not a security boundary, which is
why the rules that matter (movement, world contents) are enforced by the server.

### What the guard service can prove

Every check above runs inside the process it protects, which is also the process a cheater
controls: a frozen, patched or simply unstarted client takes them with it. `LinearGuard.exe` is
the other half. It is a Windows service, started by the service manager as LocalSystem before
anyone signs in, and it watches the game from outside. The install screen offers it as a checkbox
- `LinearSetup.exe` raises the administrator prompt for that one step and nothing else, so the rest
of the install stays a per-user copy - with `LinearGuard.exe --install` for a console and
`LinearSetup.exe --guard` for a script that wants the same:

- **Programs on the machine.** A cheat tool that is running is visible from outside the game. The
guard compares the process list against the same names `LinearAntiCheat` keeps
(`include/GuardChecks.h` has the table, so the two cannot drift apart).
- **Modules the client loaded.** Every module `Client.exe` has loaded is checked for where it came
  from. One loaded out of a user profile, a temporary folder, Downloads or `Users\Public` was put
  there by whoever was logged in rather than installed; the guard reports it with the path, and
  skips the game's own library and the Discord overlay every player has.

It cannot see the player's desktop: a service runs in session 0, where there are no windows to
enumerate, so the window-title checks stay in the client. What it finds is written to
`%ProgramData%\Linear\LinearGuard.log` in the same `[stamp] [DETECTION] …` shape the client
already tails, and the client files those lines against the signed-in account with the flag
`guard` — so the service needs no account or token of its own, and the admin console can tell a
finding from outside the process apart from one inside it.

A cheater who stops the service is not invisible either: every snapshot carries a `guard:` line
saying whether it is installed, running, and how long ago it last wrote its heartbeat
(`%ProgramData%\Linear\LinearGuard.state`, refreshed every five seconds). `LinearGuard.exe
--status` prints the same line, and `--run` runs the checks in a console for a machine where
installing a service is not wanted; `--uninstall` removes it, and so does removing Linear through
`LinearSetup.exe`, which takes the service out before the files it runs from. The client works
either way — the service is a second pair of eyes, not a requirement to play.

**When elevation itself is refused.** On an account that cannot answer a UAC prompt — a standard
user, a machine where the prompt fails with the directory-service error *A referral was returned
from the server*, a home folder on a network share — the installer does not stop there. It writes
the same guard into `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` as
`LinearGuard.exe --run --background`, starts it, and the snapshot reports
`guard: running (user, started at logon)` instead of `(service)`. The checks are identical; what
changes is the privilege they run with — the player's instead of LocalSystem's — so a process that
account cannot open is not visible to it, and the player can end it from Task Manager. Removing
Linear removes that entry too.

### The ladder

The game server's movement guard is the only thing that can prove a speed hack or a fly hack,
because the client's anti-cheat runs inside the client process and a modified client can simply not
run it. It measures speed against the time the player moved rather than the moment a datagram was
read: every `PLAYER_STATE` carries the client's own millisecond clock, and the server believes it
only while it agrees with when the packet arrived. That is what separates a burst of packets
delivered in one tick (measured over the time the player actually walked, so it is not a speed
hack), a stall both clocks agree on (a second of walking is a second of walking), and a client
claiming a quarter of a second in one datagram (held to the millisecond it took to arrive). Climbing
is budgeted rather than timed, and landing pays back what a jump spent, so a player who keeps
jumping or walks up a staircase is not reported as flying for it. A body the physics solver pushes
out of a squeeze — a movable part driven into a player standing against an anchored one — is cut
back like any other impossible step but is not called flight: a climb is only reported once the
client is still asking for height four seconds after the server started cutting it back, and a
flung body has stopped asking long before it lands. Flight and speed are counted separately, so a
few frames of falling back to earth cannot carry a pushed player to the flying threshold on the
back of the horizontal distance the push covered. A confirmed detection is reported
to the website, which keeps the account's strikes:

| Strike | Result |
| --- | --- |
| 1st, 2nd | Warning, shown to the player in game |
| 3rd | Suspension, 1 day |
| 4th | Suspension, 3 days |
| 5th | Suspension, 7 days |
| 6th | Ban |

A detection is not acted on where it is reported: it is held, and a wave gives every account whose
oldest held detection has waited out `BAN_WAVE_WINDOW_MS` (five minutes by default) exactly one
more step. So everyone caught in the same window is answered together, a burst of detections on one
account is one step rather than a climb, and nothing about the timing tells a cheater which check
it failed. The ladder itself is `include/Moderation.h`, so an install tunes it in one place, and
the admin dashboard lists each account's strikes and can pardon or ban by hand.

### Standing, and what a player is told

A suspended or banned account keeps its place on the site: it stays signed in and is told where it
stands, because a door that will not open is not something a player can argue with. Every page
carries the standing — warned, suspended until a time, or banned — and Settings has an **Account
standing** panel listing every entry that led there: what it cost, when, and when a suspension ends.

It does not repeat what was detected, because that names the check that fired and is a map for the
next attempt. The reason and the number of detections behind an action are read in the admin
dashboard only. Only joining a game is still refused, and the game server reads that refusal from
the login check it already makes.

### The proof a detection carries

A server detection carries its evidence with it:

- the frame the guard measured — the claimed position, the position the server had accepted, the
  gap between the packets, and the horizontal travel and climb claimed in that gap;
- the gameplay it was held against — walk and jump speeds, the slack they get, and the climb budget
  left;
- the last ninety packets of the player — where the client claimed to be and where the server put
  it — which the server keeps and sends with the report, so an admin can draw the claimed path and
  the accepted path from above.

All of it is stored with the detection, the wave copies it onto the action it files, and the
dashboard shows it with the appeal, because a correction an admin cannot check is a guess. A
server-side repositioning, such as a spawn or a respawn, starts the clip again, because a teleport
the server chose is not something the player did.

### Appeals

From the standing panel an account appeals one action at a time and only once per action: every
warning, suspension and ban in the record carries its own **Appeal** button, the appeal names the
action it is about, and a second appeal about the same action is refused. The dashboard lists
appeals with **Accept** and **Deny**, beside the action and reason behind each; accepting one is
the same pardon the dashboard already offers, and the record keeps who lifted the restriction and
why.

### Bans follow the machine

An account ban only costs a player the minute it takes to make another account, so a ban also
covers the computer it was earned on.

The client hashes what identifies the machine — the system volume's serial number and the computer
name on Windows, `/etc/machine-id` elsewhere — and sends only the 32-character hash in its join.
The disk serial and hostname never leave the process. `POST /api/verify` takes that hash as
`hardwareId`, records it on the account, and refuses the join when the machine is barred; a guest
join is checked through `POST /api/hardware-check`, so signing out is not a way back in.

Bans from the detection ladder and bans an admin applies both bar the machine the account was last
seen playing from. A pardon — the admin action or an accepted appeal — lifts the machine bans that
account created, so a false positive does not leave the player locked out of their own computer.
The admin console's **Blacklist** section lists every barred machine with the account it was banned
for and the reason, showing lifted rows as history, and offers **Lift** on the ones still active; a
role that lacks the hardware-ban permission does not see the section, and the same list and release
are available directly as `GET /api/admin/hardware-bans` and `POST /api/admin/hardware-bans/lift`.

The hash is not a security boundary: a modified client can send any value it likes, so this raises
the cost of coming back rather than making it impossible.

### Client detections

The client's own anti-cheat is wired into the same ladder: what it detects inside the process is
sent to `POST /api/client-detections` with the player's token, and a report carrying a valid token
is attributable to that account and climbs the ladder like a server detection would. Without a
token there is nobody to punish, so a guest's client has its log and nothing else, and the endpoint
only ever files against the caller's own account. The dashboard counts client detections beside the
strikes.

Two things keep that honest:

- **Its own launcher is not suspicious.** A handle detection naming one of this project's own
  executables is dropped before it is reported, because the site launcher starts the client with
  `CreateProcess` and keeps the handle it waits on, so a clean launch always leaves one.
- **One scan is one detection.** The three lines a single open-handle scan writes (the handle, the
  process behind it, the scan's summary) are filed as the one detection they describe, so one scan
  cannot climb the whole ladder on its own. The module scan is filed the same way — one report
  however many modules it names — because a single start-up loads dozens of them.

Every loaded module still has to be signed by Microsoft, but that rule is applied by the module
scan and not by the loader: the loader-level `MicrosoftSignedOnly` policy applies to the whole
process, cannot except one publisher, and answers a refused DLL with a `Bad Image` dialog that
hangs the client mid-run. `Detections::IsAllowedModuleSignature` holds each module to a Microsoft
signature, read from the file's embedded signature or from the catalog Windows signs it through,
whichever holds it. Discord's publisher is the one named exception, and a module under
`%SystemRoot%` is held to a valid signature from its own vendor instead, since the graphics, audio
and chipset drivers install their libraries there and sign them with AMD's, Intel's or NVIDIA's
name; Discord's `DiscordHook64.dll` is loaded into every game running beside Discord and hooks the
frame the client presents. The client also drops detections that name that module, the way it
drops handle detections about its own launcher.

### What a client detection sends staff

A detection line names the check; it does not say what the machine looked like. So the client attaches a
bounded system snapshot to every detection it files (`include/SystemSnapshot.h`, built in
`src/SystemSnapshot.cpp`): the Windows build and architecture, the computer and account name, the
client's own path, process id, uptime and handle count, the modules it has loaded (base, size, path) and
the processes running beside it (pid, parent pid, name).

It opens with what the check itself named, looked up in the machine as it is at that moment: the module a
scan distrusted and where it sits in memory (or that it is no longer loaded), the process behind an open
handle with its pid, parent and image path (or that it is no longer running), and whether a window title a
check looked for is still on the desktop. The name never travels in the detection text — the ladder files
one label per scan, not six — so this is where staff see what tripped it, instead of searching the lists
below for it.

It is plain text, capped at a few kilobytes, and carries no file contents, no credential and no
environment variable. The website stores it with the detection (`snapshot` on `POST
/api/client-detections`) and the wave copies it onto the action that detection produced, so it is still
there once the queue has been cleared.

Staff read it in the admin console. The **Evidence** cell of a row opens `GET
/api/admin/users/:id/detections`, which returns the queued detections and the actions already taken with
their snapshots, plus the machine the account last played from and whether it is barred already. The
panel's **Blacklist device** button sends the moderation action `blacklist`: the account is banned and
that machine is put on the hardware ban list, so a new account on the same computer is refused at the
join. It asks for the hardware-ban permission on top of the moderation one, and when the account has
never joined from a client that sends its machine id there is nothing but the account to restrict — the
panel says that instead of doing half of what its button says.

## The website

`WebApp.exe` is the website backend, written in C++ under `src/` (`WebApp`, `WebHttp`, `WebJson`,
`WebCrypto`, `WebStore`). It serves `web/public`, owns accounts, avatars, friends, games and local
game-server instances, and needs no npm, SQLite or third-party libraries.

```powershell
.\build\windows-release\Release\WebApp.exe
```

It listens on <http://localhost:3000> by default. Set `WEB_DIR` if it cannot find `web/public` from
its working directory.

### The server console

`WebApp.exe` opens a **server console window** instead of relying on a terminal. The window shows:

- the live server log with timestamps and levels, a filter box and level toggles;
- the address the site is served on;
- every game server it has running — port, pid, players, uptime — each with a **Stop** button and
  that server's captured output;
- buttons to open the site in the browser, copy the log and clear it. Closing the window stops the
  website and every game server it started.

The text is still written to the terminal, so run it with `--nogui` (or set `LINEAR_NO_GUI=1`) on a
headless host or in CI. If no window can be created, it falls back to the plain console on its own.

### Configuration

Configuration comes from the environment. `ServerSetup.exe` can write the ones a server needs to
`server.conf` instead, which is read as a fallback: a variable that is set always wins, so the file is
a convenience and never a second configuration system ([Setting up a server](#setting-up-a-server)).

| Variable | Default | Meaning |
| --- | --- | --- |
| `PORT` | `3000` | HTTP port |
| `WEB_DIR` | `web` | Directory containing `public/index.html` |
| `DATABASE_PATH` | `web/users.json` | JSON data file |
| `DATA_KEY` | — | Key the data file is sealed with: 64 hex characters, or any text hashed into 32 bytes. Without it the key is derived from `JWT_SECRET` |
| `JWT_SECRET` | — | Token signing secret; required, 32+ characters in production. Outside production an unset value is generated once and kept in `jwt-secret` beside the data file |
| `STARTER_PASSWORD` | — | Password for the seeded `defaultuser0` owner; required, 12+ characters, in production |
| `TRUSTED_PROXIES` | — | Comma-separated proxy addresses whose `X-Forwarded-For` may name the client for rate limiting |
| `JWT_EXPIRES_IN` | `7d` | Token lifetime |
| `PASSWORD_ITERATIONS` | `120000` | PBKDF2-SHA256 rounds |
| `CORS_ORIGIN` | — | Comma-separated allowed origins; same-origin is always allowed |
| `AUTH_RATE_LIMIT_WINDOW_MS` / `AUTH_RATE_LIMIT_MAX` | — | Extra throttling for account endpoints |
| `RATE_LIMIT_WINDOW_MS` / `RATE_LIMIT_MAX` | `60000` / `600` | API budget per client address |
| `CHAT_RATE_LIMIT_WINDOW_MS` / `CHAT_RATE_LIMIT_MAX` | `10000` / `5` | How many chat messages one account may post per window |
| `BAN_WAVE_WINDOW_MS` | `300000` | How long a detection is held before the wave acts |
| `GAME_WORLDS_DIR` | `web/game-worlds` | Where published `.world` files are written |
| `LINEAR_HUB_REPO` | the checkout the site runs from | Repository the `/hub` pages read. Relative to the web folder; a folder without `.git` leaves `/hub` explaining that no repository is open |
| `SERVER_SETTINGS` | `server.conf` beside the program | Settings file read at start-up. Its keys are the variables in this table, and a variable that is already set wins |
| `GAME_SERVER_HOST` / `GAME_SERVER_BASE_PORT` | `127.0.0.1` / `7777` | Local game-server address |
| `GAME_INSTANCE_EMPTY_GRACE_MS` | `30000` | How long an empty game instance stays up |
| `SERVER_EXECUTABLE_PATH` / `CLIENT_EXECUTABLE_PATH` | — | Binaries launched when a game is played |
| `PUBLIC_BASE_URL` | `http://localhost:3000` | URL handed to the native server and client for web auth. When unset, Play uses the request's `Host` if it is a plain `host:port`, and the local default otherwise |
| `ADMIN_USERNAMES` | `defaultuser0` | Comma-separated extra accounts allowed into `/admin`. Each name is resolved to its account at start-up, so the account must exist first, and signup and rename refuse a configured name |

Every `/api/` request is counted per client address in a fixed window with a budget of
`RATE_LIMIT_MAX` calls. Over budget the site answers `429` with `Retry-After` in seconds, and the
refusal is not counted as another call, so waiting out the window is enough to come back. The
budget is loose on purpose: one page load makes a handful of calls, and a game server running
beside the website calls the same endpoints over loopback. The account endpoints keep their own
tighter limit on top, and pages and assets are read from disk without being counted.

Passwords are stored as PBKDF2-SHA256 hashes and sessions are HS256 JWTs.

A fresh install seeds one account, `defaultuser0`, with the password `local-starter-account`. It
owns the starter games and is the default admin, so `POST /api/login` with
`{"username":"defaultuser0","password":"local-starter-account"}` signs into it. That published
password is a development convenience: with `NODE_ENV=production` the backend refuses to start
until `STARTER_PASSWORD` names a different
one of at least 12 characters, so a public install cannot come up with a known administrator login.

### The data file

`web/users.json` holds every account, so it is sealed rather than left as JSON
that anyone holding the file can read. Each account record is encrypted on its
own with **AES-256-GCM** under a fresh 12-byte nonce per save. What stays
readable is what the site already shows: the account id, the name it is looked up
by, timestamps, coin and playtime counts, and whether it is suspended. What does
not is the password hash, the recovery hash, the machine id, the moderation record
and the evidence attached to a detection.

Nothing is decrypted at startup. A record stays sealed until a request needs that
one account: signing in opens the account being signed into, reading a standing
opens that account's record, and the ban sweep asks the store which accounts hold
a queued detection instead of opening every account to find out. A record that was
opened stays open in memory for the life of the process, and the next save re-seals
it with a new nonce -- so a save never re-encrypts a record it did not have to
read, and no ciphertext on disk is ever written twice.

Each sealed value is bound to its account id as associated data, so a value moved
into another row fails to authenticate rather than decrypting into the wrong
account. A value that does not open (wrong key, edited file) leaves that account
with no password hash, which refuses every sign-in instead of letting one through,
and says so on stderr.

The key is `DATA_KEY`: 64 hex characters, or any other text, which is hashed with
SHA-256 into one. Set it. Without it the key is derived from `JWT_SECRET`, so an
upgrade from an older build keeps reading its own data and the startup log says
which key source is in use -- but changing `JWT_SECRET` after that locks the data
file, so set `DATA_KEY` first if you plan to rotate it. An install that has never
had a key keeps writing the old readable layout, which is what a file from an
earlier build looks like; the first save with a key seals every record in it.

### Accounts, recovery and deletion

There is no email address on an account and no mail service, so recovery works with a one-time code
instead. `POST /api/signup` returns a `recoveryCode` exactly once and stores only its
PBKDF2-SHA256 hash; `POST /api/account/recover` with
`{ "username": "...", "recoveryCode": "...", "newPassword": "..." }` sets a new password and rotates
the code, so a code that was used stops working. Codes are 20 hex characters shown in groups of
five, and the comparison strips the dashes and the case.

An account created before this existed — including the seeded `defaultuser0` — has no code until it
generates one with `POST /api/account/recovery`, which needs the current password. The login page
carries the recovery form under **Forgot your password?**, and Settings has a button to issue a new
code.

- `POST /api/account/username` renames the signed-in account after checking its password, applies
  the same 3–20 character rule as signup, and returns a fresh token because the username is a claim
  inside it.
- `POST /api/account/delete` removes the account with its avatar, stats, friendships, blocks, the
  reports it filed and its games — world files deleted, running instances stopped — after checking
  the password. The install owner is refused with `400`, because the install cannot be recovered
  without that account.
- `GET /api/account/export` returns the same data as JSON — including the chat messages the account
  wrote and the files attached to them, with their scan verdicts and download links — and leaves the
  password and recovery hashes out.

All three live in Settings, next to the password form.

Changing the password raises the account's token version, and every token carries the version it
was issued with, so sessions from before the change are refused with `401` instead of staying valid
until they expire. The form that changed the password is handed a fresh token and carries on; a
recovery revokes everything, because there is no session to hand one to. Renaming is not a
credential change, so other sessions survive it.

### Captchas

Signing up, logging in and resetting a forgotten password all need a solved captcha. There are two
kinds, and either one satisfies an endpoint:

- **Human.** `GET /api/captcha?kind=human` returns `id`, `kind`, `image` and `prompt`. The `image`
  is a self-contained `data:image/svg+xml` URI of four digits drawn from a 5x7 bitmap font, with
  jittered and rotated glyphs, noise lines and dots. The digits exist only as pixels, so the answer
  cannot be read back out of the markup the way a `<text>` element would allow. The signup, login
  and recovery forms send `captchaId` with `captchaAnswer`; spacing and dashes are ignored.
- **Machine.** `GET /api/captcha?kind=machine` returns `id`, `kind`, `difficulty`, `algorithm` and
  `input`. Find a decimal `nonce` where `sha256("<id>:<nonce>")` starts with `difficulty` hex
  zeros, then send `captchaId` with `captchaNonce`. This is what `Auth::login` does, so the desktop
  client's publish login keeps working: a program cannot read the image, but it can hash, and the
  work is useless to a person.

A challenge is single use and expires after five minutes. A wrong answer spends it too, so every
attempt needs a fresh one, and the existing per-address rate limit still applies on top. Challenges
live in the website process's memory, so restarting the backend invalidates the ones in flight.

```bash
# Ask for a machine challenge, then hash until the digest starts with zeros.
curl -s "http://localhost:3000/api/captcha?kind=machine"
```
### Friends

`/friends` is the roster as a page of its own, linked beside Chat in the menu bar: who is online, the
requests waiting on an answer, the requests you sent (cancellable from the same card), and a username
search that adds someone without leaving the page. The dashboard's **Friends / Requests / Search**
tabs and the profile page read the same endpoint and draw the same cards, so the three cannot
disagree about a relationship.

The rules are the system's, not the page's. A pair has one row, so a request that crosses an existing
one is answered rather than duplicated, and a request to an account that had already asked you is
accepted on the spot — two people reaching for each other should not have to press two buttons. A
blocked pair is refused with `403`, because a block ends contact in both directions and the search
already hides it. The roster is capped at 200 accepted friends and 50 sent requests still waiting,
so relationships cannot be used to grow the data file without bound. Presence is the same two-minute
window the rest of the site uses, which is why the roster can say how many are online without a
second connection, and deleting an account takes its friendship rows with it.

### Blocks, reports and presence

`POST /api/blocks` with `{ "userId": 3, "blocked": true }` blocks an account and drops any
friendship between the pair; `false` removes the block. A block hides both accounts from each other
in `/api/users/search` and shows up on the profile as `"blocked": true`.

A block reaches the game as well. Before a signed-in player is let into a game server, the server
asks `POST /api/blocks/join` on that player's own token for the names already in the room, and a
pair blocked either way is refused with the name and the reason. The question is asked from the
joining account's session, so the answer can only ever describe blocks that account is part of; a
website that cannot be reached does not refuse the join, since a block is a courtesy of the join
path and an outage must not lock everybody out of every game. Guests have no account, so they are
not checked.

`POST /api/reports` files a report against a `game` or a `user`, which the admin dashboard lists
newest first under **Reports** and counts in its totals.

`/api/verify` and `/api/me/social` record the time of the request against the account, and a friend
counts as online while that time is under two minutes old — that is what the green dot next to a
name in the friend list means. The dashboard reloads `/api/me/social` every 45 seconds while it is
open, so presence stays current without a second connection.

### Coins and avatar items

`/avatar` sells hats, paid for with the coins the game server already awards for playtime: a minute
played is one coin. `GET /api/avatar` returns the catalog with `owned` and `equipped` flags plus
your balance, `POST /api/avatar/buy` charges the price, and `POST /api/avatar/equip` wears a hat or
takes it off (`{"itemId": ""}`). A hat has to be owned before it can be worn, buying one twice is
refused, and saving body colours through `POST /api/avatar` leaves the equipped hat alone.

The catalog is `include/AvatarItems.h`, so the shop, the web preview and the 3D client all draw a
hat from the same size, colour and offset. In the client the hat is a posed part that follows the
head every frame, so it moves with the walk and breathing animation. The hat travels in the player
list the game server sends, so the other players in your game see it too; an id this build's
catalog does not know is dropped rather than drawn.

Valid avatar `faceId` values are `classic`, `happy`, `surprised`, `smirk` and `wink`. The web
previews and the native client use the same transparent face PNG assets.

### Game passes, repeatable purchases and subscriptions

A game sells up to twelve things from its own page. The owner adds them in the **Passes and
subscriptions** panel, which only the owner sees; a player pays for them with the same coins
playtime earns, so no payment provider is involved.

- A **one-time pass** (`kind: "pass"`) is bought once and owned for good. Buying it again is
  refused rather than charged twice.
- A **repeatable purchase** (`kind: "repeatable"`) can be bought again and again, and `count` in
  the answer is how many times the account has bought it.
- A **subscription** (`kind: "subscription"`) buys a term of `periodDays` days. While the account
  can afford the price and has not cancelled, the next term is charged from its coins when the
  current one runs out; when it cannot pay, the subscription lapses instead of going into debt.
  Cancelling stops the next charge and keeps access until the term ends.

`GET /api/games/:id` carries a `passes` array with each pass's price, kind and buyer count, and,
for a signed-in viewer, `owned`, `count`, `autoRenew` and `expiresAt`. Buying is `POST
/api/games/:id/passes/:passId/buy`; the price is read from the stored pass and never from the
request, so a page cannot name its own price, and the answer carries the new balance so the page
can say what the purchase cost. `POST /api/games/:id/passes/:passId/cancel` turns off renewal.

An expired term is settled when the game page is next read: a renewing subscription is charged if
it can afford to be, and otherwise marked lapsed. That keeps the data file's answer current without
a scheduler of its own. Deleting a pass, or the game it belongs to, drops every account's row for
it; an account's rows go with the account, and they are included in the data export.

### Games, likes and sorting

`/games` lists the public games with their scores. A **Like** on a card, or on a game's own page, is
one row per account and game in the data file rather than a counter: the same account cannot lift a
game twice, and the page can still say whether *you* liked it after a restart. `POST
/api/games/:id/like` toggles it and answers with the new count, so the button shows what the server
recorded instead of guessing. A private game answers `404` to anyone but its owner, which is the
answer its page gives too.

The list sorts by likes (the default), newest or title, and two games on the same score fall back to
their titles so the order never shuffles between visits. The page fetches the list once and orders
what it already has, so changing the sort costs no request and cannot show a different set of games
than the one that was loaded.

### Script editor

`/editor` is the website's code editor for a game's `.rbx` script — the file the game server loads
beside the world, which is what makes a game's parts move. It is for game code rather than the
engine's own sources, and it is not a second Studio: running and debugging a script still happen in
the desktop Studio, while this page opens the file a published game will run.

The page has a game picker, line numbers, `Tab` indentation, `Enter` that keeps the current
indentation, `Ctrl+S` (or `Cmd+S`) to save, the line and column under the cursor, and the size
limit. An unsaved buffer is marked, and leaving the page with one asks first. The creator page
links straight to it, with the game already selected.

`GET /api/games/:id/script` returns the owner's script text and the limit, and
`PUT /api/games/:id/script` with `{ "text": "..." }` writes it back in place. The first save names
the file after the game (`game-<id>.rbx` in the game-worlds directory) and stores that path on the
game; later saves rewrite the same path, so the file a game server was launched with never changes
under it. A script is capped at 256 KB, both routes are owner-only (anybody else gets `404`, so a
private game's existence is not revealed through them), and a game seeded from a starter game keeps
its own copy of the script, so editing it never touches the bundled original.

### Chat

`/chat` is the site's chat, not a picture of one: a server rail listing every public game, the
channel list of the room you are in, the message log and the member list. Every room has the same
four channels — `general`, `world-building`, `bug-reports` and `sound-design` — and that list comes
from the server, so the page and the store cannot disagree about what a channel is called.

Messages are rows in the data file `WebApp.exe` already owns (`web/users.json`), with the author's
name copied in, so a message still reads correctly after a rename or a deletion. Reading is open to
anyone; posting needs an account, and the endpoint checks the account's standing, so a suspended or
banned account can read a room and cannot write to it. A channel keeps its newest 200 messages and
the install keeps its newest 4000, oldest dropped first, so chat history cannot become the largest
thing in the file. Deleting a game or an account deletes the messages that belong to it.

The page is live because it polls: while the tab is visible it asks for messages after the newest
id it already has every four seconds, and appending only what is new is what keeps the log from
flickering. The poll is also what keeps you in the member list, so the online dots come from the
same request as the messages. Blocking works here as it does everywhere — a block hides both
accounts' messages from each other, and the log reports how many it hid instead of looking
truncated for no reason.

Unread state belongs to the room rather than to the tab: the rail counts each room's unread messages
and the channel list counts each channel's, and a message stops counting when the account has seen
it. The mark moves with the page that is being drawn — a poll of a channel marks it read — so a
badge disappears when the messages were actually on screen, not when a tab happened to gain focus.
The mark is a row in the data file, one per account, room and channel, so a badge survives a
restart, and the browser tab shows the total while you are reading something else.

A room exists because a game does, so the rail lists the public games plus every game of your own,
private ones included — a room you own is yours to sit in before anyone else can see it. Making
that room used to mean having a `.world` file to upload, which a browser-only account does not
have, so <a href="create.html">Create</a> now offers a blank baseplate as the default: a flat plate
and one spawn, published by the server from `starterWorldSource()` rather than from a file. Picking
"Upload a .world file" does exactly what it did before.

One account may post five messages in ten seconds (`CHAT_RATE_LIMIT_MAX` per
`CHAT_RATE_LIMIT_WINDOW_MS`); past that the composer shows the wait the server sent back rather
than losing the text. Guests can read: the composer explains that posting needs an account and
links to the sign-in page. Served straight from `web/public` with no backend, the page says it
cannot reach the chat instead of showing a conversation that never happened.

#### Attachments, scanning and voice clips

A message can carry one file. **Attach** takes a picture, a clip or a text file, and **Voice**
records up to sixty seconds from the microphone and posts the result as a voice clip. That is a
recorded message in the room, not a live call: a call needs an audio stream between two browsers —
WebRTC plus an Opus encoder, neither of which this repository vendors — while a clip needs only the
recorder the browser already has. Live calls are not implemented, and the page does not pretend
they are.

An upload is a raw body on `POST /api/games/:id/uploads` with the name in `X-Upload-Name`, so no
multipart parser is involved and an uploaded name never becomes a path: the bytes are written as
`<id><extension>` into an `uploads` folder beside the data file, never under `web/public`, and they
are read back only through `GET /api/games/:id/uploads/:uploadId?t=…`, where `t` is 128 random bits
handed out only in that room's message list. The token is in the URL because an `<img>` or an
`<audio>` element cannot send a session header; a guessed id without the token answers `404`. A
message cites the upload by id, and only the account that uploaded it, in that room, can post it.

Every upload is scanned before anything is written (`include/MalwareScan.h`):

| Verdict | When | What happens |
| --- | --- | --- |
| clean | nothing matched | stored and shown |
| suspicious | the bytes disagree with the extension, or a text file carries markup | stored, labelled in the room, and served as a download |
| blocked | a program inside the file, a document with macros, a downloader command, the EICAR test file | refused with the detection name; nothing is written |

The detection names are family-style — `Win32.Executable`, `Trojan.Macro`, `Trojan.Downloader`,
`Trojan.Generic`, `EICAR-Test-File`, `Heuristic.Mismatch`, `Heuristic.Markup` — and the checks are
static: a fixed list of headers, containers and command strings, with no signature database, no
sandbox and no opinion about a file that only turns harmful when another program opens it. It is a
gate for attachments, not an anti-virus engine, and `SECURITY.md` says the same. The extension
allowlist is the first gate and the scan is the second: a `.exe`, an archive or a `.html` page is
refused by name alone.

An account may keep 40 attachments totalling 40 MiB. Attachments follow their messages: when the
oldest messages of a channel are trimmed out of the file, the files they carried are deleted and the
space comes back, so a busy room cannot fill the disk.

The layout folds down with the window: the member list becomes a drawer below 1180px and the
channel column below 900px, both closed with Escape or a click outside. Every colour comes from the
existing custom properties, so light and dark both work, and pages carry a **Chat** link in the
menu once you are signed in.

### Admin dashboard

`/admin` shows the local install at a glance: account, game, live server, launch and playtime
totals, the full user and game lists, the running game-server instances, and a Delete action that
removes a game together with its published `.world` file (stopping any instance for it first).

It is laid out like `/settings`: the console's sections — Overview, Users, Roles, Appeals, Games,
Instances, Diagnostics and Reports — on the left and one of them open on the right, with the open
section in the address (`/admin#appeals`). Every table is loaded once when the page opens, so
switching sections does not refetch, and Refresh still reloads the lot. A replay opened from an
appeal switches to Appeals first, because that is the section the replay belongs to.

Each account row carries the balance it earned by playing and a Give box beside it, so an admin can
hand out coins — a prize, a refund, or making a run the server dropped good — without touching the
playtime that earned the rest. A grant is one account at a time and only ever adds, 1 to 100000
coins, and it lands in the same balance Settings and the avatar shop read.

The dashboard is for staff roles rather than for a list of names. The account that owns the
install is always the Owner: the seeded `defaultuser0` account keeps that role after a rename or a
differently-spelled seed, because the owner is matched by id rather than by name. `ADMIN_USERNAMES`
names other accounts that are Owner as well; it never replaces the install's own owner, so naming
someone else there cannot lock it out of `/admin`. A configured name is resolved to its account id
when the backend starts, so giving a name up and letting someone else claim it does not hand them
the panel. That also means the account has to exist before its name goes into the variable: signup
and rename refuse a name on the list, so create the account first, then add the name and restart. A
signed-in account below what a route needs gets `403` with its own role in the message, and the
Admin link stays hidden for it.

### Roles and staff

Every account carries one role. The roles are defined once, in `include/Roles.h`, and the dashboard
shows the same table it reads, so a role that is not there cannot be stored on an account.

| Role | Rank | What it may do |
| --- | --- | --- |
| Player | 0 | Nothing beyond playing; every account starts here |
| Premium | 10 | Badge only |
| Contributor | 20 | Badge only |
| Translator | 30 | Badge only |
| Verified | 40 | Badge only; the identity badge |
| Star Creator | 50 | Badge only |
| Support | 100 | Opens the dashboard and answers appeals |
| Moderator | 200 | Support, plus warn, suspend, ban and pardon, and the replays behind them |
| Administrator | 300 | Moderator, plus deleting games, giving coins, hardware bans and handing out roles |
| Owner | 400 | Everything, including moving an administrator |

An account's role is read from its record on every request rather than carried in the session token,
so a change lands on the next page load and revoking a role takes effect immediately. The dashboard's
picker offers only the roles below the caller's own and the server refuses anything else: a role may
only be handed out by an account above both the role being given and the one the target holds, nobody
may change their own role, and the table has one Owner, appointed by the install. Moderation follows
the same ladder, so a moderator cannot ban an administrator and an administrator cannot act on a peer.

Community roles are badges and nothing else: they show beside the username on a profile and in the
dashboard's account list. Staff roles also carry the staff style on those badges. A change is one
`POST /api/admin/users/:id/role`, and the dashboard's Roles panel lists the whole ladder with what
each role is allowed to do.

### The menu bar

Every page but Chat carries the same bar: the brand, plain text items for Home, Games, Chat, Friends,
Tour and Support, a **Create** menu, the people search and an account menu. Groups that would
otherwise crowd it live in a menu panel of labelled columns — Create holds a new game and Developers
beside the games and the avatar shop, the account menu holds the profile pages, the standing page and
log out — so a signed-in bar stays on one line instead of wrapping into two rows of boxes.

Guests see **Sign in** and a filled **Sign up** where the account menu would be. The bar marks the
page being read with a rule under the item and `aria-current="page"`. A menu opens on click or with
ArrowDown on its trigger, closes with Escape (which puts the focus back on the trigger), a click
outside it, or following one of its links, and only one is open at a time. The search field carries a
`/` hint: pressing `/` anywhere outside a field puts the caret in it, and submitting goes to
`/search?q=`, the page that lists matching people.

### 404, CSP and themes

An address that matches no page answers with `404.html` and a real `404` status instead of a JSON
error. Every response carries a `Content-Security-Policy` that allows only same-origin scripts,
styles and images plus the vendored three.js build, with `'unsafe-inline'` for styles because the
avatar preview sets colours through the `style` attribute. No page uses an inline script or an
`on...` handler, so nothing relies on that being relaxed further.

Settings offers **Follow the system**, **Light** and **Dark**. The choice is stored in
`localStorage` beside Reduce motion and applied as `data-theme` on `<html>`; with the default,
`prefers-color-scheme` decides. Every colour is a CSS custom property, so the theme is one variable
block rather than a second stylesheet.

### Accessibility

The pages are meant to be usable from the keyboard and from a screen reader, and the control
panel is held to the same rules:

- Every page opens with a **Skip to content** link and puts its body in `<main id="main">`, with
  one `<h1>` and headings that step down from there. The menu marks the page you are on with
  `aria-current="page"`.
- Keyboard focus is always drawn: a 3px ring in the text colour, offset outside the element, on
  every link, button, field, tab and summary. The hover styles invert their colours, so the ring
  sits outside the fill instead of disappearing into it.
- Each field has a real `<label>`, the hint under it is joined to it with `aria-describedby`
  (signup, login, settings and the script editor), and the status line turns into `role="alert"`
  while a message is an error, so a refusal is announced instead of being missed. A check that
  blames one field — a password that does not match, a missing world file, a coin amount that is
  not a number — also marks that field `aria-invalid`, attaches the message to it and moves focus
  there, so the correction starts where the mistake is. Radio options that belong together sit in
  a `<fieldset>` with the prompt as its `<legend>`.
- The dashboard's tab strip is the whole ARIA tab pattern: each tab names its panel with
  `aria-controls`, panels name their tab with `aria-labelledby`, and only the selected tab is in
  the tab order — arrows, Home and End move between them.
- Chat is a `role="log"` live region, so arriving messages are read without replaying the page;
  Escape closes the channel and member drawers, and the composer's hint says what Enter and
  Shift+Enter do.
- The avatar preview renders through WebGL, so it is exposed as a labelled image and the canvas
  behind it is hidden from assistive technology; the script editor's textarea is described by
  its shortcut hint and saving is announced from the editor bar.
- Reduce motion is honoured from `prefers-reduced-motion` and can be turned on in Settings; both
  remove transitions and animated scrolling. Every colour is a custom property, and the text,
  muted text and status accents meet WCAG AA contrast on their backgrounds in both themes — the
  lowest pair is 5.27:1. Controls stay at or above the 24×24 CSS pixel target, and forced-colours
  mode gets a system-colour focus ring because the palette is replaced there.

### Caching and page weight

Static pages and assets carry an `ETag` and `Cache-Control: no-cache`: the browser keeps its copy
but asks before using it, so an edited file is seen on the next request while an unchanged one
costs a `304` and no body. Generated API answers keep their own `no-store`, so a session or a coin
balance is never cached.

There is no gzip or Brotli stage — the server sends files as they sit — so the weight is kept down
at the source. `app.js` and `style.css` are the only files every page loads; three.js is imported
only on the pages that draw an avatar; and the placeholder game art and the avatar face textures
ship as WebP at the size they are displayed (a 1120×630 banner, a 192×192 icon and five 512×512
faces, 99 KB, 11 KB and 42 KB in total) instead of the multi-megabyte originals. On the games page the first row of cards loads eagerly with the first
banner marked `fetchpriority="high"`, and the rest are lazy.

### Privacy and terms

`/privacy` and `/terms` are the policy pages (`web/public/privacy.html` and `terms.html`), both
public and linked from a footer that every page carries next to the menu bar. They describe what
this build actually does rather than boilerplate: the account record in the JSON data file,
passwords kept only as PBKDF2-SHA256 hashes, the JWT session and display preference in
`localStorage`, no cookies and no third-party analytics, public profiles and public games,
game-server logs under `web/game-server-logs`, and coins and hats as prototype-only value with no
cash equivalent. The terms cover accounts, acceptable use, published worlds, availability,
liability and the fact that the person running the install is the party responsible for it.

Both are a starting point for a local prototype, not legal advice: have them reviewed before
pointing an install at the open internet, and adjust the contact and governing-law wording to
whoever operates it.

### Support

`/support` (`web/public/support.html`) is the page a stuck player is pointed at, linked from the
menu bar and the footer of every page. It collects the answers this build actually has instead of a
contact form nothing answers: the backend has to be running for any list to fill, a session expires
after the configured lifetime and signing in again is the fix, a forgotten password needs the
recovery code from the sign-in page, chat posting needs an account and an unrestricted standing, an
attachment is capped at two mebibytes and only the listed types are accepted with the scanner's
verdicts described in plain words, a game that will not start is a game server whose log is under
`web/game-server-logs`, an infraction is answered by the appeal form in Settings, a report goes
through a game page, and the export and the delete button are both in Settings. The last section
says who the support is: the person who runs the install, because the accounts and the logs are on
their machine and this build has no external support address to invent.

### Settings

`/settings` is the account page, laid out as a list of sections beside the one section it opens:
Account shows the signed-in username, user id and coin balance and changes the username; Security
holds the password form and the recovery code; then Devices, Infractions, Display and Data. The open
section is part of the address (`/settings#devices`), so a link can name one, and the list behaves
like a tab list, so the arrow keys move between sections.

The password form posts to `POST /api/account/password` (`{"currentPassword": "...", "newPassword":
"..."}`, 8 to 128 characters, the current password is required, a wrong one is refused with `403`
and the new one must differ from the old). Display has the Reduce motion switch.

Devices shows the one session this browser holds, the date its token runs out and a Log out button.
There is no device registry in this build, so that list never grows: changing the password issues a
new token version and signs out every other browser, which is how a session elsewhere is ended.

The switch is a browser preference rather than an account setting: it is stored in `localStorage`
and applies the same `reduce-motion` rules as the `prefers-reduced-motion` media query, so it holds
for every page in that browser without touching the account.

## Web API

All routes take and return JSON; authenticated routes need `Authorization: Bearer <token>`. Tokens
are no longer accepted in avatar URLs. `/api/verify` still accepts a body token as a deprecated
compatibility fallback, but new callers should use the header.

### Authentication and the account

| Route | What it does |
| --- | --- |
| `POST /api/signup` | Creates the account; returns a one-time `recoveryCode` |
| `POST /api/login` | `{ "username": …, "password": … }` — returns the JWT |
| `POST /api/verify` | Checks a token, the account's standing and the machine id |
| `POST /api/hardware-check` | Answers whether a machine may join; used for guest joins |
| `POST /api/account/password` | Current and new password |
| `POST /api/account/recover` | `{ "username", "recoveryCode", "newPassword" }` — resets and rotates the code |
| `POST /api/account/recovery` | Current password; issues a fresh recovery code |
| `POST /api/account/username` | New name and current password; returns a fresh token |
| `POST /api/account/delete` | Current password; removes the account and everything it owns |
| `GET /api/account/export` | Everything kept about the account, as JSON |
| `GET /api/account/standing` | The caller's standing, infraction record and appeals |
| `POST /api/account/appeal` | `{ "message": "..." }` — files an appeal while restricted |

### Avatars, profiles and friends

| Route | What it does |
| --- | --- |
| `GET /api/avatar` | Catalog with `owned`/`equipped` flags and the balance |
| `POST /api/avatar` | Saves colours and `faceId` |
| `POST /api/avatar/buy` | Buys a hat |
| `POST /api/avatar/equip` | Wears or removes a hat (`{"itemId": ""}` removes) |
| `GET /api/me/social` | Own profile, friends and requests; also marks presence |
| `POST /api/me/playtime` | `{ "seconds": 120 }` — records authenticated playtime |
| `GET /api/users/search?q=Player` | Search by username or exact id |
| `GET /api/users/:id` | Public profile, avatar, stats and friends |
| `POST /api/friends/request` | `{ "userId": 2 }` — sends or accepts a request |
| `POST /api/friends/respond` | `{ "userId": 2, "action": "accept" }` |
| `POST /api/friends/remove` | Removes a friend or cancels a pending request |
| `POST /api/blocks` | `{ "userId": 2, "blocked": true }` |
| `POST /api/blocks/join` | `{ "players": ["Pilot", "Builder"] }` — asked by a game server on the joining player's token; answers `"blocked"` with the names that account may not share a room with |
| `POST /api/reports` | `{ "targetType": "game", "targetId": 1, "reason": "..." }` |

### Chat

| Route | What it does |
| --- | --- |
| `GET /api/chat` | Public games as chat servers, the channel list, and whether the caller is signed in |
| `GET /api/chat/:id?channel=general&after=0` | One room: messages (only newer than `after`), members, and what the caller may do |
| `POST /api/chat/:id/messages` | `{ "channel": "general", "body": "...", "attachmentId": 3 }` — posts as the caller; 500 characters at most, and the body may be empty when a file is attached |
| `POST /api/games/:id/uploads` | Raw body plus `X-Upload-Name`; scans, then stores; `422` carries `detection` when the file is blocked |
| `GET /api/games/:id/uploads/:uploadId?t=…` | One attachment through its token link; pictures and clips inline, everything else as a download |

### Games

| Route | What it does |
| --- | --- |
| `GET /api/games` | Public games for the games page |
| `GET /api/games/:id` | Details, world stats, active local instances and the game's passes |
| `GET /api/games/mine` | Your published games |
| `POST /api/games/:id/like` | Toggles your like on a game; answers with `{ "liked", "likes" }` |
| `POST /api/games` | `{ "title", "description", "isPublic", "worldText" }` — publishes a world file; `{ "starter": true }` instead of `worldText` publishes a blank baseplate |
| `POST /api/games/:id/play` | Starts or reuses a local server; returns native launch metadata |
| `GET /api/games/:id/script` | Owner only: the script text and the 256 KB limit |
| `PUT /api/games/:id/script` | Owner only: `{ "text": "..." }` |
| `POST /api/games/:id/passes` | Owner only: `{ "name", "description", "kind", "price", "periodDays" }` — `kind` is `pass`, `repeatable` or `subscription` |
| `PUT /api/games/:id/passes/:passId` | Owner only: changes a pass; the stored price is what buyers are charged |
| `DELETE /api/games/:id/passes/:passId` | Owner only: removes a pass and every account's row for it |
| `POST /api/games/:id/passes/:passId/buy` | Buys a pass with coins; a repeatable one can be bought again, a subscription buys a term |
| `POST /api/games/:id/passes/:passId/cancel` | Stops a subscription renewing; access lasts until the term ends |

### Detection, moderation and admin

| Route | What it does |
| --- | --- |
| `POST /api/client-detections` | What the client's anti-cheat found; files against the caller's account |
| `POST /api/instance-detections` | What a game server's movement guard caught, with its proof |
| `GET /api/admin/overview` | Site totals plus user, game and instance lists |
| `GET /api/roles` | The ladder: each role's id, name, rank, staff flag and permissions |
| `POST /api/admin/users/:id/role` | `{ "role": "moderator" }` — a role below the caller's own |
| `DELETE /api/admin/games/:id` | Deletes a game and its world file |
| `POST /api/admin/users/:id/coins` | `{ "amount": 100 }` — gives an account coins |
| `POST /api/admin/users/:id/moderate` | Pardons or bans an account by hand |
| `POST /api/admin/appeals/:id` | `{ "action": "accept" }` or `deny`; accepting pardons |
| `GET /api/admin/hardware-bans` | Lists the machines barred from joining |
| `POST /api/admin/hardware-bans/lift` | `{ "hardwareId": "…" }` — lets one machine back in |

The game server reports authenticated player sessions to `/api/me/playtime` while a player is
connected and once more when the player disconnects.

### Trying it with curl

```bash
# Sign in as the seeded admin and keep the token.
TOKEN=$(curl -s localhost:3000/api/login -H 'Content-Type: application/json' \
  -d '{"username":"defaultuser0","password":"local-starter-account"}' | sed 's/.*"token":"\([^"]*\)".*/\1/')

curl -s localhost:3000/api/games
curl -s localhost:3000/api/avatar -H "Authorization: Bearer $TOKEN"
curl -s localhost:3000/api/account/standing -H "Authorization: Bearer $TOKEN"
```
## Scripting

The engine has its own scripting language, **Linear Script**, a Lua-style subset used by Studio, the
game server and the seeded games. Scripts drive gameplay by moving parts and reacting to events.

```lua
local platform = workspace:FindFirstChild("MoveA")
local t = 0

RunService.Heartbeat:Connect(function(dt)
    t = t + dt
    platform.Position = Vector3.new(math.sin(t) * 6, 5, 0)
end)

workspace.Lava.Touched:Connect(function(hit)
    hit:Teleport(workspace.SpawnPoint.Position)
end)
```

### The language

- `local`, assignment, `if`/`elseif`/`else`, `while`, `repeat ... until`, numeric `for`, `break`
- named and anonymous functions with closures
- tables (`{1, 2}`, `t.field`, `t[1]`), strings, `..` concatenation
- arithmetic, comparison and logic, and `--` comments
- builtins: `print`, `warn`, `type`, `tostring`, `tonumber`, `error`, and `math` (`sin`, `cos`,
  `abs`, `floor`, `ceil`, `sqrt`, `min`, `max`, `random`, `pi`)

### The world API

| Call | What it does |
| --- | --- |
| `workspace:FindFirstChild("Name")`, `workspace.Name` | Find a part |
| `workspace:CreatePart(name, position, size, color)` | Builds a part the world file never had: anchored, given a physics body, returned so the script can move it and listen to it. A world is still capped at 4096 parts, and the new part and its later changes reach clients as their own packets, because the join snapshot only describes the world as it was at join time |
| `part:Destroy()` | Removes a created part; Doors Hotel builds rooms this way and takes them away again |
| `Name`, `Position`, `Size`, `Color`, `Transparency`, `Anchored`, `CanCollide` | Part properties. A repaint is announced to clients too, because a colour is not a position and the movement update would never show it |
| `part:Teleport(vector)` | Moves a part |
| `part.Touched:Connect(function(hit) ... end)` | Touch events |
| `RunService.Heartbeat:Connect(function(dt) ... end)` | Per-tick logic |
| `Players:GetPlayers()`, `Players.PlayerCount` | The players in the game |
| `Players.PlayerAdded:Connect(function(player) ... end)` | A player joined, at the moment the server accepted the join; also fired once per player for whoever was already in the game when the script started |
| `Players.PlayerRemoving:Connect(function(player) ... end)` | A player left, at the moment the server dropped them; the player handed over still answers with the name and the score it had |
| `player.Name`, `player:Teleport(vector)`, `player:TakeDamage(amount)` | Player access; damage is applied by the server and answered with a death and respawn |
| `player.Score` | The one number the world keeps for a player: a script writes it, the server stores it, and every client draws it in its player list |
| `workspace:PlaySound(name[, position[, volume]])` | Plays `sounds/<name>.wav` at a place in the world when a position is given |
| `game:GetService(name)` | A service by name: the tree Studio's Explorer draws, and the names a script written against another sandbox already asks for |
| `Lighting.FogColor`, `Lighting.FogDensity` | The fog the world file set; writing it sends the new pair to every client in the game |
| `SoundService:Play(name[, position[, volume]])` | The same call as `workspace:PlaySound`, under the name the service tree gives it |
| `Vector3.new(x, y, z)` | A vector |

A round-based game is built from those two events rather than from polling. The server reports the
two moments it already knows - it accepted a join, it dropped a player - and the event fires inside
that call, on the tick it happened, so a round loop never has to compare the player list on
`Heartbeat` to notice somebody arrived. A script that starts in a session where people are already
playing gets one `PlayerAdded` per player for them, through the same call, which is what lets a
lobby count who is there without ticking. The same join reported twice is one join, and
`PlayerRemoving` hands over a player still answering with its name and the score it had: that
player is a name and a number, not a handle into the server's list, so it cannot dangle when the
list drops it.

`player.Score` is the one number the world keeps for a player. A script writes it, the server stores
it and sends the new value to every client in a `PLAYER_SCORE` frame written and read through one
header (`include/PlayerScores.h`), so the server's idea of the number and the player list's cannot
drift apart. The player list draws it twice: right-aligned as a
number, so a score that grows from 9 to 10 does not shift the column, and as a rail under the
player's name measured against the best score in the session, because a column of numbers has to be
read to say who is ahead and a length does not. A scoreboard is a script, with no HUD code. It is a
whole number between
-1000000 and 1000000, and a client never reports one - a score a client could set is a player who
always wins.

### The service tree

`game:GetService("Lighting")` is how a script reaches a service, and Studio's Explorer draws the
same list in the same order — the table is `include/WorldServices.h`, held once so the panel and the
language cannot disagree. Five of the fourteen hold something in this build:

| Service | What a script finds in it |
| --- | --- |
| `Workspace` | The world's parts: `FindFirstChild`, `CreatePart`, `GetChildren` |
| `Players` | `GetPlayers()`, `PlayerCount`, the `PlayerAdded` and `PlayerRemoving` events, and a player's name, position, teleport, damage and score |
| `RunService` | `Heartbeat` |
| `Lighting` | `FogColor` and `FogDensity`, which the world file sets and a script can change; a change goes to every client already in the game, because a client is handed the environment once, at its join |
| `SoundService` | `Play(name[, position[, volume]])`, which is `workspace:PlaySound` under the name the service tree gives it |

The rest — `MaterialService`, `ReplicatedFirst`, `ReplicatedStorage`, `ServerScriptService`,
`ServerStorage`, `StarterGui`, `StarterPack`, `StarterPlayer`, `Teams`, `TextChatService` — are
services that say what this build keeps instead of holding it: a part's material is a field on the
part, a client is handed the world as one snapshot, a world has one script and the server runs it,
the menus and the HUD are native code, and chat is native with its own rate limits. They are
objects rather than `nil`, so a script written against the familiar tree fails at the line that
asked, with the reason, instead of three lines later. `workspace` stays a global of its own as
well, because that is the name scripts actually type.

### Sound

A script makes a noise with `workspace:PlaySound("door")`, or with a `position` for one that comes
from somewhere in the world and an optional `volume` from 0 to 1. The server checks the name and
forwards it to every client, which mixes it and fades it by how far the player is from the position,
so a door down the corridor is a whisper and the one in front of you is not. A spatial sound is also
panned: the mixer runs a stereo output and puts the sound in the ear its direction is nearer, taken
from the way the view faces, so the door that opens behind the player is heard behind them. The pan
is equal power, so a car passing from one side to the other keeps its loudness instead of dipping in
the middle. A name whose file is not
in the sounds folder fails at the line that used it, with the list of what the build ships, rather
than becoming a sound that never comes.

Every sound is a file: `sounds/<name>.wav` beside the executables, or in the checkout's `sounds/`
when running a build out of `build/<preset>/`, which is looked for the same way a part texture is.
Ten ship with this repository, and they are the names the client and the bundled games use:
`footstep`, `jump`, `door`, `wardrobe`, `entity`, `death`, `lap`, `lava`, `chime` and `elevator`.
Sky Platformer uses the lava and the goal, Turbo Circuit the lap bell, and Doors Hotel the doors,
wardrobes, entity, deaths and the elevator. The client plays footsteps and jumps itself, because a
character's own feet should not wait for a round trip.

A sound is therefore the same kind of thing as a world or a script: replace the file with your own
recording and the game plays that instead, with no rebuild, and a game you publish brings its own
audio in the same folder. A name is letters, digits, `-` and `_`, up to 23 characters, with no
extension and no directory; a name travels in a fixed-size packet field, and the rule is also what
stops a script from reading a file somewhere else.

A WAV is read as 16-bit PCM, mono or stereo, at any sample rate: the bank averages the two channels
when there are two and resamples to the 22050 Hz the mixer runs at, so a file out of an ordinary
editor works as it is. 8- and 24-bit samples, a compressed format, more than two channels and
anything over a minute are refused with a message that says which, because the whole clip is held in
memory while it plays. A file is read once and kept for the life of the process. `sounds/example.wav`
is an extra 0.6-second tone, there as a template to copy for a sound of your own, and
`package-build.ps1` refuses to assemble a folder that is missing any of the ten.

### Scripts in Studio and on the server

Run a script against a world with
`Server.exe --world games/sky-platformer.world --script games/sky-platformer.rbx`.

Studio has a **Script** panel for loading, editing, saving, running and stopping scripts in a
VS Code-style editor with line numbers, syntax highlighting, undo and a cursor status bar; the
world view updates live while a script runs. Published starter games get their script copied next
to the world file and passed to the server with `--script`.

## Controls

### Client

| Input | Action |
| --- | --- |
| Right mouse (hold) | Look around |
| `W` `A` `S` `D` | Move |
| `Space` | Jump |
| `Shift` | Toggle shift lock: captures the mouse, keeps the character facing the camera, moves the view over the shoulder |
| `E` | Get into or out of the car when standing next to it. While driving, `W`/`S` are throttle and brake/reverse, `A`/`D` steer |
| `Esc` | In-game menu: the People, Settings, Report and Help tabs, plus Resume and Leave game; `Esc` again resumes |
| `F3` | Toggle the debug overlay |

The in-game menu stacks its pages down the left edge — People, Settings, Report, Help — and marks
the open one with a bar at the rail's edge rather than a strip across the top, so a page keeps the
whole width of the panel and the names read as a list to be scanned. **People** lists everyone in
the session with their avatar colours, the handle the account is found by, and a mark each to open
that profile on the site, report them or block them, with **Add friend** asking the website for the
friendship the same way its own pages do. **Copy invite link** above the list copies the game's
page, which is how a friend joins. **Settings** holds the controls and the interface switches,
**Report** sends the reason a player or the game was reported — it can name the account itself, not
only the target a row's flag filled in — and **Help** lists the keys in two columns. Resume and
Leave game stay at the bottom of every page. The same panel opens from the menu button in the
top-left corner of the in-game HUD, for a player who does not know the `Esc` key; the chat window
sits below that button.

The client opens on a loading screen rather than an empty frame. A saved sign-in is checked
against the website once that panel is on screen, and the answer decides which screen comes next:
the play menu, or the sign-in page with the reason in the chat log. A website that is not running
is one of those reasons, never a client that refuses to start.

**Browse games** in the player list shows public games straight from the website and joins them
without a browser. Settings holds shift lock, mouse sensitivity, invert mouse Y, field of view,
chat and player list toggles, the debug overlay, and a reset to defaults button.

### Studio

| Input | Action |
| --- | --- |
| Right mouse drag | Look around |
| `W` `A` `S` `D` | Move the camera |
| `E` / `Q` | Move the camera up / down |
| `Shift` | Faster camera movement |
| Left click | Select a part, or let go of a selection |
| `Ctrl+click` | Add a part to the selection, or take it out |
| `Ctrl+D` | Duplicate the selection |
| `Del` / `Backspace` | Delete the selection |
| `Ctrl+Z` | Undo the last edit |
| `Ctrl+Y` / `Ctrl+Shift+Z` | Redo |

The **Toolbox** adds parts and switches the move/rotate/scale tools and snapping. **Properties**
edits the selected part, including the surface material (plastic, smooth plastic, neon, metal,
wood, grass, concrete, brick) and an optional texture image from `textures/`, tiled across the part.
Four of those materials — wood, grass, concrete and brick — are drawn from an image of their own
(`textures/material-<name>.png`), so a wall of a different colour reuses the same file and a
different surface is a different file; see [Materials and surfaces](#materials-and-surfaces).
**Publish** signs in against the web server, saves the current world, and publishes it to the site
as a public or private game.

**Selecting** is not limited to one part. `Ctrl+click` in the world or in the Explorer adds a part
to the selection and clicking nothing lets the whole of it go; the last part picked is the one the
Properties panel edits, and the gizmo moves, turns and scales the selection about that part, so a
wall and its windows keep their arrangement. **Duplicate** (`Ctrl+D`) copies every selected part,
offset by the width of that part so a copy stands beside its original rather than inside it, keeps
the copies in the same folder, selects them, and copies a weld only when both of its ends were
copied. **Delete** (`Del`) raises a part's deleted flag rather than removing it from the list — the
world file, the game server and the script runtime all read that flag already — and takes whatever is
nested inside the part with it, so nothing is left parented to something that is gone. A deleted
part is skipped by drawing, by picking and by the server — and by the world file, which lists only
what is still there, so parents and welds are renumbered for the list that is written and a part
that was deleted does not come back on Load or Publish. Both edits are ordinary steps in the undo
history.

**Undo** and **Redo** — the Edit menu, the Toolbox buttons, or `Ctrl+Z` / `Ctrl+Y` — step through
the world as it stood at the end of each edit. A step is taken when an interaction finishes rather
than when a value changes, so dragging a part across the map is one step and typing a name is one
step, not one per frame or one per keystroke. A step keeps the whole world: positions, sizes,
colours, materials, textures and welds. A weld is held by part index rather than by pointer, so a
restored world never points at a part that no longer exists. The history keeps the last fifty steps
and is dropped when a different world is loaded, because a step taken in one world cannot be undone
into another.

### LinearCode, the source editor

`LinearCode` is the code editor for this repository, the way VS Code is the editor for its own
sources. It is not the Studio: Studio edits a world and runs a script, this edits the C++, shaders,
website and `.rbx` scripts that make up Linear itself, and saves them in place. Launch it from
the checkout (`LinearCode.exe` on Windows, `./LinearCode .` elsewhere), or name the folder to open, and
it walks that folder for source files. To switch folders while it runs, **File → Open folder...** has
a `Browse...` button that opens the folder picker Explorer uses -- the path can still be typed or
pasted instead, and `Open` decides either way.

It has a project tree on the left, an outline of the file in front on the right, tabs across the top
(a `*` marks unsaved work), the LINEARUI colour text editor Studio's Script panel uses in the middle,
and a status bar under it with the line and column, the language, the line count, whether the file
is saved and the branch of the checkout. C++ and headers are coloured as C++, `.glsl`, `.vert` and
`.frag` as GLSL, `.rbx` as Linear Script (a Lua-shaped language, so the Lua definition is the right
one), and anything the widget has no definition for opens as plain text with its real name in the
status bar instead of being coloured wrongly.

| Shortcut | Action |
| --- | --- |
| `Ctrl+P` | Quick open: type an abbreviation of a path (`cmain` finds `src/CodeMain.cpp`, not the files that merely contain those letters) and `Enter` opens the best match |
| `Ctrl+Shift+O` | Go to a symbol in the open file. The outline lists functions, classes, structs, enums and namespaces in C++ and GLSL, functions and handlers in Linear Script and JavaScript, rules in CSS, headings in Markdown and keys in JSON; declarations without a body are left out, and the outline is rebuilt only when the buffer changes |
| `Ctrl+F` | Find in the file in front, with match case and whole word, a `3 of 12` count and `Enter`/`Shift+Enter` or `F3`/`Shift+F3` to walk the matches |
| `Ctrl+H` | Adds the replace row: `Replace` takes one match, `Replace all` rewrites the buffer |
| `Ctrl+Shift+F` | Project search: a case-insensitive substring across the project, one row per matching line; clicking a row opens the file on that line |
| `Ctrl+G` | Go to a line |
| `Ctrl+/` | Comment or uncomment the line under the caret, with the marker the language uses (`//` or `--`) |
| `Ctrl+Space` | Suggest what fits the caret, ranked by what has been typed; after a `.` or `:` the list is the members of what stands before it |
| `F1` | The documentation page for the name under the caret, in a window that also holds every other page |
| `Ctrl+]` | Jump to the bracket pairing the one at the caret; brackets inside strings and comments are ignored |
| `Alt+Left`, `Alt+Right` | Walk back and forward through the places you jumped from |
| `Ctrl+Tab`, `Ctrl+Shift+Tab` | Switch tabs |
| `Ctrl+S`, `Ctrl+Shift+S` | Save the file in front / every open file |
| `Ctrl+R`, `Ctrl+W` | Reload from disk / close the tab |
| `Ctrl+B` | Make a release like the Windows workflow: configure, build, run the tests, package a new version into `dist\linear-windows-release` |

Undo, redo, cut, copy and paste belong to the text widget and work as usual; `Ctrl+Z` also takes
back a single replace and a comment toggle.

#### Building and committing from the editor

`Ctrl+B`, or **Build → Build release**, makes a release the way the Windows workflow does, in this
window: configure the preset if its folder has never been written, build it, run every `*Tests.exe`
the build produced, and then run `scripts/package-build.ps1 -Configuration Release`. The result is a
new version in `dist\linear-windows-release` -- the folder the workflow uploads as its artifact, with
`manifest.json` and `update.json` beside the executables. The packager stamps the moment it ran unless
it is given a version, so two runs never share a number and the newer one always wins in the updater.

Each step runs in turn and its output is appended to the log, so a build that takes minutes shows
progress instead of nothing, and a bar across the panel fills as the steps pass with the one that is
running written on it, and the compiler's lines stay readable while the tests and the packager
run after them. The heading counts what happened, every line that names a file becomes a row with its
severity, and clicking an error opens that file at the reported line and column; linker messages that
name no source stay plain text because there is nothing to open. **Cancel** stops the step that is
running and the ones after it. The command being run and the folder it runs in are printed above the
log, so anything can be repeated in a terminal without guessing.

The panel builds the checkout the open folder belongs to rather than the folder itself, because the
editor is normally started from `build\windows-release\Release` and that folder holds neither the
sources nor the tool: it walks up to the folder holding `LinearBuildPresets.json` and works there. A
checkout with no tool in `build/` gets more than an error: the panel says where it looked, that a
folder downloaded as a ZIP has never had a tool built in it, and the four bootstrap lines with a
button that copies them, instead of failing silently. `LINEARBUILD` points the editor at a tool
somewhere else.

The editor is one of the programs the checkout builds, and Windows will not replace a program that is
running, so the link step of `LinearCode.exe` itself cannot finish inside it. That one step is excused --
the release goes on to the tests and the packager, and the packaged editor is the copy that was
already there -- rather than failing a build that produced everything else. Close the editor and run
`build\linearbuild-tool\bin\linearbuild --build --preset windows-release` once to update the editor itself.

The left panel switches between the tree and **Source control**: the branch, every changed path with
the two letters git prints (`M ` staged, ` M` unstaged, `??` new), and one button that stages
everything and records it under the message in the box. It runs the same repository code `LinearGit`
does, so a commit made here is a commit git can read, and it signs with `LINEAR_GIT_NAME` and
`LINEAR_GIT_EMAIL` the way the command line does. A blank message, a clean checkout and a folder that is
not a repository are each answered in the status bar instead of being committed anyway.

#### Suggestions and documentation

Typing a name raises a list of what fits: the members of `workspace:` or `math.` after a dot, the
keywords of the language, the symbols this file declares, and the names the file already uses. A
prefix match ranks above a match in the middle, which ranks above an abbreviation, and the name
being typed is left out of its own list. `Up` and `Down` walk the suggestions, `Enter` or `Tab`
takes the highlighted one as a single edit (so one `Ctrl+Z` takes it back), `Escape` closes the
list, and `Ctrl+Space` asks for it without typing first.

Hovering a name shows how it is written and one sentence about what it does. Hovering a file in the
tree or a tab shows what that file says it does, taken from the comment it opens with. Either
tooltip has a button that opens the whole page.

`F1` opens the documentation window on whatever the caret is on, and the window reaches every page
there is: the Linear Script API this build actually implements (`print`, `warn`, `math`,
`workspace:FindFirstChild`, `Vector3.new` and the rest of what the interpreter and the world runtime
install), the keywords and built-ins of every other language the editor colours, the symbols the
open file declares, the page for the file itself, and the editor's own pages for its project tree,
find and replace, outline, suggestions and this documentation. The filter box matches names by
abbreviation, and the related pages at the bottom of each one are links.

Those pages are built from the code instead of being kept beside it, which is why hovering a
function in this repository shows the comment already written above it: a symbol's documentation
cannot drift from the symbol it documents. A name the reference and the file both know -- a
keyword, say -- is described by the reference, which is the only place that knows what it means.

 The View menu sets the tab width (2, 4 or 8), shows
whitespace, switches to the light palette and hides the outline panel; the change applies to
already open files too. Closing a tab with unsaved changes asks whether to save it first.

A file that changes on disk while it is open is picked up on its own when the buffer has no edits.
When it does have edits the editor leaves them alone and shows a warning row with a choice between
reloading from disk and keeping what is in the buffer, instead of overwriting either side.

Line endings are preserved: a file is shown with plain newlines but saved back with the CRLF or LF
it arrived with, because this repository is not uniform (the anti-cheat sources are CRLF) and an
editor that rewrote every line would bury a one-line fix in a whole-file diff. Build trees, `.git`,
`node_modules`, vendored dependencies and the packaged `GameRelease` folder are left out of the
tree, images and models are never offered, and a file with a NUL byte or one larger than 4 MB is
refused with the reason in the status bar rather than opened.

In the Windows package, double-click `LinearCode.exe`: it opens the folder it was started in (the
shaders, website and example games); the C++ sources are not in that package, so for those run it
from a checkout, where it opens the clone, or pass another folder's path.

## AI Trainer

`AiTrainer` learns to play a published game without opening a window. It signs in to the site with
a developer token, the site names the map and the course, and the trainer loads the same
`Character` and `PhysicsWorld` the game runs, so walk speed, jumping and falling behave exactly as
they do in game. The policy itself is a plain table of weights, improved with the cross-entropy
method.

Before the first run, sign in to the site and open `/developers`. Create an AI token there (it is
shown once; only its hash is stored) and tick **AI compatible** on the game the trainer should
play. A game its owner has not marked is refused for every token, including the owner's own. The
two starter games the trainer is meant for, Turbo Circuit and Doors Hotel, are switched on when a
fresh install seeds them. `WebApp.exe` has to be running, and `--site` points the trainer at it
when it is not on `http://127.0.0.1:3000`.

```
AiTrainer --token linearai_... --game 4 --generations 60
AiTrainer --token linearai_... --game 4 --replay
AiTrainer --token linearai_... --game 4 --replay --watch
AiTrainer --token linearai_... --game 4 --gui --agents 4
AiTrainer --token linearai_... --game 4 --play --port 7777
```

A game's AI course is one of two, set beside the switch in the portal:

- **Walk to a part** trains the policy to reach the part named in the goal box, or the part
  furthest from the spawn when that is empty. Turbo Circuit is this course with the goal
  `FinishLine`.
- **Doors hotel to door 100** builds the hundred-door hotel the Doors script generates, from the
  same seed and the same measurements, and trains the run through all hundred doors to the
  elevator. The hotel lives in the script rather than in the `.world` file, so the trainer builds
  it instead of loading it. Progress is the door count, printed each generation as
  `doors 43/100`. The door pads and the wardrobe are not simulated: the trainer learns the walk,
  not the key presses.

The policy sees eight numbers (direction to the checkpoint it is walking to on X and Z, distance,
height above the spawn, a bias, and how far each of three feeler rays reaches before it hits a
wall on `-Z`, `-X` and `+X`) and picks one of six actions (forward, backward, left, right, jump,
idle) on fixed world axes, where forward is `-Z`. Reward is progress toward that checkpoint, a
bonus for every door and for the elevator, and a penalty for falling off the map.

The trained weights are written to `models/doors-hotel.policy` for a doors game, or
`models/<world>.policy` for a map game, as plain text with one row per action and a `course`
line, unless `--out` says otherwise. `--replay` loads that file and runs one episode, exiting 0
only if the goal was reached, which makes it usable as a check. The hotel's default budget is
16,000 steps because its corridor is nearly 3,000 studs long, and `--steps` overrides either
default. Training is CPU only and needs no GPU.

`--watch` draws the episode as a top-down map in the terminal while it happens: `@` is the
character, `G` the goal, `S` the spawn, `.` the path already walked, `#` a wall and `_` floor. It
works with `--replay`, and during training it shows the best policy once training finishes. The
view uses ANSI colours and cursor control, so run it in a terminal rather than piping it to a file.
Parts are drawn from their axis-aligned size, so a rotated part covers a little more than it really
does.

`--gui` opens a window instead of a terminal map: the course from above, one rectangle per part,
with the roof left off so the inside of a building shows. A part is taken off the picture when its
underside sits above the roof cut, so a ceiling disappears and the walls below it stay; the
window's **Roof cut** slider moves that height, and **Hide roof** turns the rule off to compare.
Each agent is a dot in its own colour with a trail of where it has been and a line to the
checkpoint it is walking towards, and the header counts its doors. `--agents 4` walks four policies
in the same world at once, which also settles four candidates per generation headless. Closing the
window ends training and saves the best policy found so far, so it is safe to stop and look. The
window takes its colours from the shared palette in `include/UiTheme.h`, like every other window
here.

`--play` puts the trained policy on the game server itself: the trainer joins a running
`Server.exe` as a guest, walks the same world with the same observations, and sends one position
packet per simulated step, so the run is the game's rather than this process's copy of it. Other
players in that game see the AI walk the course, and the server's movement guard checks its steps
like any player's, correcting it if it claims a speed a character cannot reach. `--server` and
`--port` name the server (default `127.0.0.1:7777`), `--name` is the name it joins under, and
`--gui` still opens the window so the same run can be watched from above. It plays the policy in
`--out`, so train or `--replay` first; the server has to be running the same game and be built
from the same source, or the handshake refuses the join with a reason in chat.

A live run starts by asking the server where it thinks the player stands, because the server
places a joining player at the world's `SpawnLocation` and measures every later step from there;
when that is not the course's own start it says so once and walks from the server's position. The
summary counts the steps the server refused to believe. A run that is corrected sixty steps in a
row stops and says the two sides are running different worlds, and a run whose AI the server
reports dead stops too, because the server drops a dead player's movement rather than arguing
about it.

## Repository layout

```
LinearBuildLists.txt      C++ build configuration, in LinearBuild's dialect
LinearBuildPresets.json   Visual Studio Release preset (windows-release)
linearbuild/              LinearBuild itself: the vendored build tool's source
include/                C++ headers
src/                    Client, Server, Studio, rendering, physics, auth, web app, world loading
                        (the simulation the four game programs share is built into
                        LinearGame.dll; see include/LinearGameApi.h)
tests/                  C++ protocol, moderation and web tests
shaders/                OpenGL shaders used by Client and Studio
textures/               Part images a world can name, and the material surfaces in material-*.png
sounds/                 Every sound by name: the ten the build ships, and any a game adds
games/                  The bundled worlds and their .rbx scripts
web/                    Public pages, starter worlds, published worlds, game-server logs
web/host/               The LinearHosts control panel page (served by LinearHosts.exe)
web/hub/                The repository browser's stylesheet (LinearHub.exe, and WebApp's /hub)
ServerWorld.world       Default world file
server.conf             Settings ServerSetup.exe writes (this machine only, never committed)
scripts/                package-build.ps1 and other tooling
GameRelease/            Existing release asset folders (do not commit generated binaries here)
linearwin/ … lineargl/      The eight renamed vendored libraries (see Credits)
LinearAntiCheat/          The vendored anti-cheat library (Windows only, AGPL v3)
AGENTS.md               How to work in this repository: build, rules, conventions
SECURITY.md             Security model, known limitations, how to report a problem
```

## LinearBuild and vendored dependencies

The project's own C++ compiler is gone: `LinearCC` (`src/Cxx*.cpp`, `include/CxxCompiler.h`, its test
suite and `examples/linearcc/`) has been removed and replaced by LinearBuild — the CMake source tree,
rebranded and vendored as a plain directory.

```bash
git clone --depth 1 https://github.com/Kitware/CMake.git linearbuild
rm -rf linearbuild/.git
```

The directory, the vendored README and every identifier inside it carry the LinearBuild name: the
command is `linearbuild`, build files are `LinearBuildLists.txt`, modules end in `.linearbuild`,
variables are `LINEARBUILD_*`, and the module directory for Fortran interface checks is
`LinearBuildAddFortranSubdirectory`. The one place the upstream name survives is
`linearbuild/Licenses/`, because the BSD 3-clause terms require the copyright notice and disclaimer
to travel with the source. Removing its `.git` is what lets the outer repository track the files
instead of carrying a nested repository.

What is kept is the source that matters: `Source/`, `Modules/`, `Utilities/`, `bootstrap`, the
top-level build scripts and the licences. What was pruned, because none of it is read here:

- `Tests/` — the build tool's own test suite, 25,000 files and 113 MB of a 183 MB tree
- `Help/` — the reStructuredText sources the manual is generated from
- `Auxiliary/`, `Packaging/` — editor autocompletion data and packaging templates
- `.github/`, `.gitlab/`, `.gitlab-ci.yml`, `.devcontainer/` and the dotfile tooling config

So this is a source snapshot to read, not a tree that configures and builds as upstream CMake:
`add_subdirectory(Tests)` and the manual both expect the pruned directories back. CI and the build
instructions here use `linearbuild/bootstrap`, and the root build file does not add it as a
subdirectory. See [LINEARBUILD.md](LINEARBUILD.md) for what it is for, what was pruned and the renamed
commands. Commit `62b91b06` still has the complete tree if any of it has to come back.

The libraries the game links are vendored the same way, each in its own tree beside `linearbuild/`
rather than in a third-party folder: cloned at the pinned
commits, `.git` removed, every build file converted to this dialect, and every identifier renamed
into this project's scheme — one tree each for `linearwin`, `linearmath`, `linearui`, `lineargizmo`,
`lineartextedit`, `linearphysics`, `linearstb` and `lineargl`. Which upstream project each one came from,
and its licence file, is in [Credits](#credits). Configuring therefore downloads nothing
and needs no compatibility mode; `linearbuild/Source/cmLinearBuildCompat.h` remains only as a fallback
for code that has not been converted.

## CI and prebuilt packages

The `Build` workflow runs on every push: one Windows job with MSVC (its build tool is bootstrapped
with MinGW) configures, builds and runs the test suite, then packages the Release build into a folder
you can unzip and run. The tool is cached against the contents of `linearbuild/` (plus a token bumped
when the bootstrap flags change), so a run whose compiler sources are unchanged reuses the tool an
earlier run built - its executable and the `Modules` tree it reads at startup - instead of
bootstrapping one. The cache is written as soon as the tool is built rather than when the job ends,
so a run that goes on to fail a test or a compile still leaves the tool behind: the point of
caching it is the ten minutes after a failure, which is when the next run would pay for it again.
Open the latest run under **Actions** and download `linear-windows-release`.

```
linear-windows-release/
  WebApp.exe  Server.exe  Client.exe  Studio.exe  LinearCode.exe
  web/public/  web/seed-worlds/
  shaders/  textures/  sounds/  ServerWorld.world  face*.png  face_hex.txt
  LinearUpdater.exe  LinearSetup.exe  ServerSetup.exe  AiTrainer.exe  LinearHosts.exe  LinearProxy.exe
  LinearGit.exe  LinearHub.exe  LinearCert.exe  LinearGuard.exe  LinearDocs.exe
  LinearGame.dll
  update.json  manifest.json
  docs/  certs/linear-codesign.cer
  README.txt
```

The same folder can be produced locally with `./scripts/package-build.ps1 -Configuration Release`
after building that configuration. Add `-Publish` and it is copied into `web/public/updates` as
well, which is where a `WebApp.exe` started from this checkout hands it out; the published folder is
`/dist` output for the website, so it is ignored by git and left out of the site inside the next
package.

## Multi-game local hosting

The website stores published `.world` files under `web/game-worlds` by default, along with any
`.rbx` script that belongs to the game. When a signed-in user presses Play on a game page, the web
backend finds an open local port, starts
`Server.exe --port <port> --world <published-world> --script <published-script> --web <site-url>`,
and can launch
`Client.exe --server <host> --port <port> --web <site-url> --token <jwt> --connect` when
`CLIENT_EXECUTABLE_PATH` points to a built Player. That launch only happens when the request comes
from the machine running the site: a player browsing from anywhere else gets the same server, port
and command in the answer and opens the client on their own computer, because starting windows on
the host is not something a remote caller should be able to ask for.

The command shown on the game page leaves `--token` out, because it is rendered on the page and
copied into a shell: the token is a session credential and does not belong in a string a
screenshot or another program can read. The client the site starts itself still receives it on
its own command line, and a client started by hand signs in through the site.

Play waits for the server to own its port before launching the client, and each game server writes
its output to `web/game-server-logs/game-server-<port>.log`. When a server dies during startup — for
example because its port is still held by a leftover `Server.exe` — the game page shows that output
and the log path instead of a bare connection error.

## Git: LinearGit and LinearHub

The tree carries its own git implementation and a browser over it, both C++ and both with no
git library underneath: `LinearGit.exe` and `LinearHub.exe`.

`LinearGit` writes the format git defines — loose objects as zlib streams with a
`<type> <size>\0<payload>` header, the version 2 index with its trailing digest, nested trees
sorted the way git sorts them, refs, `HEAD` and the reflog — so `git fsck`, `git log`,
`git status` and `git ls-files` read a repository it wrote, and it reads one git wrote.
`GitTests` pins that down with the object names git computes for a fixed pair of files, so a
change that breaks interoperability fails the build rather than producing a repository only
this program can read. The compression is its own inflater over stored deflate streams:
there is no zlib dependency, and a real deflate stream written by Python's zlib is in the
test as proof the reader handles input it did not produce.

```powershell
LinearGit.exe init .
LinearGit.exe add .
LinearGit.exe commit -m "first import"
LinearGit.exe status
LinearGit.exe log -n 5
LinearGit.exe branch feature
LinearGit.exe show HEAD:README.md
```

The author on a commit comes from `LINEAR_GIT_NAME` and `LINEAR_GIT_EMAIL` (defaults `Linear Git`
and `git@linear.local`). The commands are init, status, add, commit, log, branch and show.
There is no merge, rebase, remote, pack file or `.gitignore` support, so `add .` stages what
is on disk and a repository that `git gc` has packed has to be unpacked with
`git unpack-objects` before this reads it.

`LinearHub.exe` serves the repository on <http://127.0.0.1:3100>: the files at `HEAD` folder by
folder, a file page with line numbers, the commit history, a page per commit with the paths
it changed, and an issues list that a plain HTML form adds to. The pages are built as strings
in `HubViews`, which is why the escaping and the links are tested without a browser, and they
carry no JavaScript at all — the browser is sent
`Content-Security-Policy: default-src 'none'; style-src 'self'; form-action 'self'`. Issues
are kept in `hub-issues.json` in the `.git` folder: they belong to the hub, not to the
repository, so they are never part of a commit.

```powershell
LinearGit.exe init .          # once, in the folder to browse
LinearHub.exe                 # then open http://127.0.0.1:3100
LinearHub.exe --repo .. --port 8080 --host 0.0.0.0
```

The same pages are served by `WebApp.exe` under `/hub`, so a machine that is already running the site
does not need a second program: `/hub`, `/hub/tree/...`, `/hub/blob/...`, `/hub/commits`,
`/hub/commit/<id>`, `/hub/issues` and `/hub/issues/new`. Both hosts run the same `HubSite`, and every
link inside a page carries the prefix it is mounted at, so the pages read the same either way.

`/hub` answers this machine only. The pages are the source tree and its history, and `LinearHub` has
never had accounts, so the site applies the rule it can keep: a request that did not arrive over
loopback gets `403`, and a request that came through the reverse proxy counts as local only when the
address it forwards is this machine too. Nothing in the site links to the page, because it is not a
feature of the site: the console prints `Repository browser: http://localhost:3000/hub` at start-up
when a repository is open, and that is how it is found. WebApp reads the checkout it was started from, and `LINEAR_HUB_REPO` points it at
another repository. A packaged install has no `.git` beside it, so `/hub` answers with a page saying
no repository is open rather than failing the server.

## Known limitations

- This is a prototype and should be treated as local-only.
- The driving game's car is a kinematic arcade body: it accelerates, brakes, coasts, steers and
  stops at collidable parts. The driver's client runs the same integration and the same obstacle
  boxes ahead of the server's next packet, so the controls answer at once and each packet pulls the
  car back into line; a disagreement larger than six studs is treated as the server being right and
  the car jumps to it - which is what a wall, a scripted teleport or a client that fell behind
  looks like. Collision uses the axis-aligned box around a rotated part, so a diagonal wall blocks
  a little more ground than it looks like it does.
- Sound is stereo, panned left and right by where a sound is against the view, but not placed in
  three dimensions: there is no elevation, no reverb and no occlusion, so a sound behind a wall
  arrives as clearly as one in the open. There is no volume control beyond the system mixer. Every
  sound, the ten the build ships included, is a WAV in `sounds/`; only 16-bit PCM at no more than a
  minute is read.
- The HTTP client is HTTP/1.1: `http://` goes straight down the socket, `https://` goes through
  Windows' own SChannel (TLS 1.2, the certificate validated against the machine's trust store and
  the typed host name). It reads chunked bodies and inflates gzip ones (it asks for gzip, and
  `inflateGzip` in `src/GitZlib.cpp` decodes them with the same deflate reader the repository uses);
  a body in an encoding it did not ask for is handed to the caller untouched rather than
  half-decoded, and the size limit applies to the inflated body a caller receives. It has no
  HTTP/2, proxy or cookie support.
- The binary protocol depends on matching C++ struct layouts, so Client and Server must be built
  from the same source. The handshake carries a protocol revision and a layout signature derived
  from the packet sizes; a mismatched pair refuses the join and prints which build to rebuild
  instead of misreading packets.
- The web service keeps its data in a JSON file and sessions in browser storage; it is not hardened
  for internet deployment. Every response carries `X-Content-Type-Options: nosniff`,
  `X-Frame-Options: DENY`, `Referrer-Policy: same-origin` and a strict `Content-Security-Policy`,
  but that is baseline browser hygiene, not a security review.
- Account recovery depends on a recovery code the player saved, not on email, and presence is "an
  authenticated request in the last two minutes" rather than a game-server connection. A block
  reaches the join (see [Blocks, reports and presence](#blocks-reports-and-presence)); a report still
  stops at the website, so it is a note for staff and not something the game server acts on, and a
  player already in a game is not removed when someone blocks them mid-match.
- Machine bans raise the cost of returning, not the possibility: the client sends a hash, and a
  modified client can send any hash it likes (see
  [Bans follow the machine](#bans-follow-the-machine)).
- The client is split by concern: `src/Client.cpp` (startup, argument handling, main loop),
  `src/ClientNet.cpp` (game socket, reliable session, joining and leaving) and `src/ClientUi.cpp`
  (menus, HUD, chat, settings), sharing state through `src/ClientShared.h`. The remaining files
  could be split further.
- The C++ build and test suite are verified with the vendored LinearBuild using Ninja and MinGW GCC,
  and the game links with MSVC in CI. Client, Server and Studio runtime behavior still need manual
  testing on a graphics-capable desktop.

## Troubleshooting

| Symptom | Fix |
| --- | --- |
| `linearbuild is not recognized` | Bootstrap the vendored tool first (see [Building](#building)) |
| `cl not found` | Run from a Visual Studio Developer shell, or install the C++ workload |
| `JWT_SECRET must be set` | Set a strong secret in production, or use development mode locally |
| Client login fails | Start the web backend first and confirm <http://localhost:3000> is reachable |
| Client cannot connect | Start `Server.exe`, allow firewall access, and connect to `127.0.0.1` for local testing |
| Play says the game server did not start | Read `web/game-server-logs/game-server-<port>.log`, which the error also quotes; a leftover `Server.exe` holding the port is the usual cause |
| SmartScreen still warns after `LinearCert.exe install` | Expected: the certificate settles the publisher, not the reputation. Clear the mark of the web (`Get-ChildItem -Recurse | Unblock-File`), or press *More info → Run anyway* — see [Signing the release](#signing-the-release) |

## Signing the release

Every executable is Authenticode-signed when the package is assembled, with a certificate the
packaging script makes for itself the first time it runs. There is nothing to prepare: no key
file to generate, no password to set, no secret to add.

```powershell
./scripts/package-build.ps1 -Configuration Release
```

That one command now makes `certs/linear-codesign.pfx` (the private key, local to the machine
that builds and ignored by git) and `certs/linear-codesign.cer` (the public half) when they are
missing, copies the `.cer` into the package, and signs every `.exe` in it with SHA-256 and a
timestamp. `-NoCodeSign` skips all of it and leaves an unsigned folder, which Windows shows as
an unknown publisher.

The signature is what lets Windows, SmartScreen and an antivirus check who published a file and
that nobody edited it afterwards. Windows only accepts it on a machine that has the certificate,
so the package carries it and one program installs it:

```powershell
./dist/linear-windows-release/LinearCert.exe                   # window: trust it, or remove it
./dist/linear-windows-release/LinearCert.exe --machine         # window: every account, elevated
./dist/linear-windows-release/LinearCert.exe install           # your account, no admin needed
./dist/linear-windows-release/LinearCert.exe install --machine # every account, elevated
./dist/linear-windows-release/LinearCert.exe status            # does this machine trust it?
./dist/linear-windows-release/LinearCert.exe uninstall         # take it out again
```

Started with no arguments — a double-click in Explorer — it opens a window instead of a console.
The window reads the trust stores and offers the one action that changes what it finds: *Trust
it* when this machine has never seen the certificate, *Stop trusting it* when it is already
trusted, so removing it is a button rather than a command you have to know. `--machine` on its
own opens that window over the machine stores, the run that needs the elevated prompt; a command
word or `--file` is a script and keeps the console, which `--ui` and `--no-ui` override in either
direction. A machine that cannot make a window — a build agent, a session with no desktop —
falls back to the console, which keeps its own window open until Enter so nothing it printed is
lost.

If Explorer refuses to start it with a dialog titled with the program's path that says *A
referral was returned from the server*, that is the shell's security check on a file that
arrived from the internet rather than anything the program did: Explorer asks SmartScreen and
validates the publisher of every `.exe` carrying the mark of the web, and a certificate this
machine does not trust yet is exactly what it is judging before `LinearCert` has been able to
install it. Clear the mark once for the folder, which takes the shell's checks out of the
picture, or start it from a shell, which does not go through them at all:

```powershell
cd ./dist/linear-windows-release
Get-ChildItem -Recurse | Unblock-File
./LinearCert.exe
```

Pressing *Trust it* — or running `install` — writes the `certs\linear-codesign.cer` that ships
beside the program into `ROOT` and `TrustedPublisher`, and `--file <path>` picks a different
certificate. After that, starting a program from that folder
stops producing "unknown publisher", and `Get-AuthenticodeSignature Client.exe` reports `Valid`.

The key never leaves the machine that built the package, which is the point: a release signed
with a key in the repository would prove nothing. The flip side is that a package built
somewhere else carries a different certificate, so the machines that run it install that
package's certificate — the `.cer` and `LinearCert.exe` are always a matched pair inside one
download. Signing and certificate making can still be run on their own:

```powershell
./scripts/sign-binaries.ps1 -Folder <folder>     # sign an existing folder with the same key
./scripts/make-certificate.ps1 -Force            # replace the key (breaks trust for old builds)
```

Two limits worth knowing, because the second one is where people get stuck. The certificate is
self-signed, so it only helps where it has been installed: Windows elsewhere still sees an
unknown publisher.

The other limit is that installing it fixes the *publisher* question and not the SmartScreen
page. With the certificate trusted, `Get-AuthenticodeSignature` reads `Valid` and Windows knows
who signed the file — but the blue *Windows protected your PC* page is a separate reputation
check that SmartScreen makes against Microsoft's servers, where a freshly downloaded `.exe`
starts at zero no matter how the machine it runs on is configured. A self-signed certificate has
no reputation there and never accumulates one, so that page keeps appearing for as long as the
file carries the mark of the web: Explorer runs the check because the file arrived from the
internet, not because it distrusts this certificate. Clearing the mark, as above
(`Get-ChildItem -Recurse | Unblock-File`), takes Explorer's checks out of the picture for good,
and *More info → Run anyway* dismisses the page once without changing anything. Only a
certificate from a recognised authority — in practice an EV token, and even then only after
reputation builds — answers SmartScreen by itself, and that is a purchase rather than a script.

## Contributing and licence

Bug reports and pull requests are welcome. [CONTRIBUTING.md](CONTRIBUTING.md) has the build
and test commands and the rules a change has to follow, and
[CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) says how people are expected to behave here. A
security problem goes through [SECURITY.md](SECURITY.md), never a public issue.

The project is licensed under the GNU Affero General Public License v3. [LICENSE](LICENSE)
explains why that licence and not a permissive one - `Client.exe` statically links the AGPL
anti-cheat - and lists the terms the vendored trees keep.

## Credits

- **LinearAntiCheat** is a renamed fork of
  [UltimateAntiCheat](https://github.com/AlSch092/UltimateAntiCheat), GNU AGPL v3; the terms
  travel in `LinearAntiCheat/LICENSE`.
- **LinearBuild** is a renamed, pruned snapshot of [CMake](https://github.com/Kitware/CMake), BSD
  3-clause, with attribution kept in `linearbuild/Licenses/`.
- The eight library trees at the top of the repository are renamed copies of open-source projects,
  vendored at the pinned upstream commit and renamed into this project's scheme. The code is
  upstream's, the names are this project's, and the licences travel with it:
  - `linearwin` — GLFW (zlib), `linearwin/LICENSE.md`
  - `linearmath` — OpenGL Mathematics (Happy Bunny or MIT), `linearmath/copying.txt`
  - `linearui` — Dear ImGui (MIT), `linearui/LICENSE.txt`
  - `lineargizmo` — ImGuizmo (MIT), `lineargizmo/LICENSE`
  - `lineartextedit` — ImGuiColorTextEdit (MIT), `lineartextedit/LICENSE`
  - `linearphysics` — ReactPhysics3D (zlib), `linearphysics/LICENSE`
  - `linearstb` — stb (MIT or public domain), `linearstb/LICENSE`
  - `lineargl` — the generated glad OpenGL loader; that tree carries no separate licence file
