#define PY_SSIZE_T_CLEAN
 /* We don't use the CAPI here only job we have here 
  * is setting it up. */
#define AIOCAPI_OMIT_API
#include <Python.h>

#include "lib/state.h"
#include "lib/pythoncapi_compat.h"
#include "aiocapi.h"


/* Versions currently implemented go here... */

#include "lib/future_311.h"
#include "lib/future_312.h"
#include "lib/future_313.h"
#include "lib/future_314.h"


static int 
aiocapi_module_clear(PyObject* self){
    mod_state* state = get_mod_state(self);
    
    Py_CLEAR(state->FutureType);
    Py_CLEAR(state->TaskType);
    Py_CLEAR(state->CancelledError);
    Py_CLEAR(state->InvalidStateError);

    Py_CLEAR(state->iscoroutine_typecache);
    Py_CLEAR(state->asyncio_iscoroutine_func);
    Py_CLEAR(state->asyncio_task_get_stack_func);
    Py_CLEAR(state->context_kwname);
    Py_CLEAR(state->call_soon_name);
    Py_CLEAR(state->cancel_name);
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
    Py_VISIT(state->asyncio_task_get_stack_func);
    Py_VISIT(state->context_kwname);
    Py_VISIT(state->call_soon_name);
    Py_VISIT(state->cancel_name);

    return 0;
}

static struct PyModuleDef aiocapi_module = {
    PyModuleDef_HEAD_INIT,
    .m_name = "aiocapi._aiocapi",
    .m_size = sizeof(mod_state),
    .m_traverse = aiocapi_module_traverse,
    .m_clear = aiocapi_module_clear,
    .m_free = (freefunc)aiocapi_module_free,
};

PyMODINIT_FUNC 
PyInit__aiocapi(void){
    PyObject* module;

    module = PyState_FindModule(&aiocapi_module);
    if (module != NULL){
        // puts("PyState_FindModule success!");
        Py_INCREF(module);
        return module;
    }
    module = PyModule_Create(&aiocapi_module);
    if (module == NULL){
        // puts("PyModule_Create failed!");
        goto error;
    }
    mod_state* state = mod_state_init(module);
    if (state == NULL){
        goto error;
    }
    PyObject* capsule = new_capsule(state);
    if (capsule == NULL) {
        goto error;
    }
    if (PyModule_Add(module, AioCAPI_CAPI_NAME, capsule) < 0) {
        goto error;
    }
    return module;
error:
    Py_XDECREF(module);
    return NULL;
}
