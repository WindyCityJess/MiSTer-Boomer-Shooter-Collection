# update_all_check_first changes

## 1.4.0 (2026-12-21)
- **Watched files:** a file changed by hand on the card is put back as it was by the update that next carries it.
  `ucf.py --watch <file>` records such a file; after every Update All the script names the watched files that run
  replaced or removed, last on the screen and in `history.log`. Nothing is put back or blocked. `--watched` lists
  them, `--unwatch <file>` takes one out.
- New test `tests/test_watched.py`.

## 1.3.1 (2026-12-11)
- **S – Systems:** the list works with a controller. It was dialog's checklist, where Space ticks a system and
  Enter presses Save; a pad's A button is Enter, so every change came back as "Nothing changed" or left the list.
  Now Enter on a system flips its `[X]`, the cursor stays on it, and the first line, **Save these choices**, applies
  them (Esc goes back without saving).

## 1.3.0 (2026-12-09)
- **S – Systems:** a list of every game console and computer with a MiSTer core (189, no arcade), gathered from the
  MiSTer wiki's Cores page, the MiSTer docs and the databases' tags. Ticked systems are kept; unticked ones go in the
  `[MiSTer]` filter with the tags the databases really carry. Cores shared by several systems stay while one of them
  is ticked; installed files that would be deleted are listed before saving. Saving checks the databases again (from
  memory) and keeps the choices already made in the review menus.
- Filter terms are matched through the databases' tag dictionaries, as Downloader matches them. An alias filters its
  tag out: `!sufami` is the official database's alias of its Super Nintendo tag, so it had kept the SNES core off the
  card; the Systems menu shows such a system as filtered out.
- **T – Unused filter terms:** the terms no database knows (Downloader's "Unused filter terms") can be reviewed and
  removed.
- `ucf.py --systems` prints the Systems list over SSH, read-only.
- New test `tests/test_ui_systems.py`.

## 1.2.5 (2026-12-09)
- Only one copy runs at a time. Started again while a copy is still open (its menus waiting), it says so and stops
  without changing anything. Two copies drew on the same screen and read the same keys, so their menus mixed into
  each other (the real cause of "menus not drawn correctly"; 1.2.1's screen clearing could not help), and each
  would have gone on to run Update All. The running copy's process is kept in `/tmp/update_all_check_first.pid`; a
  copy that crashed or a reboot does not block the next start.

## 1.2.4 (2026-12-08)
- After Update All, older dated cores (`dnk-EDuke32_20261028.rbf` next to `dnk-EDuke32_20261208.rbf`) in `_Other` and
  `_Other/dnk` are moved to `/media/fat/cores_superseded`, so the menu folder shows one core of each. The newest one
  stays; it is the one the menu loads anyway.

## 1.2.3 (2026-12-07)
- The version is on the screen: in the title line of every menu, and as the first line when it starts
  (and in `--report`).

## 1.2.2 (2026-12-07)
- "Checking N databases..." is followed by a line of dots, one for each database as it is checked, and the count
  checked at the end, so the screen shows the script is working and not stuck.

## 1.2.1 (2026-12-07)
- The screen is cleared before each menu and dialog clears it when a menu closes: on the MiSTer's console a
  menu stayed drawn around the smaller one that opened after it ("not redrawing cascading menus correctly").

## 1.2.0 (2026-12-04)
- The menus size themselves from the console (dialog's own auto size cut the lists down on the MiSTer's console
  under the help text: "building the menus wrong").
- Enter on an item in a category opens a small menu, Install / Block / Defer, instead of cycling the item's state
  and redrawing the list ("when I try to select an option it redraws the menu").

## 1.1.0 (2026-11-25)
- New choice **Defer**: a new core or script is not installed and not blocked; it is offered again next run.
  It is filtered for this run only and released after Update All finishes (or at the start of the next run).
- Enter cycles Install -> Block -> Defer; "defer all" in each category and the main menu.
- The Add-to-filter menu can switch an item to install or defer.

## 1.0.0 (2026-11-25)
- First release: review new cores and scripts before Update All runs, by category; install or block
  (downloader.ini filter); shared-tag warning with optional block + delete; unblock menu; backups and history log.
