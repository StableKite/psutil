/*
 * Copyright (c) 2009, Jay Loden, Giampaolo Rodola'. All rights reserved.
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

/*
 * Windows platform-specific module methods for _psutil_windows.
 *
 * List of undocumented Windows NT APIs which are used in here and in
 * other modules:
 * - NtQuerySystemInformation
 * - NtQueryInformationProcess
 * - NtQueryObject
 * - NtSuspendProcess
 * - NtResumeProcess
 */

#include <Python.h>
#include <windows.h>

#include "arch/all/init.h"
#include "arch/windows/init.h"


// ------------------------ Python init ---------------------------

PSUTIL_WRAP_KEYWORDS(psutil_proc_cmdline)
PSUTIL_WRAP(psutil_proc_cpu_affinity_get)
PSUTIL_WRAP(psutil_proc_cpu_affinity_set)
PSUTIL_WRAP(psutil_proc_cwd)
PSUTIL_WRAP(psutil_proc_environ)
PSUTIL_WRAP(psutil_proc_exe)
PSUTIL_WRAP(psutil_proc_io_counters)
PSUTIL_WRAP(psutil_proc_io_priority_get)
PSUTIL_WRAP(psutil_proc_io_priority_set)
PSUTIL_WRAP(psutil_proc_is_suspended)
PSUTIL_WRAP(psutil_proc_kill)
PSUTIL_WRAP(psutil_proc_memory_info)
PSUTIL_WRAP(psutil_proc_memory_maps)
PSUTIL_WRAP(psutil_proc_memory_uss)
PSUTIL_WRAP(psutil_proc_num_handles)
PSUTIL_WRAP(psutil_proc_open_files)
PSUTIL_WRAP(psutil_proc_priority_get)
PSUTIL_WRAP(psutil_proc_priority_set)
PSUTIL_WRAP(psutil_proc_suspend_or_resume)
PSUTIL_WRAP(psutil_proc_threads)
PSUTIL_WRAP(psutil_proc_times)
PSUTIL_WRAP(psutil_proc_username)
PSUTIL_WRAP(psutil_proc_wait)
PSUTIL_WRAP(psutil_proc_info)
PSUTIL_WRAP(psutil_uptime)
PSUTIL_WRAP(psutil_cpu_count_cores)
PSUTIL_WRAP(psutil_cpu_count_logical)
PSUTIL_WRAP(psutil_cpu_freq)
PSUTIL_WRAP(psutil_cpu_stats)
PSUTIL_WRAP(psutil_cpu_times)
PSUTIL_WRAP(psutil_disk_io_counters)
PSUTIL_WRAP(psutil_disk_partitions)
PSUTIL_WRAP(psutil_disk_usage)
PSUTIL_WRAP(psutil_get_loadavg)
PSUTIL_WRAP(psutil_getpagesize)
PSUTIL_WRAP(psutil_swap_percent)
PSUTIL_WRAP(psutil_init_loadavg_counter)
PSUTIL_WRAP(psutil_heap_info)
PSUTIL_WRAP(psutil_heap_trim)
PSUTIL_WRAP(psutil_net_connections)
PSUTIL_WRAP(psutil_net_if_addrs)
PSUTIL_WRAP(psutil_net_if_stats)
PSUTIL_WRAP(psutil_net_io_counters)
PSUTIL_WRAP(psutil_per_cpu_times)
PSUTIL_WRAP(psutil_pid_exists)
PSUTIL_WRAP(psutil_pids)
PSUTIL_WRAP(psutil_ppid_map)
PSUTIL_WRAP(psutil_sensors_battery)
PSUTIL_WRAP(psutil_users)
PSUTIL_WRAP(psutil_virtual_mem)
PSUTIL_WRAP(psutil_winservice_enumerate)
PSUTIL_WRAP(psutil_winservice_query_config)
PSUTIL_WRAP(psutil_winservice_query_descr)
PSUTIL_WRAP(psutil_winservice_query_status)
PSUTIL_WRAP(psutil_winservice_start)
PSUTIL_WRAP(psutil_winservice_stop)
PSUTIL_WRAP(psutil_QueryDosDevice)
PSUTIL_WRAP(psutil_check_pid_range)
PSUTIL_WRAP(psutil_set_debug)
PSUTIL_WRAP(psutil_get_debug)

static PyMethodDef PsutilMethods[] = {
    // --- per-process functions
    {"proc_cmdline",
     (PyCFunction)(void (*)(void))psutil_wrapped_psutil_proc_cmdline,
     METH_VARARGS | METH_KEYWORDS},
    {"proc_cpu_affinity_get",
     psutil_wrapped_psutil_proc_cpu_affinity_get,
     METH_VARARGS},
    {"proc_cpu_affinity_set",
     psutil_wrapped_psutil_proc_cpu_affinity_set,
     METH_VARARGS},
    {"proc_cwd", psutil_wrapped_psutil_proc_cwd, METH_VARARGS},
    {"proc_environ", psutil_wrapped_psutil_proc_environ, METH_VARARGS},
    {"proc_exe", psutil_wrapped_psutil_proc_exe, METH_VARARGS},
    {"proc_io_counters", psutil_wrapped_psutil_proc_io_counters, METH_VARARGS},
    {"proc_io_priority_get",
     psutil_wrapped_psutil_proc_io_priority_get,
     METH_VARARGS},
    {"proc_io_priority_set",
     psutil_wrapped_psutil_proc_io_priority_set,
     METH_VARARGS},
    {"proc_is_suspended",
     psutil_wrapped_psutil_proc_is_suspended,
     METH_VARARGS},
    {"proc_kill", psutil_wrapped_psutil_proc_kill, METH_VARARGS},
    {"proc_memory_info", psutil_wrapped_psutil_proc_memory_info, METH_VARARGS},
    {"proc_memory_maps", psutil_wrapped_psutil_proc_memory_maps, METH_VARARGS},
    {"proc_memory_uss", psutil_wrapped_psutil_proc_memory_uss, METH_VARARGS},
    {"proc_num_handles", psutil_wrapped_psutil_proc_num_handles, METH_VARARGS},
    {"proc_open_files", psutil_wrapped_psutil_proc_open_files, METH_VARARGS},
    {"proc_priority_get",
     psutil_wrapped_psutil_proc_priority_get,
     METH_VARARGS},
    {"proc_priority_set",
     psutil_wrapped_psutil_proc_priority_set,
     METH_VARARGS},
    {"proc_suspend_or_resume",
     psutil_wrapped_psutil_proc_suspend_or_resume,
     METH_VARARGS},
    {"proc_threads", psutil_wrapped_psutil_proc_threads, METH_VARARGS},
    {"proc_times", psutil_wrapped_psutil_proc_times, METH_VARARGS},
    {"proc_username", psutil_wrapped_psutil_proc_username, METH_VARARGS},
    {"proc_wait", psutil_wrapped_psutil_proc_wait, METH_VARARGS},

    // --- alternative pinfo interface
    {"proc_info", psutil_wrapped_psutil_proc_info, METH_VARARGS},

    // --- system-related functions
    {"uptime", psutil_wrapped_psutil_uptime, METH_VARARGS},
    {"cpu_count_cores", psutil_wrapped_psutil_cpu_count_cores, METH_VARARGS},
    {"cpu_count_logical",
     psutil_wrapped_psutil_cpu_count_logical,
     METH_VARARGS},
    {"cpu_freq", psutil_wrapped_psutil_cpu_freq, METH_VARARGS},
    {"cpu_stats", psutil_wrapped_psutil_cpu_stats, METH_VARARGS},
    {"cpu_times", psutil_wrapped_psutil_cpu_times, METH_VARARGS},
    {"disk_io_counters", psutil_wrapped_psutil_disk_io_counters, METH_VARARGS},
    {"disk_partitions", psutil_wrapped_psutil_disk_partitions, METH_VARARGS},
    {"disk_usage", psutil_wrapped_psutil_disk_usage, METH_VARARGS},
    {"getloadavg",
     (PyCFunction)psutil_wrapped_psutil_get_loadavg,
     METH_VARARGS},
    {"getpagesize", psutil_wrapped_psutil_getpagesize, METH_VARARGS},
    {"swap_percent", psutil_wrapped_psutil_swap_percent, METH_VARARGS},
    {"init_loadavg_counter",
     (PyCFunction)psutil_wrapped_psutil_init_loadavg_counter,
     METH_VARARGS},
    {"heap_info", psutil_wrapped_psutil_heap_info, METH_VARARGS},
    {"heap_trim", psutil_wrapped_psutil_heap_trim, METH_VARARGS},
    {"net_connections", psutil_wrapped_psutil_net_connections, METH_VARARGS},
    {"net_if_addrs", psutil_wrapped_psutil_net_if_addrs, METH_VARARGS},
    {"net_if_stats", psutil_wrapped_psutil_net_if_stats, METH_VARARGS},
    {"net_io_counters", psutil_wrapped_psutil_net_io_counters, METH_VARARGS},
    {"per_cpu_times", psutil_wrapped_psutil_per_cpu_times, METH_VARARGS},
    {"pid_exists", psutil_wrapped_psutil_pid_exists, METH_VARARGS},
    {"pids", psutil_wrapped_psutil_pids, METH_VARARGS},
    {"ppid_map", psutil_wrapped_psutil_ppid_map, METH_VARARGS},
    {"sensors_battery", psutil_wrapped_psutil_sensors_battery, METH_VARARGS},
    {"users", psutil_wrapped_psutil_users, METH_VARARGS},
    {"virtual_mem", psutil_wrapped_psutil_virtual_mem, METH_VARARGS},

    // --- windows services
    {"winservice_enumerate",
     psutil_wrapped_psutil_winservice_enumerate,
     METH_VARARGS},
    {"winservice_query_config",
     psutil_wrapped_psutil_winservice_query_config,
     METH_VARARGS},
    {"winservice_query_descr",
     psutil_wrapped_psutil_winservice_query_descr,
     METH_VARARGS},
    {"winservice_query_status",
     psutil_wrapped_psutil_winservice_query_status,
     METH_VARARGS},
    {"winservice_start", psutil_wrapped_psutil_winservice_start, METH_VARARGS},
    {"winservice_stop", psutil_wrapped_psutil_winservice_stop, METH_VARARGS},

    // --- windows API bindings
    {"QueryDosDevice", psutil_wrapped_psutil_QueryDosDevice, METH_VARARGS},

    // --- others
    {"check_pid_range", psutil_wrapped_psutil_check_pid_range, METH_VARARGS},
    {"set_debug", psutil_wrapped_psutil_set_debug, METH_VARARGS},

    {"_get_debug", psutil_wrapped_psutil_get_debug, METH_NOARGS},
    {NULL, NULL, 0, NULL}
};


static int
psutil_populate(PyObject *mod) {
    if (psutil_setup_windows() != 0)
        return -1;

    // version constant
    if (PyModule_AddIntConstant(mod, "version", PSUTIL_VERSION))
        return -1;

    // process status constants
    // http://msdn.microsoft.com/en-us/library/ms683211(v=vs.85).aspx
    if (PyModule_AddIntConstant(
            mod, "ABOVE_NORMAL_PRIORITY_CLASS", ABOVE_NORMAL_PRIORITY_CLASS
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "BELOW_NORMAL_PRIORITY_CLASS", BELOW_NORMAL_PRIORITY_CLASS
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "HIGH_PRIORITY_CLASS", HIGH_PRIORITY_CLASS
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "IDLE_PRIORITY_CLASS", IDLE_PRIORITY_CLASS
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "NORMAL_PRIORITY_CLASS", NORMAL_PRIORITY_CLASS
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "REALTIME_PRIORITY_CLASS", REALTIME_PRIORITY_CLASS
        ))
        return -1;

    // connection status constants
    // http://msdn.microsoft.com/en-us/library/cc669305.aspx
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_CLOSED", MIB_TCP_STATE_CLOSED
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_CLOSING", MIB_TCP_STATE_CLOSING
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_CLOSE_WAIT", MIB_TCP_STATE_CLOSE_WAIT
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_LISTEN", MIB_TCP_STATE_LISTEN
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_ESTAB", MIB_TCP_STATE_ESTAB
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_SYN_SENT", MIB_TCP_STATE_SYN_SENT
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_SYN_RCVD", MIB_TCP_STATE_SYN_RCVD
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_FIN_WAIT1", MIB_TCP_STATE_FIN_WAIT1
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_FIN_WAIT2", MIB_TCP_STATE_FIN_WAIT2
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_LAST_ACK", MIB_TCP_STATE_LAST_ACK
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_TIME_WAIT", MIB_TCP_STATE_TIME_WAIT
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_TIME_WAIT", MIB_TCP_STATE_TIME_WAIT
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "MIB_TCP_STATE_DELETE_TCB", MIB_TCP_STATE_DELETE_TCB
        ))
        return -1;
    if (PyModule_AddIntConstant(mod, "PSUTIL_CONN_NONE", PSUTIL_CONN_NONE))
        return -1;

    // ...for internal use in _psutil_windows.py
    if (PyModule_AddIntConstant(mod, "INFINITE", INFINITE))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "ERROR_ACCESS_DENIED", ERROR_ACCESS_DENIED
        ))
        return -1;
    if (PyModule_AddIntConstant(mod, "ERROR_INVALID_NAME", ERROR_INVALID_NAME))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "ERROR_SERVICE_DOES_NOT_EXIST", ERROR_SERVICE_DOES_NOT_EXIST
        ))
        return -1;
    if (PyModule_AddIntConstant(
            mod, "ERROR_PRIVILEGE_NOT_HELD", ERROR_PRIVILEGE_NOT_HELD
        ))
        return -1;
    if (PyModule_AddIntConstant(mod, "WINVER", PSUTIL_WINVER))
        return -1;
    if (PyModule_AddIntConstant(mod, "WINDOWS_VISTA", PSUTIL_WINDOWS_VISTA))
        return -1;
    if (PyModule_AddIntConstant(mod, "WINDOWS_7", PSUTIL_WINDOWS_7))
        return -1;
    if (PyModule_AddIntConstant(mod, "WINDOWS_8", PSUTIL_WINDOWS_8))
        return -1;
    if (PyModule_AddIntConstant(mod, "WINDOWS_8_1", PSUTIL_WINDOWS_8_1))
        return -1;
    if (PyModule_AddIntConstant(mod, "WINDOWS_10", PSUTIL_WINDOWS_10))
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
#if defined(Py_mod_multiple_interpreters) && PY_VERSION_HEX >= 0x030d0000
    {Py_mod_multiple_interpreters, Py_MOD_PER_INTERPRETER_GIL_SUPPORTED},
#endif
#ifdef Py_mod_gil
    {Py_mod_gil, Py_MOD_GIL_NOT_USED},
#endif
    {0, NULL}
};

static struct PyModuleDef moduledef = {
    PyModuleDef_HEAD_INIT,
    "_psutil_windows",
    NULL,
    sizeof(psutil_module_state),
    PsutilMethods,
    psutil_slots,
    psutil_module_traverse,
    psutil_module_clear,
    psutil_module_free
};

PyMODINIT_FUNC
PyInit__psutil_windows(void) {
    return PyModuleDef_Init(&moduledef);
}
