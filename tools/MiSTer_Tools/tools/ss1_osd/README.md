# ss1_osd: OSD defaults and autosave for the hybrid ports

Two scripts that run on the MiSTer itself (the SS1), for the hybrid ports of the
[MiSTer Boomer Shooter Collection](../../../../README.md). They are personal to that setup, so they
are not in the Downloader database (no `files.txt` here): copy them to `/media/fat/Scripts/` by hand.

| Script | What it does |
|---|---|
| `apply_defaults_v2.py` | Writes the wanted defaults into every hybrid set's `/media/fat/config/<SET>.CFG` (the OSD status word: HDMI Only No, Aspect Ratio Full Screen, Scandoubler Fx HQ2x, Resolution 640x200 or the nearest a core has, stick sensitivity 50%) and the EDuke32 sets' `settings.cfg` (Stretched aspect, FOV 120, upscaling 2x, aiming helps at their maximum). Run once, or after a new set is installed. |
| `dnk_osd_autosave.py` | A daemon started from `linux/user-startup.sh`: while a hybrid port is loaded it polls the OSD status the core publishes in shared memory every 3 seconds and writes every change into the set's `.CFG`, so an OSD change survives the next load without "Save settings". |

Both are documented in their docstrings. Moved here from the collection's former `SS1/` folder on 2026-11-30.

This project was developed with the assistance of AI.
