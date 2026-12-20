# A machine playthrough of the port, title to ending

On 2026-12-21 the port's test autopilot (`AS_AUTOPILOT=1`, `pinedra/as_auto.h`) played the PC build in one run
from the title to the ending and on into a second game. It fills in player 1's pad and nothing else: the menus,
the rules, the doors, the quota, the exits, the bosses and the demos are the game's own code paths.

What it is and is not:

- It walks to the nearest prisoner the search can reach until the quota is met, then to the exit; it fires at the
  nearest enemy; in a boss room it stands where it starts and fires at the nearest part.
- The run had damage off (`AS_GOD=1`), the time limit stopped (`AS_NOTIMER=1`), homing missiles from the start
  (`AS_WEAPON=5`) and the players' damage times 6 (`AS_DMG=6`), with the demos on. So it shows that every stage
  can be walked from its start to its exit, every boss beaten, and the whole sequence reached; it says nothing
  about how hard or fair the game is, how it looks, or how it sounds.
- It was the PC build (software OpenGL under Xvfb, no sound device), run by `data/autoplay_full.sh`. On the
  MiSTer the autopilot was run for one short stretch only (four prisoners rescued in stage 1).

## The log

One line each time the stage, the room (0 stage, 1 boss room), the state (0 play, 1 result screen) or the scene
changes. Scenes ("demo"): 1 stage start, 2 the boss comes, 3 the boss is beaten, 5 escape (4, the approach, falls
between two log lines), 6 and 7 the ending's two scenes, 8 the staff roll. Frames are 1/60 s.

| Frame | Stage | Where | Rescued | Score |
|---|---|---|---|---|
| 599 | 1 | stage start demo | 0 of 10 | 0 |
| 1,199 | 1 | stage | 1 | 1,200 |
| 4,799 | 1 | boss room, the boss comes | 11 | 26,800 |
| 6,599 | 1 | the boss is beaten | 11 | 315,300 |
| 7,199 | 1 | result screen | 11 | 566,700 |
| 7,799 | 1 | escape | | 566,700 |
| 8,399 | 2 | stage | 1 | 567,000 |
| 13,799 | 2 | boss room | 10 | 590,500 |
| 16,799 | 2 | the boss is beaten | 10 | 791,100 |
| 17,999 | 3 | stage start demo | 0 | 1,039,000 |
| 34,199 | 3 | boss room, the boss comes | 10 | 1,103,600 |
| 68,399 | 3 | the boss is beaten | 10 | 4,305,700 |
| 69,599 | 4 | stage start demo | 0 | 4,681,600 |
| 75,599 | 4 | boss room, the boss comes | 11 | 4,735,000 |
| 79,199 | 4 | the boss is beaten | 11 | 5,135,000 |
| 80,399 | 5 | stage start demo | 0 | 5,531,900 |
| 85,799 | 5 | boss room, the boss comes | 10 | 5,886,900 |
| 88,199 | 5 | the boss is beaten | 10 | 6,387,300 |
| 89,999 | 6 | stage start demo | 0 | 6,808,900 |
| 99,599 | 6 | boss room | 10 | 6,862,100 |
| 102,599 | 6 | the boss is beaten | 10 | 7,806,300 |
| 103,799 | 7 | the last boss comes | | 8,223,200 |
| 104,999 | 7 | the last boss is beaten | | 9,723,200 |
| 105,599 | 7 | result screen | | 10,249,800 |
| 106,199 | | ending, scene 1 | | |
| 106,799 | | ending, scene 2 | | |
| 107,399 | | staff roll | | |
| 107,999 | 1 | a new game: stage start demo | 0 | 0 |

The stage 3 boss took the longest (about nine and a half minutes of game time): its eight legs must all be shot
off, and the autopilot does not move in a boss room.

After the staff roll the run went on by itself through the title and the menus and had reached stage 4 of a
second game when its time was up (frame 148,078).

## Under the real rules

The same autopilot with none of the test switches (damage on, the time limit running, the starting gun, normal
damage, NORMAL difficulty; `data/autoplay_real.sh`, 60,896 frames):

- Stage 1: quota met (11 rescued), exit reached, the boss beaten by frame 10,799 with one life left of three;
  result screen; on to stage 2 with 1,121,500 points.
- Stage 2: quota met and the boss room reached every time, but the boss killed it every time: it went through
  GAME OVER and CONTINUE? YES five times (the score's last digit counted 1 to 5), each time starting the stage
  again, and was in the boss room for the sixth time when the run's time was up.

So a player that never dodges gets through the first stage and its boss and no further.

With one more ability, circling the nearest part of the boss at a distance (`AS_AUTODODGE=1`, 146,679 frames):

- Stage 1 and its boss with two lives left; stage 2, and its boss beaten on the fourth attempt (three times
  through GAME OVER and CONTINUE? YES, each starting the stage again); result screen; stage 3 reached at frame
  55,799.
- Stage 3, first tries: it fell into a pit at the same place on every attempt. A fall log (`AS_PADLOG=1`) showed
  that this was the autopilot's own step: its "wander when stuck" move looked for floor only at a point far
  ahead, which lay beyond the corner of a pit. The floor there is whole, with a clean rim (`AS_FLOORMAP=-853,52,1`
  prints it); nothing in the game pushed the player.
- Stage 3, with every step checked for floor (278,664 frames from the stage's start): no more falls. On each of
  nine attempts it met the quota (10 rescued) and was on its way to the exit when the time ran out (TIME OVER,
  a life lost, the stage begun again). It needs about 16,000 frames for this stage (measured in the run without a
  time limit); the limit is 10,800.

- Stage 3, choosing the prisoner with the shortest walk (not the nearest in a straight line): the stage done
  in about 5,400 frames, half its time limit; its boss beaten at the first attempt with all three lives; result
  screen; stage 4 reached with 2,399,000 points.
- Stage 4: the quota met and the boss room reached on every attempt, usually with one life left, and the boss
  (machine guns, the wide laser, homing beams, the spark bomb) killed it within about ten seconds every time, in
  more than twenty attempts, whether it circled at 650 or at 1,000 (`AS_AUTODIST`).

So under the real rules this autopilot finishes three stages and their bosses, with continues, and stops at the
fourth boss. It is a simple test player: it does not look at shots or beams at all. This is not evidence either
way about whether a person can finish the game; it does show the first three stages and bosses, the game over,
continue, time over and restart paths working under the real rules, over several hundred thousand frames.

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
