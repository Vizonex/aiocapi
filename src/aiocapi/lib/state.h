#ifndef __STATE_H__
#define __STATE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <Python.h>
#include <stdint.h>
#include "pythoncapi_compat.h"

typedef struct {
    PyTypeObject* FutureType;
    PyTypeObject* TaskType;

    /* asyncio_InvalidStateError */
    PyObject* InvalidStateError;

    /* asyncio_CancelledError */
    PyObject* CancelledError;

    PyObject* iscoroutine_typecache;
    PyObject* asyncio_iscoroutine_func; 
    PyObject* asyncio_task_get_stack_func;
} mod_state;

static mod_state*
get_mod_state(PyObject* mod)
{
    mod_state* state = (mod_state*)PyModule_GetState(mod);
    assert(state != NULL);
    return state;
}

#define MOD_STATE_CAST(op) _Py_CAST(mod_state*, (op))
/* Underscore is here to prevent overlapping with the real Future_Check etc... */
#define _Future_Check(state, obj) Py_IS_TYPE(obj, MOD_STATE_CAST(state)->FutureType)
#define _Future_CheckExact(state, obj) \
    (Py_IS_TYPE(obj, MOD_STATE_CAST(state)->FutureType) || \
     PyObject_TypeCheck(obj, MOD_STATE_CAST(state)->FutureType))

#define _Task_Check(state, obj) Py_IS_TYPE(obj, MOD_STATE_CAST(state)->TaskType)
#define _Task_CheckExact(state, obj) \
    (Py_IS_TYPE(obj, MOD_STATE_CAST(state)->TaskType) || \
     PyObject_TypeCheck(obj, MOD_STATE_CAST(state)->TaskType))

/* Other useful macros, this one is good for repetattive cases. */
#define RETURN_PYOBJECT_IF_NOT_NULL(attr) \
    if (attr) {                           \
        return Py_NewRef(attr);           \
    }                                     \
    Py_RETURN_NONE


/* Future and Task types that can be implemented accross the board. */

/* Futures */

static PyObject* 
future_tp_alloc(void* state){
   return PyType_GenericAlloc(MOD_STATE_CAST(state)->FutureType, 0);
}

// if you think we should call future_init functions form _asynciomoudle.c directly
// please throw an issue about it...
static int 
future_tp_init(void* state, PyObject* self, PyObject* loop){
    PyTypeObject* tp = MOD_STATE_CAST(state)->FutureType;
    PyObject* args = PyTuple_Pack(1, loop);
    if (args == NULL){
        return -1;
    }
    int ret = tp->tp_init(self, args, NULL);
    Py_DECREF(args);
    return ret;
}

int future_tp_check(void* state, PyObject* self){
    if (!_Future_Check(state, self)){
        PyErr_Format(
            PyExc_TypeError,
            "self should be a C Future instance not %s",
            Py_TYPE(self)->tp_name
        );
        return -1; 
    }
    return 0;
}

/* Tasks */

PyObject* task_tp_alloc(void* state){
   return PyType_GenericAlloc(MOD_STATE_CAST(state)->TaskType, 0);
}


int task_tp_check(void* state, PyObject* self){
    if (!_Future_Check(state, self)){
        PyErr_Format(
            PyExc_TypeError,
            "self should be a C Task instance not %s",
            Py_TYPE(self)->tp_name
        );
        return -1; 
    }
    return 0;
}




#ifdef __cplusplus
}
#endif


#endif // __STATE_H__