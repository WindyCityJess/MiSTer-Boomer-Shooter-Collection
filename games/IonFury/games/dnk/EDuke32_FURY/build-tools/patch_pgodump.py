import sys
p = sys.argv[1]; s = open(p, encoding='utf-8').read()
if 'MISTER_PGO_GEN' in s: print('already'); sys.exit()
old = 'void G_GameExit(const char *msg)\n{\n'
new = '''#ifdef MISTER_PGO_GEN
extern "C" void __gcov_dump(void);
#endif
void G_GameExit(const char *msg)
{
#ifdef MISTER_PGO_GEN
    // profile-guided build, training run: write the counts before the shutdown
    __gcov_dump();
    LOG_F(INFO, "mister: PGO counts written");
#endif
'''
assert s.count(old) == 1
open(p, 'w', encoding='utf-8').write(s.replace(old, new)); print('patched')
