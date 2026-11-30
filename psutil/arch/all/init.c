/*
 * Copyright (c) 2009, Giampaolo Rodola'. All rights reserved.
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

// Global names shared by all platforms.

#include <Python.h>

#include "init.h"

#if !defined(PSUTIL_WINDOWS) && !defined(PSUTIL_LINUX)
int PSUTIL_DEBUG = 0;
int PSUTIL_TESTING = 0;
#endif
const int PSUTIL_CONN_NONE = 128;

#if defined(Py_GIL_DISABLED) || defined(PSUTIL_CONTEXTVARS)
PyMutex utxent_lock = {0};
#endif


// Enable or disable PSUTIL_DEBUG messages.
PyObject *
psutil_set_debug(PyObject *self, PyObject *args) {
    PyObject *value;
    int x;

    if (!PyArg_ParseTuple(args, "O", &value))
        return NULL;
    x = PyObject_IsTrue(value);
    if (x < 0) {
        return NULL;
    }
#if defined(PSUTIL_WINDOWS) || defined(PSUTIL_LINUX)
    psutil_module_state *state = PyModule_GetState(self);
    PSUTIL_STATE_LOCK(state);
    state->debug = x != 0;
    PSUTIL_STATE_UNLOCK(state);
#ifndef PSUTIL_CONTEXTVARS
    psutil_detached_flags.debug = x != 0;
#endif
#else
    PSUTIL_DEBUG = x != 0;
#endif
    Py_RETURN_NONE;
}


// Called on module import on all platforms.
int
psutil_setup(void) {
#if !defined(PSUTIL_WINDOWS) && !defined(PSUTIL_LINUX)
    if (getenv("PSUTIL_DEBUG") != NULL)
        PSUTIL_DEBUG = 1;
    if (getenv("PSUTIL_TESTING") != NULL)
        PSUTIL_TESTING = 1;
#endif
    return 0;
}
