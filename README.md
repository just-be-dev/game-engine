# game-engine

A game engine with a core in [Blood](https://github.com/anomalyco/blood) and game code in [Telos](https://github.com/just-be-dev/telos). You change the rules while the game runs, save, and the next frame uses them. The game doesn't stop.

It's early. There's no window, no input and no sound yet. What's here is the core: entities, components, systems and live reload.

## Try it

You need Linux or a Mac with Apple silicon, and [mise](https://mise.jdx.dev).

```sh
git clone --recurse-submodules https://github.com/just-be-dev/game-engine
cd game-engine
mise run demo
```

That runs 100,000 walkers for a minute. Open `demo/rules.telos` in your editor while it's going, change something, and save. Break it on purpose too. You'll get the error, and the game keeps running on the old rules.

If you already have Blood 0.0.20, you don't need mise:

```sh
blood pkg fetch
mkdir -p out && blood build demo.main -o out/demo
out/demo demo/rules.telos
```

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

The script never gets a handle to the arrays. It takes values and gives values, so there's nothing to go stale when the code changes.

## What a change keeps

| You change            | What happens                                                                                       |
| --------------------- | -------------------------------------------------------------------------------------------------- |
| A function            | The next frame uses it. Nothing resets.                                                             |
| Add a field           | It starts with what your function for new ones says (`new_health` in the demo), or zero if there isn't one. |
| Remove a field        | Its values are put aside, and they come back if you add it again.                                   |
| `Int` to `Float`      | The numbers are kept.                                                                               |
| Any other type change | That field starts over, and you're told.                                                            |
| Something broken      | You see the error, and the old rules keep running.                                                  |

If a rule fails while it runs, like a division by zero, only that rule pauses. You get the error and the line, and it starts again when you save a fix.

## Speed

With the demo's three systems, a tick over 100,000 walkers takes about 1.9 ms on one core of a cloud machine. A frame at 60 a second is 16.7 ms. Try yours with `out/demo --time demo/rules.telos`.

Functions that only compute are the fast ones. A loop or a list in a system still works, but it's roughly 100 times slower, and the game tells you which system it is and why.

## Where things are

- `engine/` is the engine, and `engine/game_tests.blood` is the best description of what reload does.
- `demo/` is the demo and its rules.
- `telos/` is Telos, as a submodule. The part that runs functions over arrays is in there (`telos/blood/columns`), not here.

`mise run test` runs the tests.
