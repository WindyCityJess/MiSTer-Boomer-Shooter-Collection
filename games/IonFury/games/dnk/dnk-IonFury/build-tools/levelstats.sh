#!/bin/sh
# Averages of the in-level per-frame profile lines (skips the first 20 s after "Entering:")
awk '
/Entering:/ { t0 = $1 + 0; on = 1; next }
on && / fields at field / && ($1 + 0) > t0 + 20 {
    n++
    for (i = 1; i <= NF; i++) {
        if ($i == "fields" && $(i+1) == "at") f += $(i-1)
        if ($i == "work") w += $(i+1)
        if ($i == "tics" && $(i+1) ~ /^[0-9.]+$/) t += $(i+1)
        if ($i == "drawrooms") d += $(i+1)
        if ($i == "rooms") r += $(i+1)
        if ($i == "masks") m += $(i+1)
    }
    if (!first) first = $1 + 0; last = $1 + 0
}
END {
    if (!n) { print "no frames"; exit }
    printf "frames %d over %.0f s: %.2f fps | work %.0f ms = tics %.0f + drawrooms %.0f (rooms %.0f, masks %.0f) | fields/frame %.1f\n",
        n, last - first, (n - 1) / (last - first), w / n, t / n, d / n, r / n, m / n, f / n
}' /tmp/fury.log
