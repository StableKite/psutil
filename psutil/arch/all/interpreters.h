/* Module-owned state. Logical call bindings follow Python contexts, including
 * non-stack coroutine resumptions. TLS contains only scalar syscall snapshots.
 */
#ifndef PSUTIL_INTERPRETERS_H
#define PSUTIL_INTERPRETERS_H

#if defined(PSUTIL_WINDOWS) || defined(PSUTIL_LINUX)

#if PY_VERSION_HEX >= 0x030d0000 && !defined(Py_LIMITED_API) \
    && !defined(PYPY_VERSION)
#define PSUTIL_CONTEXTVARS 1
#endif

typedef struct {
    PyObject *exception;
    PyObject *exception2;
    PyObject *context_var;
    int ready;
    int debug;
    int testing;
    int heap_warned;
#ifdef Py_GIL_DISABLED
    PyMutex lock;
#endif
#ifdef PSUTIL_WINDOWS
    struct psutil_loadavg_context *loadavg;
#endif
} psutil_module_state;

typedef struct {
    int debug;
    int testing;
} psutil_flags;

typedef struct {
    PyObject *key;
    PyObject *token;
    psutil_flags previous;
} psutil_call_context;

#if defined(_MSC_VER)
#define PSUTIL_THREAD_LOCAL __declspec(thread)
#else
#define PSUTIL_THREAD_LOCAL __thread
#endif
extern PSUTIL_THREAD_LOCAL psutil_flags psutil_detached_flags;

#ifdef Py_GIL_DISABLED
#define PSUTIL_STATE_LOCK(s) PyMutex_Lock(&(s)->lock)
#define PSUTIL_STATE_UNLOCK(s) PyMutex_Unlock(&(s)->lock)
#else
#define PSUTIL_STATE_LOCK(s)
#define PSUTIL_STATE_UNLOCK(s)
#endif

int psutil_context_enter(PyObject *, psutil_call_context *);
int psutil_context_enter_initializing(PyObject *, psutil_call_context *);
int psutil_context_leave(psutil_call_context *);
psutil_flags psutil_context_flags(void);
int psutil_module_setup(PyObject *);
int psutil_module_ready(PyObject *);
int psutil_module_traverse(PyObject *, visitproc, void *);
int psutil_module_clear(PyObject *);
void psutil_module_free(void *);
PyObject *psutil_get_debug(PyObject *, PyObject *);
int psutil_heap_first_warning(PyObject *);

#define PSUTIL_DEBUG (psutil_context_flags().debug)
#define PSUTIL_TESTING (psutil_context_flags().testing)

#define PSUTIL_WRAP(fn)                                                    \
    static PyObject *psutil_wrapped_##fn(PyObject *self, PyObject *args) { \
        psutil_call_context context;                                       \
        PyObject *result;                                                  \
        if (psutil_context_enter(self, &context) < 0)                      \
            return NULL;                                                   \
        result = fn(self, args);                                           \
        if (psutil_context_leave(&context) < 0) {                          \
            Py_XDECREF(result);                                            \
            return NULL;                                                   \
        }                                                                  \
        return result;                                                     \
    }

#define PSUTIL_WRAP_KEYWORDS(fn)                         \
    static PyObject *psutil_wrapped_##fn(                \
        PyObject *self, PyObject *args, PyObject *kwargs \
    ) {                                                  \
        psutil_call_context context;                     \
        PyObject *result;                                \
        if (psutil_context_enter(self, &context) < 0)    \
            return NULL;                                 \
        result = fn(self, args, kwargs);                 \
        if (psutil_context_leave(&context) < 0) {        \
            Py_XDECREF(result);                          \
            return NULL;                                 \
        }                                                \
        return result;                                   \
    }

#endif

#ifdef PSUTIL_CONTEXTVARS
#define PSUTIL_BEGIN_ALLOW_THREADS                                \
    {                                                             \
        psutil_flags _psutil_saved_flags = psutil_detached_flags; \
        psutil_detached_flags = psutil_context_flags();           \
        Py_BEGIN_ALLOW_THREADS
#define PSUTIL_END_ALLOW_THREADS                 \
    Py_END_ALLOW_THREADS                         \
    psutil_detached_flags = _psutil_saved_flags; \
    }
#else
#define PSUTIL_BEGIN_ALLOW_THREADS Py_BEGIN_ALLOW_THREADS
#define PSUTIL_END_ALLOW_THREADS Py_END_ALLOW_THREADS
#endif
#endif
