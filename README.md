# Chiron

[![CI](https://github.com/leepaulmann/chiron/actions/workflows/ci.yml/badge.svg)](https://github.com/leepaulmann/chiron/actions/workflows/ci.yml)

Chiron runs *Sid Meier's Alpha Centauri* and *Alien Crossfire* natively on
Linux, without Wine, using **your own purchased copy** of the game.

Chiron contains no game code or data. It loads the original `terranx.exe`
from your installation, provides its own implementation of the Windows
functions the game uses, and over time replaces the game's own code with
open reimplementations.

> Chiron is an unofficial fan project and is not affiliated with Firaxis
> Games, Electronic Arts or GOG.

## Your copy of the game

Chiron only runs executables it recognises from a purchased release. It
checks the SHA-256 of `terranx.exe` at start-up:

| Release | sha256 of `terranx.exe` |
|---|---|
| Alien Crossfire 2.0, GOG *Planetary Pack* | `01901cbf7196b0c5d0df9540a029520f5df8fd9a6b343deef8b5663872805fcf` |

Chiron never copies or distributes game files, and this repository must
never contain them.

## Setting up

Tell Chiron once where your copy of the game is:

```sh
chiron --setup "/path/to/Sid Meier's Alpha Centauri Planetary Pack"
chiron --setup ~/Games/gog/alpha-centauri      # a folder above it, such as a Wine prefix
chiron --setup setup_sid_meiers_alpha_centauri_2.0.2.23.exe   # GOG offline installer
```

A folder is searched for `terranx.exe`. An installer is unpacked with
[innoextract](https://constexpr.org/innoextract/) into
`~/.local/share/chiron/game`. Either way the game folder is remembered in
`~/.config/chiron/chiron.conf`. Without a setup, Chiron looks in
`~/.local/share/chiron/game` and then in the usual places for GOG games
(`~/Games`, `~/GOG Games`, `~/.wine`, `~/Downloads`) and remembers what it
finds.

Chiron never writes to the game folder. Saves, the game's settings
(`Alpha Centauri.ini`) and its temporary files go to
`~/.local/share/chiron/user`, which the game sees layered over its own
folder: a file there takes the place of the game folder's copy. Saves that
are already in the game folder stay visible to the game.

## Building

The game is 32-bit x86 code, so Chiron is built as a 32-bit Linux program.
The Nix flake provides the toolchain:

```sh
nix develop
cmake -S . -B build -G Ninja
ninja -C build
ctest --test-dir build      # loader tests; no game files needed
```

## Running

```sh
./build/chiron              # the game set up with --setup, or found
./build/chiron --game DIR   # another game folder, for this run only
./build/chiron --user DIR   # another folder for saves and settings
./build/chiron --fullscreen # fill the screen (--windowed for a window)
./build/chiron --trace      # log every Windows call the game makes
```

**Alt+Enter** switches between fullscreen and a window at any time. Chiron
remembers the window's size and whether it was fullscreen for the next run
(in `~/.local/state/chiron/window`); on X11 it also remembers its place and
whether it was maximised, which Wayland leaves to the compositor.

## Settings

Settings to keep go in `~/.config/chiron/chiron.conf`, one `key = value` a
line; lines starting with `#` are comments. All are optional:

| Key | Values | Default | For one run |
|---|---|---|---|
| `game` | the game's folder (`--setup` writes it) | found | `--game` |
| `screen` | the screen size the game sees, such as `1920x1080` | `1024x768` | `--screen` |
| `fullscreen` | `yes` or `no` | as you left it | `--fullscreen`, `--windowed` |
| `volume` | `0` to `100` | `100` | `--volume` |
| `scale` | `crisp`, `sharp`, `nearest`, `smooth` or `lanczos` | `crisp` | `CHIRON_SCALE` |
| `sharpen` | `0` to `2`, for `lanczos` | `0.5` | `CHIRON_SHARPEN` |
| `text_hires` | `yes` or `no` | `yes` | `CHIRON_TEXT_HIRES` |
| `text_aa` | `yes` or `no` (`yes` turns `text_hires` off) | `no` | `CHIRON_TEXT_AA` |
| `terrain_hires` | `no`, `2`, `3` or `4` | `2` | `CHIRON_TERRAIN_HIRES` |

An option or environment variable given for one run wins over the file.
[The picture](#the-picture) says what the display settings do. Test runs
(`CHIRON_SCRIPT`, `CHIRON_SOAK`, `CHIRON_MUTE` or `CHIRON_FIXED_TIME`) use
only `game` from the file and don't remember the window, so that they come
out the same on every machine.

## Status

The single-player game is playable from the main menu to the end of a game,
with saves, sound effects, music, voice-overs and movies. Nearly all of the
game's own code (99% by `tools/coverage.py`'s estimate) has been replaced by
Chiron's reimplementations; the original executable is still needed, for its
data and the little that is left. Everything is drawn by Chiron's own GDI
and DirectDraw into an SDL window.

Not there yet: network multiplayer (Chiron has no DirectPlay, so only the
game's hotseat and e-mail modes can be chosen, and those are little tested).

Wide screens work: with `screen = 1920x1080`, say, the map fills the screen
round the control panel and shows more of the planet, and the game's other
screens, which were drawn for 1024x768, open in the middle at their own size.
The rules are the same at any size. The main screens have been looked through
at 1920x1080, but only 1024x768 and 800x600 are compared with the original
pixel by pixel.

## The picture

`CHIRON_SCALE` picks how the picture is
stretched to the window: `crisp` (the default) enlarges it with crisp pixels
by the smallest whole number that reaches the window and then smoothly
shrinks it to fit (shrinking a little blurs less than stretching, so edges
stay crisp at sizes such as 1024x768 on a 4K screen), `sharp` enlarges it by
the largest whole number that fits and then smoothly stretches the rest of
the way, `nearest` keeps hard pixel edges throughout (at fractional sizes
some pixels come out wider than others), `smooth` is a single smooth
stretch, and `lanczos` enlarges it with a Lanczos filter and a little
sharpening, which smooths away the steps between the game's pixels on the
map and its units without going soft (`CHIRON_SHARPEN`, 0 to 2, sets the
sharpening; the default is 0.5). Lanczos runs on the CPU over a few threads,
redrawing only what changed: about 4 ms for a whole new 4K frame.
`CHIRON_TEXT_AA=1` smooths the game's text: glyphs are drawn with grey levels
and each edge pixel takes the nearest palette colour to the blend, in the
same place and width as the plain text (which is what Windows drew in the
game's 256-colour mode). It turns the high-resolution text below off.

The game's text is drawn again at the window's own resolution, over the
enlarged picture, whenever the window is larger than the game's screen
(`CHIRON_TEXT_HIRES=0` turns this off and shows the game's own pixel text
enlarged with the rest). It covers the bottom
panels, popups and tutorial notes, the title menu and its dialogs, the base
screen and production picker, map labels, menus, the message ticker and
message list, the Datalinks, design workshop, social engineering, the
diplomacy screens, the Council, the reports, preferences, the load and save
box and the Hall of Fame. It changes only what the window shows, not what the
game draws or what snapshots capture. Text that Chiron cannot be sure of keeps
its usual look: where something is drawn across it (the map cursor over a base
name, a part's picture over its label), where a highlight inverts it (the
selected name in the load and save box), and the scrolling credits, whose
letters are a tint of the picture behind them rather than a colour.
`CHIRON_TEXT_HIRES_STATS=1` prints what it costs; `2` also lists what was
redrawn and what was not, and why; `3` also draws the redrawn text in magenta.

`CHIRON_TERRAIN_HIRES=2` (the default; 3 or 4 for more, 0 turns it off) draws the map's terrain at
twice the game's resolution: each terrain polygon is drawn a second time onto
a copy of its picture at that size, so the textures' finer detail shows
(water, coastlines, rivers, ground), much as the game's own largest zoom shows
it. The units' 3D models are rendered a second time at that size too (on the
map, and in the design workshop and other screens that show them), so they
come out with their full detail. Bases, labels and everything else keep their
own pixels. Like the
text it changes only what the window shows. `CHIRON_TERRAIN_HIRES_STATS=1`
prints what it costs (about 1 ms a frame); `3` tints everything not taken
from the terrain layer magenta.
To look at the enlarged picture itself, `CHIRON_OUTPUT_SNAPSHOT=file.bmp`
saves the composited output (and a script's `snap NAME` steps save it beside
the frame as `NAME.out.bmp`), and `CHIRON_OUTPUT_SIZE=2880x2160` composites it
at that size whatever the window's.

## Debugging

`--trace` logs Windows calls, `CHIRON_SNAPSHOT=file.bmp`
saves the screen as it is presented (`tools/bmp2png.py` converts it),
`CHIRON_AUDIO_DUMP=file` records the audio mix as raw 44.1 kHz stereo, and
`CHIRON_SCRIPT="30 click 835 362; 50 close"` drives the game unattended
(actions are `click X Y`, `dblclick X Y`, `move X Y`, `key NAME` or
`key Ctrl+NAME`, `type TEXT` and `close`; `"40 every 1 key Return"` repeats a
step). `CHIRON_SOAK=1` (silent, like `CHIRON_MUTE=1`) reports the turn,
memory and CPU every 30 seconds; `CHIRON_SOAK=ai` also hands your faction to
the AI so a game plays itself:

```sh
CHIRON_SOAK=ai CHIRON_SCRIPT="30 click 835 362; 40 every 1 key Return" ./build/chiron
```

## Reimplemented code

Chiron replaces the game's own functions with open reimplementations, one
module at a time. The game's logic:

- technology: whether a faction has or can research a tech, tech levels,
  categories and prerequisites, tech names, research cost, the AI's
  valuation of techs, and the bonuses techs give; which facilities,
  projects and terraforming a faction may build, the projects that make a
  facility redundant, the free tech's message, and the AI's choice of
  research; what happens when a faction gains a tech (the books kept, its
  rank in the race, new reactors and designs, free facilities and
  abilities, social choices and terraforming unlocked, the maps a tech
  reveals, commlinks, the Datalinks and the techs shared, and the news of
  it);
- the map: coordinates and distances, what a square holds (altitude,
  region, units and bases, resources, pods, elevation), territory, zones of
  control, sensors, landmarks, where units can reach and how bases, coasts
  and seas connect; the code that changes squares and landmarks; and who
  owns each square, with the counts and sites the AI keeps from it;
- map generation: all of making a new map (continents, hills, erosion,
  shorelines, temperature, rivers, rainfall, fungus, rockiness and all 16
  landmarks), the climate pass that reworks the map when the sea level
  changes, and the altitude setter, with the floods it brings to bases and
  units;
- bases: what each square yields in nutrients, minerals and energy,
  facilities, and a base's nutrient and mineral totals with growth and
  ecological damage; which squares its citizens work and which become
  specialists; unit upkeep and supply convoys; its energy with trade,
  losses to inefficiency and the split into economy, psych and labs; its
  talents and drones; its population goal and the cost factors for
  growth and building; its growth and starvation at the end of a turn,
  with the advice the game gives when stores run low; and its production:
  finishing units, facilities, satellites and secret projects (with their
  effects, the Ascent to Transcendence included), and moving its queue on;
  its research, facility upkeep, energy convoys, golden ages and riots
  (facilities lost, and a human's bases defecting to another faction);
  doctors in riots, disbanding the units it can't support, and the AI
  rushing production with its energy reserves; its ecological damage:
  fungus, native life, global warming and the volcano; the AI's
  terraforming plans; new bases' names, and captured bases renamed;
  finding bases (on a square, the nearest, by faction, region and
  pacts), marking a new base's radius, its first production and a unique
  name, facilities and secret projects held, and minerals lost to
  retooling; founding a base and destroying one (its units rehomed or
  lost, the bases after it renumbered everywhere); the AI's road goals
  between its bases; and
  the base's turn that runs all of these, with its energy and trade
  going into the faction's reserves; and the faction's turn around them:
  loans, the AI's maintenance discount, interest, the first turn's free
  techs and the end of sanctions; the AI's split of energy into economy,
  psych and labs (and the player's warning of falling reserves);
  units' repairs, moves and orders at the start of a faction's turn; and
  the whole of a faction's turn around these, with rushing paid for, the
  AI cornering the energy market, the Planetary Council, a faction with
  nothing left put out of the game, and the autosave;
- social engineering: the effects of a faction's choices, with its
  projects, temples and faction rules, and their taking effect each turn;
  which models a faction may choose and what a change costs; and the AI's
  choice of models, with the advice the social engineering screen gives;
- factions: what it costs to take a base over by mind control, and to
  corner the energy market; and the AI's diplomacy each turn: betrayals,
  meetings and tech trades between AIs, calls to the player, complaints
  about its territory, the friction between them, and orbital attacks on
  satellites; its moods, patience, the reputation a faction has, whether
  it would go to war or unite against a runaway leader, what a base or a
  loan is worth to it, which techs it would trade, and the treaties and
  agendas set and broken between factions; and how it stands towards
  each rival before talks (fear, tribute, hostility, goodwill), the
  designs it mentions, first contact, units pressing into another's
  territory, atrocities, double-crosses, and pacts coming to an end;
- the AI's strategy each turn: its census of bases and units (and its
  rivals'), the goals they suggest, disbanding obsolete and stranded units,
  each region's plan of offense, defense or expansion, raising land
  towards other regions, choosing a base to attack from, and every unit's
  orders; and the goals and sites it keeps (adding, finding and removing
  them, and carrying them from turn to turn) with its rating of each
  square as a place for a new base;
- what a base builds next, for the AI and the governor: every unit,
  facility and secret project it can build, scored by the faction's
  priorities and what its bases and units already cover; then setting it,
  with the retooling penalty for humans, the governor's kinds of work each
  claiming an item, its question before a secret project, and the news of
  projects other factions begin;
- units: which designs a faction can build and what they cost, their
  speed, abilities and the AI's rating of their weapons and armor, the
  morale units get from social engineering, bases and secret projects, and
  the defenders a base wants, and the counts the AI makes over a stack of
  units; keeping the stacks of units on each square: lifting, dropping,
  promoting, sorting and clearing units, and their moves left after damage;
  combat strengths of weapons and armor, the nearest unit, and whether a
  unit is ready for orders; a unit's health and moves left, how far air
  drops reach, transports' capacity, the design a faction uses for a plan,
  and which units the AI sends to a monolith; killing units, with the
  units they carry at sea, and renumbering the units after them; loading
  transports and carriers, for the player and the AI; creating units, and
  the AI's choice of new units to send against its target; whether a unit
  stops on spotting another, waking units on board, and whether a faction
  wants a new design; an attacker's and a defender's strength with their
  morale in battle, the terrain's defense, the modifiers a battle report
  lists, and what each move costs; the strengths of both sides in a battle
  with every modifier (terrain, base defenses, altitude, sensors, psi,
  air superiority and the rest), and which unit of a stack defends it;
  the AI's choice of chassis, weapon and armor, what a design costs and
  filling one in, sending a unit somewhere, and the AI's transports
  turning on a nearby enemy base; upgrading designs (the cost, the AI's
  decision, the units and queues switched) and promoting units; which
  abilities a design may have; ports, convoys and sensor sites; the
  garrisons the AI wants; its view of its enemies' best units, and its
  odds of an attack; naming designs, retiring them (their units refitted,
  turned scouts or disbanded), marking superseded ones obsolete, and
  proposing new ones; and the AI's pass that thinks up new designs each
  turn (upgrades to its own, defenders, attackers, artillery, scouts,
  ships, aircraft, missiles and formers);
- spotting: what a unit sees as it moves (squares, bases and units, the
  contacts it makes and the units it wakes), and the squares, bases and
  stacks a faction has seen;
- units' orders: setting a course (a transport's landing square), a base
  waiting for a transport, going to a waypoint, building a road or tube to
  a square, finding the way home to a base or carrier, and patrols; and
  carrying out orders: terraforming (its cost, the AI's choice of work,
  a former's turn of work and what the finished work does), founding a
  base, nerve stapling, bombarding and pillaging, artillery fire,
  self-destruct, obliterating a base, tectonic and fungal missiles, and
  psi gates; a supply crawler's menu at a base; and a unit's step to the next square, with all it may meet
  there (zones of control, transports, foreign bases, captures, pods,
  monoliths, artifacts and the menus a player is shown);
- the AI's units: the faction's turn around its units (each given its
  moves, kind by kind), each unit's choice of move (formers' work,
  artifacts, convoys, repairs, probe teams, colony sites, garrisons,
  sieges, warships, exploring, naval transports gathering and landing
  invasions),
  carrying out each unit's move, native life's moves
  and the base it heads for, planet busters placed near their targets, and
  air units' and missiles' moves (interceptors, attack aircraft, patrols,
  tectonic and fungal strikes);
- combat: the battle itself (who fights, artillery and air superiority,
  the odds a player is shown, nerve gas, the rounds, boarding, retreat,
  promotion, collateral damage, bases falling, and the battle report);
  units killed (artifacts captured, the
  credits for native life), stacks and chaff cleared after a fight,
  attacks that break treaties, interceptors scrambled, orbital defenses
  shooting down a missile, planet busters, and probe teams' odds and
  their thefts of techs and energy; and a probe team's whole mission (the
  AI's choice of action, research stolen, sabotage, drained energy, riots,
  assassinated researchers, mind control of bases and units, the genetic
  plague, freeing a captive leader, framing a rival, the team caught or
  coming home, and the victim's answer);
- what units find on the map: supply and unity pods with all their
  outcomes (and the Unity's wreck found early on), monoliths, and artifacts studied at a Network Node;
- the path finder: the route search behind every unit's moves (with its
  costs for terrain, roads, fungus, zones of control and borders), a
  unit's next step towards its waypoint, zones of control, the AI's choice
  of sensor sites; and its map work: numbering every continent and sea,
  which seas each continent touches, the coarse map the AI plans on, and
  the land a faction holds around a square;
- scores: the year, objectives, the factions' rankings (with the AI's
  rolls to turn on the leader), the score and its rating by difficulty;
- diplomacy: the AI's answers when the player threatens it, asks for
  energy, or proposes a pact or a treaty (the price it asks, techs and
  help wanted, surrender, the treaty made); gifts of energy, research or
  a base and what the AI makes of them, joint attacks and their price,
  techs bought, maps traded, and bases given or swapped; the player's
  proposal menus, the proposal put to the AI (and the Council's business
  raised in talks), joint battle plans, and tech trades (refusals out of
  hatred, fear or a lead to guard, free techs, the trade and its menu);
  the AI's greeting when the player takes its call; the talks themselves
  (first contact, the AI's demands, pleas, bribes and offers, loans,
  truces asked or given, and how its patience runs out); pacts and
  treaties sealed, withdrawals demanded and carried out, and the plans the
  AI suggests, and vendettas called off at the player's request; the wars
  and tech trades the AI arranges with others; and
  two AIs making peace step by step (truce, treaty, pact), with the news
  of it;
- events: the turn's random events (perihelion and the base and world
  events), a faction put out of the game, and the faction modifiers and
  social choices set when it starts;
- a new game: setting up each faction (its landing site, first units and
  free techs, a late arrival or an escape pod, or its end), the whole new
  game's state with the rivals' agendas, and the landing message;
- saved games: writing and reading the whole game state (ironman, e-mail
  and network games' encryption and records included), map files, and the
  data side of the Save and Load dialogs. Shadow mode can't run these
  twice, so `CHIRON_SAVE_CHECK=N` (with `CHIRON_USER_DIR` set) saves with
  both the original and Chiron every N turns and compares the files byte
  for byte, and `CHIRON_SAVE_CHECK_LOAD=1` also loads each one's file with
  the other and compares game memory;
- the rules: reading alphax.txt (every section, the basic unit designs
  and the factions drawn) and the faction files. `CHIRON_RULES_CHECK=1`
  makes each read with both the original and Chiron and compares all the
  tables they fill;
- the Planetary Council: votes, who may stand for governor, whether a
  faction may call the Council, and the AI's stand and vote on each
  proposal; calling it (the proposal put, the waits between calls), what a
  passed proposal does (Unity core, solar shade, melting the caps, the
  Supreme Leader with objections, surrender or the player's answer), and
  the price an AI leader asks for its vote. The session's window and its
  tally are Chiron's too.

`--original` runs only the game's own code. `CHIRON_REIMPL=shadow` runs both
on every call, returns the original's answer, and logs any difference; once
a game turn it also checks every function over its whole input range.
Functions that write to memory run on copies, and the original's result is
kept; while they run, the game's message pump and drawing are held off,
and its messages, sounds and movies are held back, compared between the
two runs, and then shown once.
A mismatch names the first byte that differs (`CHIRON_SHADOW_DIFFS=1`
lists every range). It prints a summary of calls, mismatches and sweep
times at exit:

```sh
CHIRON_REIMPL=shadow CHIRON_SOAK=ai CHIRON_SCRIPT="30 click 835 362; 40 every 1 key Return" ./build/chiron
```

## Licence

Chiron is free software under the GNU General Public License, version 3 or
(at your option) any later version; see `LICENSE`.

Chiron builds on research from two earlier projects:

- [OpenSMACX](https://github.com/b-casey/OpenSMACX) by Brendan Casey (GPL-3.0-or-later)
- [Thinker](https://github.com/induktio/thinker) by the Thinker Mod authors (MIT)

Code adapted from either keeps its original copyright notice, and MIT notices
are preserved alongside Chiron's GPL header.

## How it works

- `src/loader/`: maps PE images, applies relocations, binds imports to
  Chiron's shims, and gives each thread a Windows TEB through `%fs`.
- `src/win32/`: Windows API shims, one directory of functions per DLL, kept
  only as wide as the game needs. Drive `C:` is the game folder with the user
  folder layered on top, with case-insensitive file names.
- `src/install/`: finds and verifies your copy of the game.
- `src/engine/`: open reimplementations of the game's functions, swapped in
  one at a time (`hooks.c`) and checked against the original in shadow mode;
  also fixes for bugs in the original (`patches.c`).
