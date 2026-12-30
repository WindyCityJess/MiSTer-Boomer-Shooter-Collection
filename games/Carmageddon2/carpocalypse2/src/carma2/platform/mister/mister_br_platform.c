/* The MiSTer platform (mister.h): BRender's image loader asks for a section's protection. WindyCityJess, 2026-12-29. */
#include "br_platform.h"

#include <sys/mman.h>

void PDMapImageSection(void* base, size_t size, br_uint_32 flags) {
    int new_protect = 0;

    if (flags & kMemory_section_read) {
        new_protect |= PROT_READ;
    }
    if (flags & kMemory_section_write) {
        new_protect |= PROT_WRITE;
    }
    if (flags & kMemory_section_executable) {
        new_protect |= PROT_EXEC;
    }
    if (mprotect(base, size, new_protect) != 0) {
        abort();
    }
}
