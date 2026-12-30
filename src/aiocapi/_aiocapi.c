#define PY_SSIZE_T_CLEAN
 /* We don't use the CAPI here only job we have here 
  * is setting it up. */
#define AIOCAPI_OMIT_API
#include <Python.h>

#include "lib/state.h"
#include "lib/pythoncapi_compat.h"
#include "aiocapi.h"


/* Versions currently implemented go here when a new version is 
implemented add it's header here like the rest. */

#include "lib/future_310.h"
#include "lib/future_311.h"
#include "lib/future_312.h"
#include "lib/future_313.h"
#include "lib/future_314.h"
#include "lib/future_315.h"



static int 
aiocapi_module_clear(PyObject* self){
    mod_state* state = get_mod_state(self);
    
    Py_CLEAR(state->FutureType);
    Py_CLEAR(state->TaskType);
    Py_CLEAR(state->CancelledError);
    Py_CLEAR(state->InvalidStateError);

    Py_CLEAR(state->iscoroutine_typecache);
    Py_CLEAR(state->asyncio_iscoroutine_func);
    Py_CLEAR(state->context_kwname);
    Py_CLEAR(state->call_soon_name);
    Py_CLEAR(state->cancel_name);
    Py_CLEAR(state->traceback_extract_stack);
    Py_CLEAR(state->asyncio_get_event_loop);


#define TASK_KW_NAME_CLEAR(NAME) \
    Py_CLEAR(state->task_##NAME##_kw);
TASK_KW_NAME(TASK_KW_NAME_CLEAR);
#undef TASK_KW_NAME_CLEAR

    return 0;
}

static void
aiocapi_module_free(PyObject* self){
    aiocapi_module_clear(self);
}

static int 
aiocapi_module_traverse(PyObject* self, visitproc visit, void* arg){
    mod_state* state = get_mod_state(self);
    Py_VISIT(state->FutureType);
    Py_VISIT(state->TaskType);
    Py_VISIT(state->CancelledError);
    Py_VISIT(state->InvalidStateError);

    Py_VISIT(state->iscoroutine_typecache);
    Py_VISIT(state->asyncio_iscoroutine_func);
    Py_VISIT(state->context_kwname);
    Py_VISIT(state->call_soon_name);
    Py_VISIT(state->cancel_name);
    Py_VISIT(state->traceback_extract_stack);
    Py_VISIT(state->asyncio_get_event_loop);

#define TASK_KW_NAME_VISIT(NAME) \
    Py_VISIT(state->task_##NAME##_kw);
TASK_KW_NAME(TASK_KW_NAME_VISIT);
#undef TASK_KW_NAME_VISIT
    return 0;
}

static int
module_exec(PyObject* mod)
{
    mod_state* state = mod_state_init(mod);
    if (state == NULL){
        return -1;
    }
    PyObject* capsule = new_capsule(state);
    if (capsule == NULL) {
        return -1;
    }
    if (PyModule_Add(mod, AioCAPI_CAPI_NAME, capsule) < 0) {
        Py_XDECREF(capsule);
        return -1;
    }
    return 0;
}

static struct PyModuleDef_Slot module_slots[] = {
    {Py_mod_exec, module_exec},
#if PY_VERSION_HEX >= 0x030c00f0
    {Py_mod_multiple_interpreters, Py_MOD_PER_INTERPRETER_GIL_SUPPORTED},
#endif
#if PY_VERSION_HEX >= 0x030d00f0
    {Py_mod_gil, Py_MOD_GIL_NOT_USED},
#endif
    {0, NULL},
};
static struct PyModuleDef aiocapi_module = {
    PyModuleDef_HEAD_INIT,
    .m_name = "aiocapi._aiocapi",
    .m_size = sizeof(mod_state),
    .m_traverse = aiocapi_module_traverse,
    .m_clear = aiocapi_module_clear,
    .m_free = (freefunc)aiocapi_module_free,
    .m_slots = module_slots
};



PyMODINIT_FUNC
PyInit__aiocapi(void)
{
    return PyModuleDef_Init(&aiocapi_module);
}
