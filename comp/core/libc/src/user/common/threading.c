#include "threading.h"

#include <libc/arch.h>
#include <libc/io.h>
#include <libc/syscall.h>
#include <stdlib.h>

static _thread_t thread0;

static _Atomic(_thread_t*) threads[_THREADS_MAX];

static mtx_t entryMutex;

static uint64_t _thread_hash(thrd_t id)
{
    return id % _THREADS_MAX;
}

static bool _thread_insert(_thread_t* thread)
{
    uint64_t index = _thread_hash(thread->id);
    for (uint64_t i = 0; i < _THREADS_MAX; i++)
    {
        uint64_t probe = (index + i) % _THREADS_MAX;
        volatile _thread_t* expected = NULL;
        if (atomic_compare_exchange_strong_explicit(&threads[probe], (_thread_t**)&expected, thread,
                memory_order_release, memory_order_relaxed))
        {
            return false;
        }
    }
    return true;
}

static void _thread_remove(_thread_t* thread)
{
    uint64_t index = _thread_hash(thread->id);
    for (uint64_t i = 0; i < _THREADS_MAX; i++)
    {
        uint64_t probe = (index + i) % _THREADS_MAX;
        _thread_t* current = (_thread_t*)atomic_load_explicit(&threads[probe], memory_order_acquire);
        if (current == thread)
        {
            atomic_store_explicit(&threads[probe], NULL, memory_order_release);
            return;
        }
        if (current == NULL)
        {
            return;
        }
    }
}

static void _thread_init(_thread_t* thread)
{
    thread->self = thread;
    atomic_init(&thread->state, _THREAD_ATTACHED);
    thread->id = 0;
    thread->result = 0;
    thread->err = EOK;
    thread->func = NULL;
    thread->arg = NULL;
    thread->activeRing = NULL;
    thread->hasRing = false;
    thread->envValue = NULL;
}

void _threading_init(void)
{
    for (uint64_t i = 0; i < _THREADS_MAX; i++)
    {
        atomic_init(&threads[i], NULL);
    }
    mtx_init(&entryMutex, mtx_recursive);

    _thread_init(&thread0);
    thread0.id = thrd_current();
    thread0.iofmtIndex = 0;

    _thread_insert(&thread0);

    arch_ctl(ARCH_SET_FS, (uintptr_t)&thread0);
}

_NORETURN static void _thread_entry(_thread_t* thread)
{
    arch_ctl(ARCH_SET_FS, (uintptr_t)thread);

    thrd_exit(thread->func(thread->arg));
}

_thread_t* _thread_new(thrd_start_t func, void* arg)
{
    _thread_t* thread = malloc(sizeof(_thread_t));
    if (thread == NULL)
    {
        return NULL;
    }

    thread->stack = malloc(_THRD_STACK);
    if (thread->stack == NULL)
    {
        free(thread);
        return NULL;
    }

    _thread_init(thread);
    thread->func = func;
    thread->arg = arg;

    mtx_lock(&entryMutex);

    status_t status = syscall3(SYS_THRD_CREATE, &thread->id, (uintptr_t)_thread_entry,
        ((uintptr_t)thread->stack + _THRD_STACK) & ~15ULL, (uintptr_t)thread);
    if (IS_ERR(status))
    {
        errno = ENOMEM;
        mtx_unlock(&entryMutex);
        free(thread->stack);
        free(thread);
        return NULL;
    }

    if (!_thread_insert(thread))
    {
        errno = ENOSPC;
        mtx_unlock(&entryMutex);
        free(thread->stack);
        free(thread);
        return NULL;
    }
    mtx_unlock(&entryMutex);

    return thread;
}

void _thread_free(_thread_t* thread)
{
    _thread_remove(thread);
    if (thread->hasRing)
    {
        ioring_teardown(&thread->ring);
    }
    if (thread->envValue != NULL)
    {
        free(thread->envValue);
    }
    if (thread != &thread0)
    {
        free(thread->stack);
        free(thread);
    }
}

char* _thread_get_iofmt(void)
{
    uint8_t idx = _THREAD_SELF->iofmtIndex;
    _THREAD_SELF->iofmtIndex = (idx + 1) % IOFMT_BUFFERS_MAX;
    return _THREAD_SELF->self->iofmt[idx];
}

_thread_t* _thread_get(thrd_t id)
{
    uint64_t index = _thread_hash(id);
    for (uint64_t i = 0; i < _THREADS_MAX; i++)
    {
        uint64_t probe = (index + i) % _THREADS_MAX;
        _thread_t* thread = (_thread_t*)atomic_load_explicit(&threads[probe], memory_order_acquire);
        if (thread == NULL)
        {
            return NULL;
        }
        if (thread->id == id)
        {
            return thread;
        }
    }
    return NULL;
}
