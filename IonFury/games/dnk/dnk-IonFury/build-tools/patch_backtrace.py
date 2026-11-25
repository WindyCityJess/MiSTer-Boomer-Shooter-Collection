"""EDuke32 MiSTer (2026-11-19): a backtrace in the log when the game dies on a signal. The
logger's handler printed "Caught signal: SIGFPE" and nothing else; now the return addresses
follow (backtrace_symbols_fd, async-signal-safe enough), to be resolved against an unstripped
build (wsl_duke.sh debug keeps the symbols): arm-linux-gnueabihf-addr2line -e eduke32.debug -f -C <addr>...
usage: patch_backtrace.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/build/src/loguru.cpp'); s = open(p, encoding='utf-8', newline='').read()
old = '''		write_to_stderr("Caught signal: ");
		write_to_stderr(signal_name);
		write_to_stderr("\\n");
'''
new = '''		write_to_stderr("Caught signal: ");
		write_to_stderr(signal_name);
		write_to_stderr("\\n");
#if defined(MISTER_HYBRID) && LOGURU_STACKTRACES
		// MiSTer: the return addresses, for addr2line against the unstripped build
		{
			void* bt[48];
			int const n = backtrace(bt, 48);
			write_to_stderr("Backtrace (addr2line -e eduke32.debug -f -C):\\n");
			backtrace_symbols_fd(bt, n, 2);
		}
#endif
'''
if new in s:
    print('already'); sys.exit()
assert s.count(old) == 1, 'signal handler not found'
s = s.replace(old, new); open(p, 'w', encoding='utf-8', newline='').write(s); print('patched loguru.cpp (backtrace)')
