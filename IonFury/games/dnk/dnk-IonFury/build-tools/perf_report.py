"""Frame-rate summary of the hybrid cores' diagnostic reports (games/dnk/diagnostics/<Engine>_<date>_<time>.zip,
saved from the OSD's "Save Diagnostic Report"; pacing.csv holds the last 60 seconds, one row a second).

For each report: the set, the video mode, frames a second (avg / worst second / best), the share of frames
shown twice (a frame that missed its field: the picture stutters) or never shown, the game thread's CPU and
the whole of CPU0/CPU1, music, and how often the OSD was open. Rows are also appended to PERF.md's table
when --perf <PERF.md> is given (skipping reports already there).
usage: perf_report.py [--perf PERF.md] <report.zip>..."""
import csv, io, os, re, statistics as st, sys, zipfile

def summarize(path):
    z = zipfile.ZipFile(path)
    summ = z.read('summary.txt').decode('utf-8', 'replace') if 'summary.txt' in z.namelist() else ''
    m = re.search(r'Game data in (\S+)', summ); gset = m.group(1).split('/')[-1] if m else '?'
    m = re.search(r'Video (\S+) (\S+), ([\d.]+) fields', summ); mode = (m.group(1) + ' ' + m.group(2)) if m else '?'
    fps_field = float(m.group(3)) if m else 59.63
    rows = list(csv.DictReader(io.StringIO(z.read('pacing.csv').decode('utf-8', 'replace'))))
    rows = [r for r in rows if float(r['fields']) > 0]
    play = [r for r in rows if r.get('osd_open', '0') == '0'] or rows   # seconds with the OSD closed: play
    fps = [float(r['frames']) * fps_field / float(r['fields']) for r in play]
    frames = sum(float(r['frames']) for r in play) or 1
    twice = 100 * sum(float(r['shown_twice']) for r in play) / frames
    never = 100 * sum(float(r['never_shown']) for r in play) / frames
    gcpu = [float(r['game_cpu'] or 0) for r in play]; c0 = [float(r['cpu0'] or 0) for r in play]; c1 = [float(r['cpu1'] or 0) for r in play]
    music = max(set(r.get('music', '?') for r in play), key=lambda k: sum(1 for r in play if r.get('music') == k))
    osd = 100 * (len(rows) - len(play)) / max(len(rows), 1)
    name = os.path.basename(path)
    m = re.match(r'(\w+?)_(\d{4})(\d\d)(\d\d)_(\d\d)(\d\d)', name)
    when = '%s-%s-%s %s:%s' % m.groups()[1:6] if m else '?'
    return dict(report=name, when=when, set=gset, mode=mode, seconds=len(play), fps=st.mean(fps), fps_min=min(fps), fps_max=max(fps),
                twice=twice, never=never, gcpu=st.mean(gcpu), gcpu_max=max(gcpu), cpu0=st.mean(c0), cpu1=st.mean(c1), music=music, osd=osd)

def row(s):
    return '| %(when)s | %(set)s | %(mode)s | %(fps).1f | %(fps_min).1f | %(fps_max).1f | %(twice).0f%% | %(never).0f%% | %(gcpu).0f%% (max %(gcpu_max).0f%%) | %(cpu0).0f%% / %(cpu1).0f%% | %(music)s | %(report)s |' % s

HEADER = ('| When | Set | Mode | fps avg | worst s | best s | shown twice | never shown | game thread CPU | CPU0 / CPU1 | music | report |\n'
          '|---|---|---|---|---|---|---|---|---|---|---|---|')

if __name__ == '__main__':
    args = sys.argv[1:]; perf = None
    if args and args[0] == '--perf': perf = args[1]; args = args[2:]
    out = []
    for p in args:
        try: out.append(summarize(p))
        except Exception as e: print(p, 'skipped:', e)
    print(HEADER)
    for s in sorted(out, key=lambda s: s['when']): print(row(s))
    if perf:
        text = open(perf, encoding='utf-8').read() if os.path.exists(perf) else ''
        add = [row(s) for s in sorted(out, key=lambda s: s['when']) if s['report'] not in text]
        if add:
            if '| When | Set |' not in text: text = text.rstrip('\n') + '\n\n' + HEADER + '\n'
            text = text.rstrip('\n') + '\n' + '\n'.join(add) + '\n'
            open(perf, 'w', encoding='utf-8', newline='\n').write(text); print('PERF.md: %d rows added' % len(add))
