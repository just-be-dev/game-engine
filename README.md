# game-engine

A game engine with a core in [Blood](https://github.com/anomalyco/blood) and game code in [Telos](https://github.com/just-be-dev/telos). You change the rules while the game runs, save, and the next frame uses them. The game doesn't stop.

![A small blue ship in the middle of a dark field, with yellow and orange stars coming at it from all sides, and the time at the top left](images/swarm.png)

It's early. There's enough for small 2D games: things that move and touch, pictures, sounds, words on the screen, the keyboard, the mouse and gamepads. There's no camera, no saving and no music yet.

## Try it

You need a Mac with Apple silicon, Xcode's command line tools (16.3 or newer) and [mise](https://mise.jdx.dev).

```sh
git clone --recurse-submodules https://github.com/just-be-dev/game-engine
cd game-engine
mise run play
```

The first time takes a few minutes. Then you're playing Swarm: they come after you, and there are more and more of them. Press space to start, and steer with the arrow keys, WASD or a gamepad.

While you play, open `games/swarm/rules.telos` in your editor, change something, and save:

- In `chaser`, change `turn: 2.5` to `turn: 0.8`. The next ones can't turn as sharply, so you can trick them.
- In `makes_room`, change `0.8` to `8.0`. Now they push each other away.
- In `steer`, change `p.speed` to `p.speed * 2.0`. You're twice as fast at once.

Break it on purpose too. You'll see the error in the window, and the game keeps running on the old rules.

If you already have Blood 0.0.20, you don't need mise:

```sh
sdl/build.sh
blood pkg fetch
mkdir -p out && blood build play.main -o out/play
out/play games/swarm
```

On Linux, it takes the development packages of X11 and ALSA to build, and Vulkan to run. The [checks](.github/workflows/checks.yml) have the list for Ubuntu.

### A settlement

`mise run glow` is a bigger game, and it's early. You light a lighthouse, which takes 30 boards and 120 ore, and everything gets there on roads. Each stretch between two flags has one carrier, so a busy road jams.

![Roads with carriers between small buildings. Purple murk covers the land around two mines, and jars of it wait at the flags](images/glow.png)

- Pick a building below or with the number keys, and put it down. Then click where its road goes.
- A mine stands on the grey rock, and needs food. A woodcutter needs trees around.
- Click a building to kindle it. It works three times as fast on the glow of the land, and a kindled mine needs no food. Click again to put it out.
- Every third piece of kindled work leaves a jar of murk. It goes to a washhouse over the same roads. If five pile up, one bursts, and the land there turns purple.
- You lose if the murk gets to your storehouse.
- Space pauses, F is fast, and Esc or a right click empties your hand. It also stops while you can't see the window.

Its rules are in `games/glow/rules.telos`, with every good, every building and what murk does. Press Tab for sliders that make the carriers faster, or have murk spread faster, while they walk.

`mise run balance` lets a program play it in four ways. Magic in the right places takes 250 seconds, no magic 316, and magic everywhere loses after 115.

### 100,000 of them

`mise run demo` opens a window with 100,000 walkers. The ones at the left edge are poisoned (green), and whoever they touch gets poisoned too. When one dies, it leaves two sparks and a new walker takes its place. You steer the blue one, and whatever it touches bursts. You can change `demo/rules.telos` while that runs, too.

![100,000 dots in a window. A green wave of poison moves to the right through the white ones, with red ones and sparks behind it, and a blue one leaves a trail of sparks](images/walkers.jpg)

## How a game looks

A game is a folder with `rules.telos` in it, and `pictures/` and `sounds/` if it has any. `out/play FOLDER` plays it, in a world that's 400 wide and 300 high.

```telos
type Position = { x: Float, y: Float }

type Velocity = { x: Float, y: Float }

pub fn drift(p: Position, v: Velocity, dt: Float) -> Position {
    { x: p.x + v.x * dt, y: p.y + v.y * dt }
}
```

- A type is a component. Blood stores it, with one array for each field.
- A `pub` function that takes components is a system. It runs every tick on everything that has those components, in the order of the file.
- Anything else it takes is an input, by name: `dt`, `tick`, `steer_x`, `steer_y` and `go`.
- A `pub` function that takes no components makes something new, like `chaser` in Swarm.

The script never gets a handle to the arrays. It takes values and gives values, so there's nothing to go stale when the code changes.

## Sliders

Give a number a name, and press Tab in the game to get a slider for it:

```telos
/// How many cells a carrier walks in a second.
fn carrier_pace() -> Float { 3.0 }
```

![The settlement with a panel of nine sliders. The carriers' pace is moved from 3.0 to 4.9](images/sliders.png)

When you drag it, the new number goes into `rules.telos`, and the game picks it up from there. So there's nothing to save or copy over when you find a number you like, and `git diff` shows what you changed. It takes about a third of a second to land. A right click puts a number back to what it was when you started the game.

Any function that takes nothing and only has an `Int` or a `Float` in it gets a slider, up to twice what it is. If your editor has the file open with changes you haven't saved, save them first.

## Play tests

A play test is a script that plays your game like a person would. It clicks, presses keys, waits, and says what it should see:

```telos
import std/string
import player {Player, wait_until}

pub fn a_mine_needs_rock() -> () requires Player {
    Player.Button("mine")
    Player.Click(168.0, 200.0)
    Player.Check(string.contains(Player.Hint, "this ground"), "it says why")
    Player.Picture("no mine here")
}
```

`mise run playtest` runs the ones in `games/glow/tests` and `games/swarm/tests`, and `games/playtest.sh --watch` shows them in a window at normal speed. Without the window they run as fast as they can, so a minute of the settlement takes two or three seconds.

- Each `pub` function that takes nothing and requires `Player` is a test, and gets a new game.
- `Click`, `RightClick`, `Point`, `Button`, `Key`, `Hold` and `Wait` do things. `Says`, `Hint`, `Count`, `Number` and `Heard` look at the game. `Picture` saves a PNG in `out/playtest`. They're all in [playtest.blood](window/playtest.blood).
- If a test fails, you get why, what the game said right then, what's in it, and a picture.
- The game only moves while the script waits, so a test always goes the same way.

## When it stutters

The engine always remembers the last ten seconds. If a frame comes more than 50 ms after the one before, the terminal says where the time went:

```
4 s: a frame took 253.7 ms: rules 236.7 (heavy 236.7), drawing 0.0, the screen 1.9, waiting for the next tick 14.8, the rest 0.0. The processor worked 243.3 ms for the game. The last seconds are in out/slow/2026-12-29T22-39-24.json, for ui.perfetto.dev
```

Open that file at [ui.perfetto.dev](https://ui.perfetto.dev) or `chrome://tracing` to see every frame and every rule on a timeline. If the processor hardly worked, it wasn't the game: your computer was busy with something else, or waited for the screen. It saves five of these at most each time you play, 30 seconds apart.

## Making things, removing them, and touching

```telos
type Body = { radius: Float }

effect World =
    | Spark(x: Float, y: Float) -> ()
    | Despawn -> ()

pub fn spark(x: Float, y: Float) -> (Position, Age) {
    ({ x, y }, { left: 0.5 })
}

/// Whoever touches a poisoned one is poisoned, too.
pub fn infect(h: Health, other: { h: Health }) -> Health {
    match {
        other.h.poison > h.poison => { ..h, poison: other.h.poison }
        _ => h
    }
}

pub fn die(p: Position, h: Health) -> () requires World {
    match {
        h.hp <= 0.0 => {
            World.Spark(p.x, p.y)
            World.Despawn
        }
        _ => ()
    }
}
```

- `World` is an effect that your script declares. `World.Despawn` removes the thing the rule is running for. Every other operation makes what the function with that name gives, so `World.Spark` calls `spark`.
- It happens after the rule is done with everyone. If the rule fails for one of them, nobody spawns and nobody goes.
- A rule that takes `other: { ... }` runs when two things touch, and `other` has the components of the one it's touching. Things with a `Position` and a `Body` can touch. They're circles.
- It runs from both sides, once for each touch. If you touch three things, the second call gets what the first one gave. The others always look like they did before the rule.
- A rule only changes its own side. The other one gets its own turn.
- A `pub` function without components that needs `World` runs once a tick. That's a good place for waves or a spawner.

- A rule that takes `the: { ... }` gets the one thing in the game that has those components. That's how everyone in the swarm knows where the player is.

## Pictures, sounds and words

```telos
type Dot = { size: Float, red: Float, green: Float, blue: Float }

type Turn = { angle: Float }

effect Sound =
    | Start -> ()
    | More(pitch: Float) -> ()

pub fn seconds(the: { r: Round }) -> String {
    let time = tenths(the.r.time)
    "{time} seconds"
}
```

- The window draws everything that has a `Position`. A `Dot` says how large it is and what color, and a `Turn` which way it looks.
- Put a PNG in `pictures/` with the name of a component, and everything with that component is drawn as that. In Swarm it's `player.png` and `chaser.png`.
- `Sound` is an effect like `World`. `Sound.Start` plays `sounds/start.wav`. It can take a `volume` and a `pitch`.
- A `pub` function that gives a `String` is a line on the screen. The one with the name `title` is large.

## Settlements

The `town` package adds ground, buildings, roads and carriers. A game for it also has a `map.txt`.

- The number fields of `type In`, `Out` and `Want` are the goods. Carriers take them from one building's `Out` to another's `In`, as long as that has less than its `Want`. To add a good, add a field and a function that makes one.
- A function `(x: Float, y: Float)` that gives a `Site` is a building, and gets a button.
- `Ground` is a cell of the map. It can touch its neighbors and the buildings on it like anything else, so murk that spreads is three lines.
- A `String` function that takes components, like `about(s: Site, i: In)`, is what you read about the thing under the mouse.

## What a change keeps

| You change                      | What happens                                                                                                |
| ------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| A function                      | The next frame uses it. Nothing resets. That goes for rules that spawn and rules that touch, too.           |
| A function that makes something | The next ones are like that. The ones that are there stay as they are.                                      |
| Add a field                     | It starts with what your function for new ones says (`new_health` in the demo), or zero if there isn't one. |
| Remove a field                  | Its values are put aside, and they come back if you add it again.                                           |
| `Int` to `Float`                | The numbers are kept.                                                                                       |
| Any other type change           | That field starts over, and you're told.                                                                    |
| Something broken                | You see the error, and the old rules keep running.                                                          |

If a rule fails while it runs, like a division by zero, only that rule pauses. You get the error and the line, and it starts again when you save a fix.

## Speed

With the demo's ten systems, a tick over 100,000 walkers takes about 10 ms, on a cloud machine with four cores and on GitHub's Macs. A frame at 60 a second is 16.7 ms, and drawing has to fit in there too. So it's close. If yours drops below 60, try fewer: `out/demo demo/rules.telos 50000`.

Most of that is `infect`, the rule for things that touch. It costs more when it gets crowded. These are for that rule alone, with 100,000 walkers on the cloud machine:

| Each walker touches | A tick of the rule |
| ------------------- | -----------------: |
| 0.4 others (the demo) |             6 ms |
| 1.7                 |              12 ms |
| 3.4                 |              15 ms |
| 6.7                 |              25 ms |
| 19                  |              60 ms |

Finding out who touches whom uses several cores. Running your rules uses one, so that's where the time goes in a crowd.

A thing reacts to 32 others at most in one tick, so a pile of them can't freeze the game. The engine tells you when that happens. So 100,000 is fine when they're spread out, and a tight crowd has to be smaller.

The demo's window shows how many frames you get, the longest one and what the rules took. For a game, that's `out/play --numbers FOLDER`. To time your own machine, rule by rule, run `out/demo --time demo/rules.telos`.

Functions that only compute are the fast ones. That includes `std/float`, so a square root for every walker adds about 0.4 ms. A sine and a cosine for every walker add about 17 ms, which is a whole frame, so keep those for fewer things. A loop or a list in a system still works, but it's roughly 100 times slower, and the game tells you which system it is and why.

## Where things are

- `engine/` is the engine. The `_tests.blood` files in there are the best description of what it does.
- `window/` is the window, the drawing and the keys.
- `play/` plays a game from its folder, `town/` one with roads and buildings, and `games/` has the games.
- `demo/` is the 100,000 walkers.
- `sdl/` is the small layer on top of [SDL 3](https://www.libsdl.org), which does the window, the graphics card, sound and gamepads. SDL is in there as a submodule, under the zlib license.
- `telos/` is Telos, as a submodule. The part that runs functions over arrays is in there (`telos/blood/columns`), not here.

`mise run test` runs the tests.
