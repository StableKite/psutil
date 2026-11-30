/*
 * Copyright (c) 2009, Giampaolo Rodola'. All rights reserved.
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

// Linux-specific functions.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#include <Python.h>
#include <linux/ethtool.h>  // DUPLEX_*

#include "arch/all/init.h"

// May happen on old RedHat versions, see:
// https://github.com/giampaolo/psutil/issues/607
#ifndef DUPLEX_UNKNOWN
#define DUPLEX_UNKNOWN 0xff
#endif

#ifdef PSUTIL_HAS_IOPRIO
PSUTIL_WRAP(psutil_proc_ioprio_get)
#endif
#ifdef PSUTIL_HAS_IOPRIO
PSUTIL_WRAP(psutil_proc_ioprio_set)
#endif
#ifdef PSUTIL_HAS_CPU_AFFINITY
PSUTIL_WRAP(psutil_proc_cpu_affinity_get)
#endif
#ifdef PSUTIL_HAS_CPU_AFFINITY
PSUTIL_WRAP(psutil_proc_cpu_affinity_set)
#endif
PSUTIL_WRAP(psutil_disk_partitions)
PSUTIL_WRAP(psutil_net_if_duplex_speed)
#ifdef PSUTIL_HAS_HEAP_INFO
PSUTIL_WRAP(psutil_heap_info)
#endif
#ifdef PSUTIL_HAS_HEAP_TRIM
PSUTIL_WRAP(psutil_heap_trim)
#endif
PSUTIL_WRAP(psutil_linux_sysinfo)
PSUTIL_WRAP(psutil_check_pid_range)
PSUTIL_WRAP(psutil_set_debug)
PSUTIL_WRAP(psutil_get_debug)

static PyMethodDef mod_methods[] = {
// --- per-process functions
#ifdef PSUTIL_HAS_IOPRIO
    {"proc_ioprio_get", psutil_wrapped_psutil_proc_ioprio_get, METH_VARARGS},
    {"proc_ioprio_set", psutil_wrapped_psutil_proc_ioprio_set, METH_VARARGS},
#endif
#ifdef PSUTIL_HAS_CPU_AFFINITY
    {"proc_cpu_affinity_get",
     psutil_wrapped_psutil_proc_cpu_affinity_get,
     METH_VARARGS},
    {"proc_cpu_affinity_set",
     psutil_wrapped_psutil_proc_cpu_affinity_set,
     METH_VARARGS},
#endif
    // --- system related functions
    {"disk_partitions", psutil_wrapped_psutil_disk_partitions, METH_VARARGS},
    {"net_if_duplex_speed",
     psutil_wrapped_psutil_net_if_duplex_speed,
     METH_VARARGS},
#ifdef PSUTIL_HAS_HEAP_INFO
    {"heap_info", psutil_wrapped_psutil_heap_info, METH_VARARGS},
#endif
#ifdef PSUTIL_HAS_HEAP_TRIM
    {"heap_trim", psutil_wrapped_psutil_heap_trim, METH_VARARGS},
#endif

    // --- linux specific
    {"linux_sysinfo", psutil_wrapped_psutil_linux_sysinfo, METH_VARARGS},
    // --- others
    {"check_pid_range", psutil_wrapped_psutil_check_pid_range, METH_VARARGS},
    {"set_debug", psutil_wrapped_psutil_set_debug, METH_VARARGS},
    {"_get_debug", psutil_wrapped_psutil_get_debug, METH_NOARGS},
    {NULL, NULL, 0, NULL}
};


static int
psutil_populate(PyObject *mod) {
    if (psutil_posix_add_constants(mod) != 0)
        return -1;
    if (psutil_posix_add_methods(mod) != 0)
        return -1;

    if (PyModule_AddIntConstant(mod, "version", PSUTIL_VERSION))
        return -1;
    if (PyModule_AddIntConstant(mod, "DUPLEX_HALF", DUPLEX_HALF))
        return -1;
    if (PyModule_AddIntConstant(mod, "DUPLEX_FULL", DUPLEX_FULL))
        return -1;
    if (PyModule_AddIntConstant(mod, "DUPLEX_UNKNOWN", DUPLEX_UNKNOWN))
        return -1;

    return 0;
}

static int
psutil_exec(PyObject *mod) {
    psutil_call_context context;
    int result;
    int left;
    if (psutil_module_setup(mod) < 0)
        return -1;
    if (psutil_context_enter_initializing(mod, &context) < 0)
        return -1;
    result = psutil_populate(mod);
    left = psutil_context_leave(&context);
    if (result < 0 || left < 0)
        return -1;
    return psutil_module_ready(mod);
}

static PyModuleDef_Slot psutil_slots[] = {
    {Py_mod_exec, psutil_exec},
#ifdef PSUTIL_CONTEXTVARS
    {Py_mod_multiple_interpreters, Py_MOD_PER_INTERPRETER_GIL_SUPPORTED},
#endif
#ifdef Py_mod_gil
    {Py_mod_gil, Py_MOD_GIL_NOT_USED},
#endif
    {0, NULL}
};

static struct PyModuleDef moduledef = {
    PyModuleDef_HEAD_INIT,
    "_psutil_linux",
    NULL,
    sizeof(psutil_module_state),
    mod_methods,
    psutil_slots,
    psutil_module_traverse,
    psutil_module_clear,
    psutil_module_free
};

PyMODINIT_FUNC
PyInit__psutil_linux(void) {
    return PyModuleDef_Init(&moduledef);
}
