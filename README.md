# game-engine

A game engine with a core in [Blood](https://github.com/anomalyco/blood) and game code in [Telos](https://github.com/just-be-dev/telos). You change the rules while the game runs, save, and the next frame uses them. The game doesn't stop.

![100,000 dots in a window. A green wave of poison moves to the right through the white ones, with red ones and sparks behind it, and a blue one leaves a trail of sparks](images/walkers.jpg)

It's early. What's here is the core (entities, components, systems, collisions and live reload), and a window that draws dots and reads the keyboard. There's no sound, no gamepad and no pictures yet.

## Try it

You need a Mac with Apple silicon, Xcode's command line tools (16.3 or newer) and [mise](https://mise.jdx.dev).

```sh
git clone --recurse-submodules https://github.com/just-be-dev/game-engine
cd game-engine
mise run demo
```

That opens a window with 100,000 walkers. The ones at the left edge are poisoned (green), and whoever they touch gets poisoned too. When one dies, it leaves two sparks and a new walker takes its place. Steer the blue one with the arrow keys or WASD, and whatever it touches bursts.

Then open `demo/rules.telos` in your editor while it's going, change something, and save:

- In `pop`, add `World.Spark(p.x, p.y, 0.0, 60.0)` above `burst(p, v)`. Everything you touch leaves another spark.
- In `infect`, change `other.h.poison > h.poison` to `other.h.poison < h.poison`. Now touching someone healthy cures you, and the green goes away.
- In `look`, change the last `blue: healthy` to `blue: 0.1` and everyone turns yellow at once.

Break it on purpose too. You'll see the error in the window, and the game keeps running on the old rules.

If you already have Blood 0.0.20, you don't need mise:

```sh
blood pkg fetch
mkdir -p out && blood build demo.main -o out/demo
out/demo demo/rules.telos
```

On Linux, the window needs [a few libraries](https://github.com/anomalyco/blood/tree/main/pkg/ui#add-it-to-a-project). Without them, `out/demo --no-window demo/rules.telos` runs the same thing and prints how it goes.

## How a game looks

```telos
type Position = { x: Float, y: Float }

type Velocity = { x: Float, y: Float }

pub fn drift(p: Position, v: Velocity, dt: Float) -> Position {
    { x: p.x + v.x * dt, y: p.y + v.y * dt }
}
```

- A type is a component. Blood stores it, with one array for each field.
- A `pub` function that takes components is a system. It runs every tick on everything that has those components, in the order of the file.
- Anything else it takes, like `dt`, is an input the game sets by name.
- A `pub` function that takes no components makes something new, like `walker` in the demo.
- The window draws everything that has a `Position`. If it has a `Dot` too, that says how large it is and what color.

The script never gets a handle to the arrays. It takes values and gives values, so there's nothing to go stale when the code changes.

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

With the demo's ten systems, a tick over 100,000 walkers takes about 11 ms on one core of a cloud machine, and about 9 ms on the best run of GitHub's Macs. A frame at 60 a second is 16.7 ms, and drawing has to fit in there too. So it's close. If yours drops below 60, try fewer: `out/demo demo/rules.telos 50000`.

Most of that is `infect`, the rule for things that touch. It costs more when it gets crowded, 3 ms or so for each extra touch per walker. These are for that rule alone, with 100,000 walkers on one core of a cloud machine:

| Each walker touches            | A tick of the rule |
| ------------------------------ | -----------------: |
| 0.4 others (the demo)          |               7 ms |
| 1.7                            |              12 ms |
| 3.4                            |              16 ms |
| 6.7                            |              25 ms |
| 19                             |              57 ms |
| All of them on the same spot   |              50 ms |

A thing reacts to 32 others at most in one tick, so a pile of them can't freeze the game. The engine tells you when that happens. The worst case is right around that limit, about 130 ms. So 100,000 is fine when they're spread out, and a tight crowd has to be smaller.

The window shows how many frames you get, the longest one and what the rules took. To time your own machine, rule by rule, run `out/demo --time demo/rules.telos`.

Functions that only compute are the fast ones. That includes `std/float`, so a square root for every walker adds about 0.4 ms. A sine and a cosine for every walker add about 17 ms, which is a whole frame, so keep those for fewer things. A loop or a list in a system still works, but it's roughly 100 times slower, and the game tells you which system it is and why.

## Where things are

- `engine/` is the engine, and `engine/game_tests.blood` and `engine/touch_tests.blood` are the best description of what it does.
- `window/` is the window, the drawing and the keys, on the lower layer of Blood's own `ui` package.
- `demo/` is the demo and its rules.
- `telos/` is Telos, as a submodule. The part that runs functions over arrays is in there (`telos/blood/columns`), not here.

`mise run test` runs the tests.
