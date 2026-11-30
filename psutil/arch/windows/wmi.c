/* Copyright (c) 2009, Giampaolo Rodola'. BSD license; see LICENSE. */
#include <Python.h>
#include <windows.h>
#include <pdh.h>
#include "../../arch/all/init.h"

#define LOADAVG_FACTOR_1F 0.9200444146293232478931553241
#define LOADAVG_FACTOR_5F 0.9834714538216174894737477501
#define LOADAVG_FACTOR_15F 0.9944598480048967508795473394
#define SAMPLING_INTERVAL 5

/* The callback owns no Python references and never uses the Python C API.
 * UnregisterWaitEx joins it before the owning module releases this context.
 */
struct psutil_loadavg_context {
    SRWLOCK lock;
    HQUERY query;
    HCOUNTER counter;
    HANDLE event;
    HANDLE wait;
    double values[3];
};

static VOID CALLBACK
loadavg_callback(PVOID opaque, BOOLEAN timedOut) {
    struct psutil_loadavg_context *context = opaque;
    PDH_FMT_COUNTERVALUE value;
    double current;
    if (PdhGetFormattedCounterValue(
            context->counter, PDH_FMT_DOUBLE, NULL, &value
        )
        != ERROR_SUCCESS)
        return;
    current = value.doubleValue;
    AcquireSRWLockExclusive(&context->lock);
    context->values[0] = context->values[0] * LOADAVG_FACTOR_1F
                         + current * (1.0 - LOADAVG_FACTOR_1F);
    context->values[1] = context->values[1] * LOADAVG_FACTOR_5F
                         + current * (1.0 - LOADAVG_FACTOR_5F);
    context->values[2] = context->values[2] * LOADAVG_FACTOR_15F
                         + current * (1.0 - LOADAVG_FACTOR_15F);
    ReleaseSRWLockExclusive(&context->lock);
}

static void
loadavg_free(struct psutil_loadavg_context *context) {
    if (context == NULL)
        return;
    if (context->wait != NULL
        && !UnregisterWaitEx(context->wait, INVALID_HANDLE_VALUE))
    {
        /* A failed join cannot authorize freeing a callback's memory. */
        fprintf(
            stderr,
            "psutil: loadavg callback join failed (%lu); "
            "retaining native context\n",
            GetLastError()
        );
        return;
    }
    if (context->query != NULL)
        PdhCloseQuery(context->query);
    if (context->event != NULL)
        CloseHandle(context->event);
    free(context);
}

void
psutil_loadavg_clear(psutil_module_state *state) {
    struct psutil_loadavg_context *context = state->loadavg;
    state->loadavg = NULL;
    loadavg_free(context);
}

PyObject *
psutil_init_loadavg_counter(PyObject *self, PyObject *args) {
    psutil_module_state *state = PyModule_GetState(self);
    struct psutil_loadavg_context *context;
    const char *failure = NULL;
    DWORD error = 0;
    PSUTIL_STATE_LOCK(state);
    if (state->loadavg != NULL) {
        PSUTIL_STATE_UNLOCK(state);
        Py_RETURN_NONE;
    }
    context = calloc(1, sizeof(*context));
    if (context == NULL) {
        PSUTIL_STATE_UNLOCK(state);
        return PyErr_NoMemory();
    }
    InitializeSRWLock(&context->lock);
    if (PdhOpenQueryW(NULL, 0, &context->query) != ERROR_SUCCESS) {
        failure = "PdhOpenQueryW failed";
        goto error;
    }
    if (PdhAddEnglishCounterW(
            context->query,
            L"\\System\\Processor Queue Length",
            0,
            &context->counter
        )
        != ERROR_SUCCESS)
    {
        failure = "PdhAddEnglishCounterW failed";
        goto error;
    }
    context->event = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (context->event == NULL) {
        error = GetLastError();
        goto error;
    }
    if (PdhCollectQueryDataEx(
            context->query, SAMPLING_INTERVAL, context->event
        )
        != ERROR_SUCCESS)
    {
        failure = "PdhCollectQueryDataEx failed";
        goto error;
    }
    if (!RegisterWaitForSingleObject(
            &context->wait,
            context->event,
            loadavg_callback,
            context,
            INFINITE,
            WT_EXECUTEDEFAULT
        ))
    {
        error = GetLastError();
        goto error;
    }
    state->loadavg = context;
    PSUTIL_STATE_UNLOCK(state);
    Py_RETURN_NONE;
error:
    loadavg_free(context);
    PSUTIL_STATE_UNLOCK(state);
    if (failure != NULL)
        return psutil_runtime_error("%s", failure);
    SetLastError(error);
    return psutil_oserror_wsyscall("loadavg initialization");
}

PyObject *
psutil_get_loadavg(PyObject *self, PyObject *args) {
    psutil_module_state *state = PyModule_GetState(self);
    struct psutil_loadavg_context *context;
    double values[3] = {0, 0, 0};
    PSUTIL_STATE_LOCK(state);
    context = state->loadavg;
    if (context != NULL) {
        AcquireSRWLockShared(&context->lock);
        values[0] = context->values[0];
        values[1] = context->values[1];
        values[2] = context->values[2];
        ReleaseSRWLockShared(&context->lock);
    }
    PSUTIL_STATE_UNLOCK(state);
    return Py_BuildValue("(ddd)", values[0], values[1], values[2]);
}
