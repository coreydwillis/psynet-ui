# Security

## Report a Problem

Please don't open a public issue. Use [**Security > Advisories > Report a vulnerability**](https://github.com/coreydwillis/psynet-ui/security/advisories/new) on this repository.

Include the psynet-ui version or commit, the game, your system, and the steps. Remove room passwords, invites and addresses from logs first.

## What Belongs Here

- Names, chat, room lists or theme files that crash the overlay or run code.
- Passwords, invites or addresses that end up on screen or in a log when they shouldn't.

Report server problems to [psynet-server](https://github.com/coreydwillis/psynet-server/security), and problems with a game's own network code to that game.

## Safeguards

See [Untrusted Text, Secrets, and Privacy](docs/security-and-privacy.md) for how `psynet-ui` sanitizes outside text, caps lists and numbers, blocks untrusted links, wipes password fields, redacts bug reports, and runs ASan + UBSan parser fuzzing in CI.

## Supported Versions

There are no releases yet. Fixes go to `main`.
