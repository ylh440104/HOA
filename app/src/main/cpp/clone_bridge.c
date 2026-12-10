// Thread creation bridge.
//
// Original job: replace musl src/thread/aarch64/clone.s, because Android
// seccomp blocks raw SYS_clone from non-bionic callers, so we call bionic's
// clone() wrapper.
//
// The original version stripped CLONE_SETTLS so the child inherited the
// PARENT'S bionic TPIDR_EL0.  That is fine for pure compute, but bionic keeps
// per-thread state (netd client, getaddrinfo scratch, errno, stack guard) in
// that TLS block.  Two live threads sharing one TLS block makes every bionic
// service call misbehave.  Symptom on device: ArkUI-X's HTTP stack inside the
// HAP could resolve nothing and then connect to nothing:
//     [RuntimeCatalog] DnsFail: Could not resolve hostname
//     [RuntimeCatalog] ConnectFail: Could not connect to server
// while the exact same proxy and URLs worked for every other process.
//
// Fix: when the CALLER is a bionic thread, create the child with bionic's own
// pthread_create(), so bionic builds a correct TLS block for it.  The musl
// start routine is still what runs, and musl code inside the child gets its
// pthread via __musl_bridge_self(), which already handles the "this is a
// bionic thread" case by manufacturing a struct pthread.

#define _GNU_SOURCE
#include <stdint.h>
#include <stddef.h>
#include <unistd.h>
#include <sys/syscall.h>

typedef void *(*musl_start_t)(void *);

// bionic's clone(), used for the musl-thread path.
extern int clone(int (*fn)(void *), void *child_stack, int flags, void *arg,
                 int *parent_tid, void *tls, int *child_tid);

// bionic's pthread_create().  pthread_t is an unsigned long on Android.
extern int pthread_create(unsigned long *thread, const void *attr,
                          void *(*start)(void *), void *arg);

// Non-zero when the current thread is a musl thread: musl's TP points at
// struct pthread whose first field self == TP.
static int current_is_musl(void)
{
    uintptr_t tp;
    __asm__ volatile ("mrs %0, tpidr_el0" : "=r"(tp));
    if (!tp) return 0;
    return *(volatile uintptr_t *)tp == tp;
}

typedef struct {
    musl_start_t fn;
    void *arg;
    pid_t tid;
    volatile int acked;
} hoa_start_ctx;

static void *hoa_bionic_tramp(void *p)
{
    hoa_start_ctx *ctx = (hoa_start_ctx *)p;
    musl_start_t fn = ctx->fn;
    void *arg = ctx->arg;
    ctx->tid = (pid_t)syscall(SYS_gettid);
    __atomic_store_n(&ctx->acked, 1, __ATOMIC_RELEASE);

    fn(arg);
    return NULL;
}

int __clone(musl_start_t func, void *stack, int flags, void *arg,
            int *ptid, void *tls, int *ctid)
{
    (void)stack;
    (void)tls;

    if (!current_is_musl()) {
        hoa_start_ctx ctx;
        ctx.fn = func;
        ctx.arg = arg;
        ctx.tid = -1;
        ctx.acked = 0;

        unsigned long child;
        int rc = pthread_create(&child, NULL, hoa_bionic_tramp, &ctx);
        if (rc == 0) {
            for (int i = 0; i < 200000; i++) {
                if (__atomic_load_n(&ctx.acked, __ATOMIC_ACQUIRE)) break;
                syscall(SYS_sched_yield);
            }
            if (__atomic_load_n(&ctx.acked, __ATOMIC_ACQUIRE) && ctx.tid > 0)
                return (int)ctx.tid;
        }
    }

    int clean_flags = flags & ~(0x00400000 | 0x00080000);
    int ret = clone((int (*)(void *))func, stack, clean_flags, arg,
                    ptid, NULL, ctid);

    if (ret == 0) {
        syscall(SYS_exit, 0);
        __builtin_unreachable();
    }
    return ret;
}
