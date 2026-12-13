#!/bin/bash
# shots.sh <outdir>: in-level frames from the PC build (same scripted input as the SS1 run)
set -e; cd ~/alientrilogy/Alien-Trilogy-Remastered; mkdir -p "$1"; cd "$1"
export AT_ROOT=$HOME/alientrilogy/Alien-Trilogy-Remastered
AT_HEADLESS=1 AT_FAST=1 AT_STAGES=1 AT_KEYS=60:27,120:27,180:27,240:27,300:27,360:27,500:13,620:13,740:13,860:13,1000:13,1100:13 \
AT_PAD=1300:1024,1500:512,1560:0,1600:8192,1700:0,1800:4096,2100:0 AT_SHOTS=1400,1650,1900,2150 AT_FRAMES=2200 \
timeout 600 $AT_ROOT/decompilation/cpp/build/alientrilogy 2>&1 | grep -E "stages|ms CPU" | tail -3
