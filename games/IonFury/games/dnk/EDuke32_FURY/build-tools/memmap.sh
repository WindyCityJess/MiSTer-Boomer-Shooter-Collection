#!/bin/sh
# memmap.sh <pid> : resident memory of a process by mapping (kB), biggest first
P=$1
awk '/^[0-9a-f]+-[0-9a-f]+ /{ split($1, a, "-"); name = $6; if (name == "") name = "[anon " $1 "]"; cur = name }
     /^Rss:/ { rss[cur] += $2 }
     /^Size:/ { size[cur] += $2 }
     END { for (n in rss) if (rss[n] > 512) printf "%8d kB rss %8d kB size  %s\n", rss[n], size[n], n }' /proc/$P/smaps | sort -rn | head -25
echo "--- totals"
grep -E 'VmRSS|RssAnon|VmSize|VmHWM' /proc/$P/status
