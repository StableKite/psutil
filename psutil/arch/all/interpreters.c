/* No process-global Python references: each native module owns its exceptions.
 */
#include <Python.h>
#include <errno.h>
#include "init.h"

#if defined(PSUTIL_WINDOWS) || defined(PSUTIL_LINUX)
PSUTIL_THREAD_LOCAL psutil_flags psutil_detached_flags = {0, 0};

#ifdef PSUTIL_CONTEXTVARS
/* Owned by the interpreter dictionary, not by a process-global C pointer.
 * Duplicate module instances in one interpreter share the logical binding key.
 */
static PyObject *
get_context_var(int create) {
    PyThreadState *thread = PyThreadState_GetUnchecked();
    PyObject *dictionary;
    PyObject *key;
    PyObject *candidate = NULL;
    PyObject *result = NULL;
    int status;
    if (thread == NULL)
        return NULL;
    dictionary = PyInterpreterState_GetDict(
        PyThreadState_GetInterpreter(thread)
    );
    if (dictionary == NULL)
        return NULL;
    key = PyUnicode_FromString("_stablekite_psutil_native_context_v1");
    if (key == NULL)
        return NULL;
    if (create) {
        candidate = PyContextVar_New("psutil.native.call", NULL);
        if (candidate == NULL) {
            Py_DECREF(key);
            return NULL;
        }
        status = PyDict_SetDefaultRef(dictionary, key, candidate, &result);
    }
    else {
        status = PyDict_GetItemRef(dictionary, key, &result);
    }
    Py_XDECREF(candidate);
    Py_DECREF(key);
    if (status < 0)
        return NULL;
    return result;
}
#endif

psutil_flags
psutil_context_flags(void) {
#ifdef PSUTIL_CONTEXTVARS
    psutil_flags flags = {0, 0};
    PyObject *saved_error;
    PyObject *key;
    PyObject *module = NULL;
    psutil_module_state *state;
    int saved_errno = errno;
#ifdef PSUTIL_WINDOWS
    DWORD saved_windows_error = GetLastError();
#endif
    if (PyThreadState_GetUnchecked() == NULL)
        return psutil_detached_flags;
    /* Debugging must not replace an API's active exception. */
    saved_error = PyErr_GetRaisedException();
    key = get_context_var(0);
    if (key != NULL && PyContextVar_Get(key, NULL, &module) == 0
        && module != NULL && PyModule_Check(module))
    {
        state = PyModule_GetState(module);
        if (state != NULL) {
            PSUTIL_STATE_LOCK(state);
            flags.debug = state->debug;
            flags.testing = state->testing;
            PSUTIL_STATE_UNLOCK(state);
        }
    }
    Py_XDECREF(module);
    Py_XDECREF(key);
    PyErr_SetRaisedException(saved_error);
    // Merely reading a logging flag must preserve the syscall failure that
    // the caller is about to convert into an OSError.
    errno = saved_errno;
#ifdef PSUTIL_WINDOWS
    SetLastError(saved_windows_error);
#endif
    return flags;
#else
    return psutil_detached_flags;
#endif
}

static int
context_enter(
    PyObject *module, psutil_call_context *context, int require_ready
) {
    psutil_module_state *state = PyModule_GetState(module);
    if (state == NULL)
        return -1;
    PSUTIL_STATE_LOCK(state);
    if (require_ready && !state->ready) {
        PSUTIL_STATE_UNLOCK(state);
        PyErr_SetString(PyExc_RuntimeError, "psutil native module is closed");
        return -1;
    }
#ifndef PSUTIL_CONTEXTVARS
    context->previous = psutil_detached_flags;
    psutil_detached_flags.debug = state->debug;
    psutil_detached_flags.testing = state->testing;
#endif
    PSUTIL_STATE_UNLOCK(state);
#ifdef PSUTIL_CONTEXTVARS
    context->key = state->context_var;
    Py_INCREF(context->key);
    context->token = PyContextVar_Set(context->key, module);
    if (context->token == NULL) {
        Py_DECREF(context->key);
        return -1;
    }
#endif
    return 0;
}

int
psutil_context_enter(PyObject *module, psutil_call_context *context) {
    return context_enter(module, context, 1);
}

int
psutil_context_enter_initializing(
    PyObject *module, psutil_call_context *context
) {
    return context_enter(module, context, 0);
}

int
psutil_context_leave(psutil_call_context *context) {
#ifdef PSUTIL_CONTEXTVARS
    PyObject *saved_error = PyErr_GetRaisedException();
    int status = PyContextVar_Reset(context->key, context->token);
    Py_DECREF(context->token);
    Py_DECREF(context->key);
    if (saved_error != NULL) {
        PyErr_SetRaisedException(saved_error);
        return 0;
    }
    return status;
#else
    psutil_detached_flags = context->previous;
    return 0;
#endif
}

static int
add_exception(
    PyObject *module,
    const char *name,
    const char *qualname,
    PyObject **destination
) {
    PyObject *exception = PyErr_NewException(qualname, NULL, NULL);
    if (exception == NULL)
        return -1;
    *destination = exception;
    Py_INCREF(exception);
    if (PyModule_AddObject(module, name, exception) < 0) {
        Py_DECREF(exception);
        return -1;
    }
    return 0;
}

int
psutil_module_setup(PyObject *module) {
    psutil_module_state *state = PyModule_GetState(module);
    if (state == NULL)
        return -1;
    state->debug = getenv("PSUTIL_DEBUG") != NULL;
    state->testing = getenv("PSUTIL_TESTING") != NULL;
#ifdef PSUTIL_CONTEXTVARS
    state->context_var = get_context_var(1);
    if (state->context_var == NULL)
        return -1;
#endif
#ifdef PSUTIL_WINDOWS
    if (add_exception(
            module,
            "TimeoutExpired",
            "_psutil_windows.TimeoutExpired",
            &state->exception
        )
        < 0)
        return -1;
    if (add_exception(
            module,
            "TimeoutAbandoned",
            "_psutil_windows.TimeoutAbandoned",
            &state->exception2
        )
        < 0)
        return -1;
#else
    if (add_exception(
            module,
            "ZombieProcessError",
            "_psutil_posix.ZombieProcessError",
            &state->exception
        )
        < 0)
        return -1;
#endif
    return 0;
}

int
psutil_module_ready(PyObject *module) {
    psutil_module_state *state = PyModule_GetState(module);
    PSUTIL_STATE_LOCK(state);
    state->ready = 1;
    PSUTIL_STATE_UNLOCK(state);
    return 0;
}

int
psutil_module_traverse(PyObject *module, visitproc visit, void *arg) {
    psutil_module_state *state = PyModule_GetState(module);
    if (state == NULL)
        return 0;
    Py_VISIT(state->exception);
    Py_VISIT(state->exception2);
    Py_VISIT(state->context_var);
    return 0;
}

int
psutil_module_clear(PyObject *module) {
    psutil_module_state *state = PyModule_GetState(module);
    if (state == NULL)
        return 0;
    PSUTIL_STATE_LOCK(state);
    state->ready = 0;
    PSUTIL_STATE_UNLOCK(state);
#ifdef PSUTIL_WINDOWS
    psutil_loadavg_clear(state);
#endif
    Py_CLEAR(state->exception);
    Py_CLEAR(state->exception2);
    Py_CLEAR(state->context_var);
    return 0;
}

void
psutil_module_free(void *module) {
    psutil_module_clear((PyObject *)module);
}

PyObject *
psutil_get_debug(PyObject *self, PyObject *args) {
    psutil_module_state *state = PyModule_GetState(self);
    int debug;
    PSUTIL_STATE_LOCK(state);
    debug = state->debug;
    PSUTIL_STATE_UNLOCK(state);
    return PyBool_FromLong(debug);
}

int
psutil_heap_first_warning(PyObject *self) {
    psutil_module_state *state = PyModule_GetState(self);
    int first;
    PSUTIL_STATE_LOCK(state);
    first = !state->heap_warned;
    state->heap_warned = 1;
    PSUTIL_STATE_UNLOCK(state);
    return first;
}
#endif
