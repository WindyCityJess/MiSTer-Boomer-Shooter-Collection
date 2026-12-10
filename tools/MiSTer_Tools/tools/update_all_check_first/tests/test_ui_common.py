# Shared setup of the scripted UI tests (WindyCityJess, written with AI assistance, 2026-12-04): fakes every dialog
# call, writes only to copies under /tmp/ucf_test and feeds ucf.run_ui() a synthetic analysis (one new Computer core,
# one new Console core), so the tests pass whatever the databases hold today. Run on the MiSTer:
#   python3 tests/test_ui_block.py    (set UCF_DIR if ucf.py is elsewhere)
import configparser
import os
import shutil
import sys

UCF_DIR = os.environ.get('UCF_DIR', '/media/fat/Scripts/.config/update_all_check_first')
WORK = '/tmp/ucf_test'
os.makedirs(WORK, exist_ok=True)
sys.dont_write_bytecode = True  # keep the helper folder clean
sys.path.insert(0, UCF_DIR)
import ucf  # noqa: E402

shutil.copy('/media/fat/downloader.ini', WORK + '/test_downloader.ini')
ucf.MAIN_INI = WORK + '/test_downloader.ini'
ucf.CONF_DIR = WORK + '/conf'
ucf.STATE = WORK + '/conf/blocked.json'
ucf.HISTORY = WORK + '/conf/history.log'
ucf.DEFERRED = WORK + '/conf/deferred.json'
shutil.rmtree(ucf.CONF_DIR, ignore_errors=True)
for p in (ucf.STATE, ucf.DEFERRED):
    if os.path.exists(p):
        os.remove(p)


def filter_terms():
    cp = configparser.ConfigParser(inline_comment_prefixes=(';', '#'), interpolation=None)
    cp.read(ucf.MAIN_INI)
    return cp['mister'].get('filter', '').split() if cp.has_section('mister') else []


def item(term, category, path):
    return {'scope': 'global', 'term': term, 'paths': [path], 'dbs': {'distribution_mister'},
            'db_meta': {'section': 'distribution_mister', 'id': 'distribution_mister', 'ini': ucf.MAIN_INI},
            'category': category, 'label': term, 'all_tag_paths': [path], 'action': 'block'}


def fake_analysis(progress=print):
    return {'global_filter': filter_terms(), 'dbs': [], 'errors': [], 'updates': [], 'auto_new': [],
            'unblockable': [], 'core_additions': [],
            'review': [item('ucftestcore', 'Computer', '_Computer/UcfTestCore_20261204.rbf'),
                       item('ucftestconsole', 'Console', '_Console/UcfTestConsole_20261204.rbf')],
            'shared': [], 'tags_by_path': {},
            # Systems menu (1.3.0): a few console tags, two aliases ('gameboy' stands for gb), one installed file
            'global_tags': {'gb', 'gbc', 'sms', 'gamegear', 'supernintendo'},
            'global_aliases': {'gameboy': {'gb'}, 'sufami': {'supernintendo'}},
            'all_terms': {'gb', 'gbc', 'sms', 'gamegear', 'supernintendo', 'gameboy', 'sufami'},
            'global_installed': {'gb': {'_Console/Gameboy_20260603.rbf'}}}


ucf.analyze = fake_analysis
log = []


def scripted(script):
    def fake(args):
        kind = next(a for a in args if a in ('--menu', '--yesno', '--msgbox', '--textbox', '--checklist'))
        title = args[args.index('--title') + 1]
        log.append('%s %s' % (kind, title))
        if kind == '--msgbox':
            return 0, ''
        exp = script.pop(0)
        assert exp[0] == kind, (exp, kind, title)
        return exp[1], exp[2]
    ucf.dlg = fake
    os.system = lambda c: 0


def category_key(cat):
    return str(ucf.CATEGORY_ORDER.index(cat) + 1)
