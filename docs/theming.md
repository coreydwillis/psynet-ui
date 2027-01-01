# Theming

How colors, fonts and sizes will work.

Themes aren't built yet. This page records the plan, and [#5](https://github.com/coreydwillis/psynet-ui/issues/5) replaces it with the real format.

## One Theme for Every System

Each color, font and size will have a name, and every backend will read the same names. In Brain Tumbler today, Windows and OpenGL each have their own colors and fonts in code, so the overlay looks different on each system.

## Order

Later ones win. Each holds only what it changes.

1. The built-in default.
2. The game's theme file.
3. The player's own changes.

## What a Theme Sets

- **Surfaces** - Panel, card, header and input field, each with its own opacity.
- **Lines** - Border, focus ring and selected row.
- **Text** - Primary, secondary and disabled.
- **Accents** - Lime, red, cyan and gold.
- **Status** - Good, warning and bad.
- **Type** - Font list, size and weight.
- **Shape** - Spacing and corner radius.

## Still Open

- The final names, and whether the schema lives here or in Psylaunch ([Psylaunch#31](https://github.com/coreydwillis/Psylaunch/issues/31)).
- The bundled font ([#6](https://github.com/coreydwillis/psynet-ui/issues/6)).
- The settings page for players ([#14](https://github.com/coreydwillis/psynet-ui/issues/14)).

## Related Articles

- [Architecture](architecture.md)
