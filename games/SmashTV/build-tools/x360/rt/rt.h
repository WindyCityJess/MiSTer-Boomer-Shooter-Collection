// rt.h: the host runtime of the translated Xbox 360 program: what rt_main.c, rt_kernel.c and the later parts
// (graphics, sound, input) share. MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
#pragma once
#include "ppc.h"
#include <pthread.h>
#include <stdio.h>

// guest arguments and result of a system call
#define A(n) ((uint32_t)s->r[3 + (n)])
#define RET(v) (s->r[3] = (uint64_t)(uint32_t)(v))

typedef struct GuestThread {
    PPC state;
    uint32_t id, handle, pcr, start, context, startup;
    uint32_t tls[64];
    pthread_t host;
    int exited;
    const char* last_import;
} GuestThread;
extern GuestThread* rt_threads[64];           // every guest thread made, for the report
extern int rt_thread_count;

extern __thread GuestThread* rt_thread;       // the guest thread this host thread runs
extern pthread_mutex_t rt_gil;                // held by the one host thread that runs guest code
extern pthread_cond_t rt_wake;                // broadcast whenever a kernel object a waiter may wait for changed
extern pthread_cond_t rt_cs_wake, rt_gpu_wake, rt_spin_wake;   // see rt_main.c: who wakes whom
extern const char* rt_game_root;              // the unpacked package's folder ("game:\")
extern const char* rt_save_root;              // where the program's own files go
extern int rt_log;
extern unsigned rt_frames;                    // swaps so far (rt_video.c)
extern void (*rt_frame_hook)(void);           // the front end's part of every swap (rt_video.c)
uint64_t rt_now_ns(void);
// rt_state.c: the arcade machine's memory (addresses as the machine counts them, in bits) and saved games
uint8_t* rt_arcade_ptr(uint32_t bit_address);
uint32_t rt_arcade_r16(uint32_t bit_address);
uint32_t rt_arcade_r32(uint32_t bit_address);
void rt_arcade_w16(uint32_t bit_address, uint32_t value);
int rt_state_has_baseline(void);
size_t rt_state_baseline(void);
size_t rt_state_save(const char* path);
int rt_state_load(const char* path);
extern uint32_t rt_main_spin_site;

void rt_fatal(const char* why);               // report and end the program
void rt_yield(void);                          // let another guest thread run
uint64_t rt_now_ns(void);
void rt_imports_mark(void);                   // rt_main.c (RT_IMPORTS)
void rt_kernel_memory(uint32_t* virtual_used, uint32_t* physical_used);
uint32_t rt_alloc_virtual(uint32_t size, uint32_t align);
uint32_t rt_alloc_physical(uint32_t size, uint32_t align);

typedef void (*ImportHandler)(PPC* s);
typedef struct { const char* name; ImportHandler handler; } ImportEntry;
extern const ImportEntry rt_kernel_imports[];  // rt_kernel.c, ended by a null name
extern const ImportEntry rt_video_imports[];   // rt_video.c
extern const ImportEntry rt_xam_imports[];     // rt_xam.c
extern const ImportEntry rt_audio_imports[];   // rt_audio.c
uint32_t rt_new_plain_handle(void);            // a handle that is always signaled (rt_kernel.c)
