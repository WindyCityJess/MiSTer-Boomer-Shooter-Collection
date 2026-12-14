"""CannonBall, the hybrid build's tree on Pinedra: with analog pedals on (config.xml: R2 and L2 as the gas and the
brake), the accelerate and brake buttons work too. The tree read the pedals alone then, and A did not move the car
(seen on the SS1, 2026-12-14). Idempotent. WindyCityJess, 2026-12-14; written with the assistance of AI.

usage: patch_pedal_buttons.py <cannonball tree>"""
import pathlib, sys

p = pathlib.Path(sys.argv[1]) / "src/main/engine/oinputs.cpp"
t = p.read_bytes().decode("latin-1")
nl = "\r\n" if "\r\n" in t else "\n"
old = "            input_brake    = input.a_brake;" + nl
new = (old +
       "            if (input.is_pressed(Input::ACCEL)) input_acc = 0xFF;   /* Pinedra: the buttons too */" + nl +
       "            if (input.is_pressed(Input::BRAKE)) input_brake = 0xFF;" + nl)
if "Pinedra: the buttons too" in t:
    print("oinputs.cpp already")
else:
    assert t.count(old) == 1, t.count(old)
    p.write_bytes(t.replace(old, new).encode("latin-1"))
    print("oinputs.cpp patched")
