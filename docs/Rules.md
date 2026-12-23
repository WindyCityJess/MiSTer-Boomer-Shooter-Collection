# Working rules

The rules that stuck while building the collection.

## On the MiSTer

- Check `/tmp/CORENAME` before loading anything on the MiSTer: it is often in use. A headless test program
  may start only when the core is `MENU`, in the same command. Binaries are installed only at `MENU`; a `.prev`
  copy of the stable build stays next to every new one.
- Defaults only through the OSD config files and `settings.cfg`, never pinned in code.
- Never run memory-heavy tools (gdb) on the MiSTer while a game runs.
- Logos: 440x200 PNG through `make_logo.py` to `logos/<ID>.mhl`; they must fit the screen.

## In the repository

- The repository is public: no game data, nothing personal; commits carry the noreply identity
  (WindyCityJess) and no AI co-author line. The checks in `.github/workflows/checks.yml` enforce this on every
  push.
- Every check-in includes the compiled programs and cores it built (since 2026-12-16), in the set folders as
  they go to the card; [BINARIES.md](../BINARIES.md) lists them (`tools/binaries_manifest.py`).
- `tools/checkin.py -m <message file> <paths>` does a check-in in one step: it commits only the given paths,
  writes BINARIES.md again (only the rows of the files just committed), pushes, and prints how the workflow
  runs of the pushed commit ended. The folder is shared, so never commit the whole working tree.
- Game manuals stay in each game's `manual/` folder.
- Every source gets a row in [ATTRIBUTION.md](../ATTRIBUTION.md) when it is added.
- An engine is edited here; a fork that still backs a pull request gets the change cherry-picked
  ([PULL_REQUESTS.md](PULL_REQUESTS.md)).

## Upstream

- Pull requests upstream are for fixes and features. Layout preferences (d-pad strafes, A/B swaps) stay in the
  build trees.
- Pull request descriptions end with "Developed with the assistance of AI."; projects that do not accept
  AI-written changes get none.

---

Part of the [MiSTer Boomer Shooter Collection](../README.md). This project was developed with the assistance of AI.
