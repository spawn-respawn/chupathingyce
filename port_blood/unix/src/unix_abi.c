/* Only native ABI access lives here. In particular kinfo_proc, fenv_t and
 * ucontext_t must come from the FreeBSD headers for the target release. */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <unistd.h>
#ifdef __FreeBSD__
#include <sys/param.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <fenv.h>
#include <ucontext.h>

_Static_assert(MAP_FIXED == 0x10 && MAP_EXCL == 0x4000, "FreeBSD mmap flag ABI");

static int64_t proc_bytes(int selector, int pid, void *buffer, size_t size)
{
    int name[] = { CTL_KERN, KERN_PROC, selector, pid };
    if (sysctl(name, 4, buffer, &size, NULL, 0) != 0)
        return -1;
    return (int64_t)size;
}
#endif

bool chupa_unix_freebsd(void)
{
#ifdef __FreeBSD__
    return true;
#else
    return false;
#endif
}

int64_t chupa_unix_arguments(void *buffer, size_t size)
{
#ifdef __FreeBSD__
    return proc_bytes(KERN_PROC_ARGS, getpid(), buffer, size);
#else
    (void)buffer; (void)size;
    return -1;
#endif
}

int64_t chupa_unix_executable(void *buffer, size_t size)
{
#ifdef __FreeBSD__
    return proc_bytes(KERN_PROC_PATHNAME, -1, buffer, size);
#else
    (void)buffer; (void)size;
    return -1;
#endif
}

int32_t chupa_unix_resident_pages(void)
{
#ifdef __FreeBSD__
    struct kinfo_proc process;
    if (proc_bytes(KERN_PROC_PID, getpid(), &process, sizeof(process)) == sizeof(process))
        return (int32_t)process.ki_rssize;
#endif
    return -1;
}

void *chupa_unix_mmap(void *address, size_t length, int protection, int flags, int fd, int64_t offset)
{
#ifndef __FreeBSD__
    /* Never pass FreeBSD MAP_EXCL through to an OS where it could be
     * ignored, leaving a destructive MAP_FIXED. */
    if ((flags & 0x4010) == 0x4010) {
#ifdef MAP_FIXED_NOREPLACE
        flags = (flags & ~0x4010) | MAP_FIXED_NOREPLACE;
#else
        errno = ENOTSUP;
        return MAP_FAILED;
#endif
    }
#endif
    return mmap(address, length, protection, flags, fd, offset);
}

struct unix_context { uint64_t pc, frame, stack; };
struct unix_fenv_words { uint32_t control_word, status_word, mxcsr; };

bool chupa_unix_context(const void *context, struct unix_context *out)
{
#if defined(__FreeBSD__) && defined(__x86_64__)
    const mcontext_t *mc = &((const ucontext_t *)context)->uc_mcontext;
    *out = (struct unix_context){ mc->mc_rip, mc->mc_rbp, mc->mc_rsp };
    return true;
#else
    (void)context; (void)out;
    return false;
#endif
}

bool chupa_unix_fenv_read(const void *environment, struct unix_fenv_words *out)
{
#if defined(__FreeBSD__) && defined(__x86_64__)
    const fenv_t *env = environment;
    *out = (struct unix_fenv_words){ env->__x87.__control, env->__x87.__status, env->__mxcsr };
    return true;
#else
    (void)environment; (void)out;
    return false;
#endif
}

bool chupa_unix_fenv_write(void *environment, const struct unix_fenv_words *words)
{
#if defined(__FreeBSD__) && defined(__x86_64__)
    fenv_t *env = environment;
    env->__x87.__control = words->control_word;
    env->__x87.__status = words->status_word;
    env->__mxcsr = words->mxcsr;
    return true;
#else
    (void)environment; (void)words;
    return false;
#endif
}
