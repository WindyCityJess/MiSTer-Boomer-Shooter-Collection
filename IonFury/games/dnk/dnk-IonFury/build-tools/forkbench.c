// fork() cost on the MiSTer with a process shaped like the game: ~230 MB of
// touched private memory, 7 idle threads. Measures the fork call, the
// copy-on-write faults the parent then pays for writing K pages, and the
// child's exit (reaped).
#define _GNU_SOURCE
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static void *idle(void *a) { for (;;) pause(); return a; }

int main(int argc, char **argv)
{
    size_t const big = (argc > 1 ? atoi(argv[1]) : 230) * 1024u * 1024u;
    int const pages_written = argc > 2 ? atoi(argv[2]) : 1000;
    int const rounds = 20;
    cpu_set_t cpu0, cpu1;
    CPU_ZERO(&cpu0); CPU_SET(0, &cpu0);
    CPU_ZERO(&cpu1); CPU_SET(1, &cpu1);
    sched_setaffinity(0, sizeof(cpu0), &cpu0);
    for (int i = 0; i < 7; i++) { pthread_t t; pthread_create(&t, NULL, idle, NULL); }

    unsigned char *mem = malloc(big);
    memset(mem, 1, big);
    unsigned char *shared = mmap(NULL, 1 << 20, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    unsigned char *child_work = malloc(2 << 20);
    memset(child_work, 1, 2 << 20);

    double t_fork = 0, t_cow = 0, t_wait = 0, t_child = 0;
    for (int r = 0; r < rounds; r++)
    {
        double const t0 = now();
        pid_t const pid = fork();
        if (pid == 0)
        {
            sched_setaffinity(0, sizeof(cpu1), &cpu1);
            double const c0 = now();
            // the renderer's writes: a frame buffer's worth of pages
            for (int i = 0; i < (2 << 20); i += 4096) child_work[i] = r;
            ((double *)shared)[0] = now() - c0;
            _exit(0);
        }
        double const t1 = now();
        // the game logic's writes while the child lives
        size_t const stride = big / pages_written;
        for (int i = 0; i < pages_written; i++) mem[(size_t)i * stride] = r;
        double const t2 = now();
        int st;
        waitpid(pid, &st, 0);
        double const t3 = now();
        t_fork += t1 - t0; t_cow += t2 - t1; t_wait += t3 - t2; t_child += ((double *)shared)[0];
    }
    printf("%zu MB, %d pages written by the parent: fork %.1f ms, parent's COW writes %.1f ms, wait for exit %.1f ms, child's %d writes %.1f ms\n",
           big >> 20, pages_written, t_fork / rounds, t_cow / rounds, t_wait / rounds, 512, t_child / rounds);
    return 0;
}
