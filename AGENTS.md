# Project Guidance

Read [Notes for Agents](docs/agent-notes.md) first. It has what others have learned, and where unfinished work is. Add to it when you learn something the next agent needs.

## Build and Test

```sh
python tools/check_repository.py
cmake -S . -B build -DPSYNET_UI_WERROR=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

CI runs the same commands on Windows (x86 and x64), Linux (32-bit and 64-bit) and macOS. On Windows and macOS it also adds `-DPSYNET_UI_TEST_SYSTEM_CLIPBOARD=ON`, which replaces what's on your clipboard if you use it.

## Rules

- Don't use em dashes or en dashes in files, commits, issues or pull requests.
- Keep game assets, game text, local paths and secrets out of Git.
- Keep the core free of graphics, window and game code. See [Architecture](docs/architecture.md).
- Write C++17. Code must build for 32-bit and 64-bit.
- Change behavior on every system together, or say in the pull request which ones are left.
- Add tests with the code, and update the docs in the same pull request.
- When you move code from another project, add the source and commit to [THIRD_PARTY.md](THIRD_PARTY.md).
- Write plainly. Say what was tried and what wasn't.

## Claim an Issue

1. Check that the issue has no `claimed:` label and no open pull request, right before you start.
2. Add your label, such as `claimed: Antigravity` or `claimed: Codex`, and comment that you're starting.
3. Work on a branch, and open a pull request.
4. Comment `Linked PR: #N` on the issue.
5. Remove the label if you stop.

## Pull Requests

- Batch small related changes into one pull request.
- Run the checks above first. Start the full CI when the change is ready.
- Changes to `main` go through a pull request with passing checks.
