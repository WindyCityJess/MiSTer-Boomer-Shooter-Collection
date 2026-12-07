"""Corridor 8's sounds and music from Freedoom (BSD-3-Clause), and the asset spreadsheet.

The 1996 prototype shipped with DOOM's sounds as placeholders (every ds*.wav) and no music.
Freedoom (https://freedoom.github.io/) remakes every DOOM sound and music lump under the same
names, so its sounds drop in file for file, and its Phase 2 level tracks (standard MIDI in the
WAD) become the level music. The spreadsheet lists every sound the game refers to (corr7.ini
[SOUNDS] and the weapons' SAMPLE lines), every file in the set, and the music slots, with the
Freedoom credits, so a better sound or track replaces a row by its file name.

usage: c8_audio.py <set folder> <freedoom-0.13.0.zip> <spreadsheet.xlsx> [--no-write]
  writes wavs/*.wav (and the same files next to them, where the game also looks), music/*.mid,
  music/CREDITS-MUSIC.txt + COPYING-freedoom.txt, and the spreadsheet. The DOOM placeholders of
  the set go to <set>/../../../data/orig/wavs_doom/ once (staging only; not shipped)."""
import os, re, struct, sys, wave, zipfile, shutil
from openpyxl import Workbook
from openpyxl.styles import Font, PatternFill, Alignment
from openpyxl.utils import get_column_letter

SET, ZIP, XLSX = sys.argv[1], sys.argv[2], sys.argv[3]
WRITE = '--no-write' not in sys.argv

z = zipfile.ZipFile(ZIP)
root = z.namelist()[0].split('/')[0]
def lumps(wad):
    d = z.read(root + '/' + wad); ident, n, off = struct.unpack_from('<4sii', d, 0); L = {}
    for i in range(n):
        p, size, name = struct.unpack_from('<ii8s', d, off + 16 * i)
        L[name.rstrip(b'\0').decode('latin1')] = d[p:p + size]
    return L
FD2 = lumps('freedoom2.wad')
credits = z.read(root + '/CREDITS-MUSIC.txt').decode('utf-8-sig', 'replace')
copying = z.read(root + '/COPYING.txt').decode('utf-8-sig', 'replace')

# ---- the game's sound references: corr7.ini [SOUNDS] (index -> file, role) and the weapons' SAMPLE
ini = open(os.path.join(SET, 'corr7.ini'), encoding='latin1').read()
refs = {}   # upper file name -> list of (where, role)
sec = ''
desc = {}
for line in ini.splitlines():
    m = re.match(r'\s*\[(\w+)\]', line)
    if m: sec = m.group(1); continue
    m = re.match(r'\s*(\w+)\s*=\s*(.+?)\s*$', line)
    if not m: continue
    k, v = m.group(1), m.group(2)
    if sec == 'SOUNDS' and k.startswith('SOUNDDESC'): desc[k[9:]] = v
    if sec == 'SOUNDS' and k.startswith('SOUNDFILE'):
        refs.setdefault(v.upper(), []).append(('[SOUNDS] %s (sound %s)' % (k, k[9:]), desc.get(k[9:], '')))
    if sec.startswith('WEAPON') and k == 'WEAPNAME': wname = v
    if sec.startswith('WEAPON') and k == 'SAMPLE':
        refs.setdefault(v.upper(), []).append(('[%s] SAMPLE' % sec, 'firing: ' + wname))

# ---- the roles of DOOM's sound lumps (what the placeholder was; Freedoom's remake has the same role)
ROLE = {
 'DSBAREXP': 'barrel explosion', 'DSBDCLS': 'blazing door close', 'DSBDOPN': 'blazing door open', 'DSBFG': 'BFG fire',
 'DSBGACT': 'imp active', 'DSBGDTH1': 'imp death 1', 'DSBGDTH2': 'imp death 2', 'DSBGSIT1': 'imp sight 1', 'DSBGSIT2': 'imp sight 2',
 'DSBRSDTH': 'baron death', 'DSBRSSIT': 'baron sight', 'DSCACDTH': 'cacodemon death', 'DSCACSIT': 'cacodemon sight', 'DSCLAW': 'claw attack',
 'DSCYBDTH': 'cyberdemon death', 'DSCYBSIT': 'cyberdemon sight', 'DSDMACT': 'demon active', 'DSDMPAIN': 'demon pain',
 'DSDORCLS': 'door close', 'DSDOROPN': 'door open', 'DSFIRSHT': 'fireball shot', 'DSFIRXPL': 'fireball explosion', 'DSGETPOW': 'powerup pickup',
 'DSHOOF': 'hoof step', 'DSITEMUP': 'item pickup', 'DSITMBK': 'item respawn', 'DSMETAL': 'metal step', 'DSNOWAY': 'blocked / no way',
 'DSOOF': 'player lands hard', 'DSPDIEHI': 'player death (high health)', 'DSPISTOL': 'pistol shot', 'DSPLASMA': 'plasma shot',
 'DSPLDETH': 'player death', 'DSPLPAIN': 'player pain', 'DSPODTH1': 'zombieman death 1', 'DSPODTH2': 'zombieman death 2', 'DSPODTH3': 'zombieman death 3',
 'DSPOPAIN': 'monster pain', 'DSPOSACT': 'zombieman active', 'DSPOSIT1': 'zombieman sight 1', 'DSPOSIT2': 'zombieman sight 2', 'DSPOSIT3': 'zombieman sight 3',
 'DSPSTART': 'platform start', 'DSPSTOP': 'platform stop', 'DSPUNCH': 'punch', 'DSRLAUNC': 'rocket launch', 'DSRXPLOD': 'rocket explosion',
 'DSSAWFUL': 'chainsaw full', 'DSSAWHIT': 'chainsaw hit', 'DSSAWIDL': 'chainsaw idle', 'DSSAWUP': 'chainsaw start', 'DSSGCOCK': 'shotgun cock',
 'DSSGTATK': 'sergeant attack', 'DSSGTDTH': 'sergeant death', 'DSSGTSIT': 'sergeant sight', 'DSSHOTGN': 'shotgun shot', 'DSSKLATK': 'lost soul attack',
 'DSSKLDTH': 'lost soul death', 'DSSLOP': 'gib / gore', 'DSSPIDTH': 'spider death', 'DSSPISIT': 'spider sight', 'DSSTNMOV': 'platform moving',
 'DSSWTCHN': 'switch on', 'DSSWTCHX': 'switch off', 'DSTELEPT': 'teleport', 'DSTINK': 'tink', 'DSWPNUP': 'weapon pickup',
}

# ---- the music slots: Freedoom Phase 2 (freedoom2.wad) tracks, their credits from CREDITS-MUSIC.txt
MUSIC = [('title', 'the menus (title)', 'D_DM2TTL', 'Phase 2 Title'), ('inter', 'between missions', 'D_DM2INT', 'Phase 2 Intermission')]
MAPLUMP = ['D_RUNNIN', 'D_STALKS', 'D_COUNTD', 'D_BETWEE', 'D_DOOM', 'D_THE_DA', 'D_SHAWN', 'D_DDTBLU', 'D_IN_CIT', 'D_DEAD']
for i, l in enumerate(MAPLUMP, 1):
    MUSIC.append(('level%02d' % i, 'mission %d (ABLEV%d.MAP)' % (i, i), l, 'MAP%02d' % i))
def credit(slot):
    phase2 = credits.split('--Phase 2--', 1)[1].split('--', 1)[0] if '--Phase 2--' in credits else credits
    for line in phase2.splitlines():
        s = line.strip()
        if slot.startswith('Phase 2 ') and s.startswith(slot[8:] + ':'): return s.split(':', 1)[1].strip()
        if s.startswith(slot + ':'): return s.split(':', 1)[1].strip()
    return ''

# ---- write the sounds (DMX lump -> 8-bit unsigned mono WAV) and the music (standard MIDI as in the WAD)
def dmx_to_wav(lump, path):
    fmt, rate, n = struct.unpack_from('<HHI', lump, 0)
    assert fmt == 3, fmt
    pcm = lump[8:8 + n]
    if n > 32: pcm = pcm[16:-16]   # DMX pads 16 samples each side
    with wave.open(path, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(1); w.setframerate(rate); w.writeframes(pcm)
    return rate, len(pcm) / float(rate)

present = sorted(f for f in os.listdir(os.path.join(SET, 'wavs')) if f.lower().endswith('.wav'))
orig_dir = os.path.normpath(os.path.join(SET, '..', '..', '..', 'data', 'orig', 'wavs_doom'))   # the game folder's data/ (2026-12-05 layout)
rows = []
if WRITE and not os.path.isdir(orig_dir):
    os.makedirs(orig_dir)
    for f in present: shutil.copy2(os.path.join(SET, 'wavs', f), os.path.join(orig_dir, f))
    print('DOOM placeholders kept in', orig_dir)
for f in present:
    name = f[:-4].upper()
    lump = FD2.get(name)
    rate = secs = None
    if lump is not None and WRITE:
        rate, secs = dmx_to_wav(lump, os.path.join(SET, 'wavs', f))
        shutil.copy2(os.path.join(SET, 'wavs', f), os.path.join(SET, f))
    elif lump is not None:
        fmt, rate, n = struct.unpack_from('<HHI', lump, 0); secs = max(n - 32, 0) / float(rate)
    r = refs.get(name, [])
    rows.append([f, 'yes' if r else 'no', '; '.join(w for w, _ in r), '; '.join(x for _, x in r if x), ROLE.get(name, ''),
                 'DOOM (id Software) ' + name, ('Freedoom 0.13 freedoom2.wad ' + name) if lump is not None else 'NOT IN FREEDOOM: placeholder kept',
                 rate or '', round(secs, 2) if secs else '', 'BSD-3-Clause (Freedoom)' if lump is not None else ''])
if WRITE:
    md = os.path.join(SET, 'music'); os.makedirs(md, exist_ok=True)
    for slot, where, lump, cslot in MUSIC:
        data = FD2[lump]; assert data[:4] == b'MThd', (lump, data[:4])
        open(os.path.join(md, slot + '.mid'), 'wb').write(data)
    open(os.path.join(md, 'CREDITS-MUSIC.txt'), 'w', encoding='utf-8').write(credits)
    open(os.path.join(md, 'COPYING-freedoom.txt'), 'w', encoding='utf-8').write(copying)
    print('wrote %d sounds, %d music files' % (sum(1 for r in rows if r[6].startswith('Freedoom')), len(MUSIC)))

# ---- the spreadsheet
wb = Workbook()
def sheet(title, header, data, widths):
    ws = wb.create_sheet(title) if wb.worksheets and wb.worksheets[0].title != 'Sheet' else wb.active
    ws.title = title
    ws.append(header)
    for c in ws[1]: c.font = Font(bold=True, color='FFFFFF'); c.fill = PatternFill('solid', fgColor='1F4E78'); c.alignment = Alignment(wrap_text=True, vertical='top')
    for r in data: ws.append(r)
    for i, w in enumerate(widths, 1): ws.column_dimensions[get_column_letter(i)].width = w
    ws.freeze_panes = 'A2'
    return ws
sheet('Sounds', ['File (set: wavs/ and the folder)', 'Referenced by the game', 'Where (corr7.ini)', 'Game role', 'Sound role (DOOM lump name)',
                 'Was (prototype placeholder)', 'Filler now', 'Rate Hz', 'Length s', 'Filler license'],
      rows, [26, 11, 34, 28, 26, 30, 36, 9, 9, 22])
mrows = []
for slot, where, lump, cslot in MUSIC:
    mrows.append(['music/%s.mid' % slot, where, 'none (the prototype had no music)', 'Freedoom 0.13 freedoom2.wad ' + lump + ' (' + cslot + ')',
                  credit(cslot), 'BSD-3-Clause (Freedoom)', 'standard MIDI; the core plays it through the engine\'s music driver'])
sheet('Music', ['File (set: music/)', 'Where it plays', 'Was', 'Filler now', 'Track and composer (CREDITS-MUSIC.txt)', 'License', 'Notes'],
      mrows, [20, 28, 30, 44, 60, 22, 50])
notes = [
    ['Corridor 8: Galactic Wars (Capstone, 1996 prototype) audio assets on the MiSTer (jfSW_CORR8 set), 2026-11-24'],
    [''],
    ['Sounds: the prototype played DOOM\'s sounds as placeholders (the ds*.wav files, loaded by corr7.ini [SOUNDS] and the weapons\' SAMPLE lines).'],
    ['They are replaced file for file by Freedoom\'s remakes of the same lumps (same roles, same names), license BSD-3-Clause (music/COPYING-freedoom.txt).'],
    ['Music: the prototype had none. The port (c8port.c) plays music/title.mid in the menus, music/levelNN.mid in mission NN and music/inter.mid'],
    ['between missions, through the engine\'s MIDI music driver; the game\'s own Music Volume slider sets the volume.'],
    ['To replace a filler: drop a WAV (8-bit or 16-bit mono) or a standard MIDI file with the same name into the set; nothing else changes.'],
    ['Source: build-tools/c8_audio.py (this spreadsheet, the files) from freedoom-0.13.0.zip (https://github.com/freedoom/freedoom/releases).'],
    ['Alternative fillers considered: the sounds of Corridor 7 (Capstone, the predecessor) fit best but are copyrighted game data, not for the set.'],
]
sheet('Notes', ['Notes'], notes, [150])
wb.save(XLSX); print('spreadsheet', XLSX, len(rows), 'sound rows,', len(mrows), 'music rows')
