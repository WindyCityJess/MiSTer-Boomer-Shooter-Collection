"""MiSTer: the crash at every quit.

G_Shutdown() frees the console (OSD_Cleanup(), osd = nullptr) and then closes
the group files, whose file lookup cache logs its report; the log callback
(engineLogCallback(), baselayer.cpp) wrote that line into the freed console:
SIGSEGV after "Wrote settings.cfg", exit code 139, and the launcher showed
"The game stopped unexpectedly" at every quit. Found with gdb on the SS1,
2026-11-16. The callback now does nothing once the console is gone.
usage: patch_exitcrash.py <eduke32/source>
"""
import os, sys
p = os.path.join(sys.argv[1], 'build/src/baselayer.cpp')
s = open(p, encoding='utf-8').read()
old = '''void engineLogCallback(void *user_data, const loguru::Message &message)
{
    if (!g_useLogCallback)
        return;
'''
new = '''void engineLogCallback(void *user_data, const loguru::Message &message)
{
    // MiSTer: nothing to write to once the console is freed (OSD_Cleanup()
    // comes before uninitgroupfile() in G_Shutdown(), and that logs a line)
    if (!g_useLogCallback || osd == nullptr)
        return;
'''
if new in s:
    print('already patched'); sys.exit(0)
assert s.count(old) == 1
open(p, 'w', encoding='utf-8', newline='\n').write(s.replace(old, new)); print('patched')
