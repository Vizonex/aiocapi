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
    
    /* Python fallback for loop.call_soon hooks coming in a later update. */
    PyObject* context_kwname;
    PyObject* call_soon_name;
    PyObject* cancel_name;
} mod_state;

// reference to the coming soon C module.
static PyModuleDef aiocapi_module;

static mod_state*
get_mod_state(PyObject* mod)
{
    mod_state* state = (mod_state*)PyModule_GetState(mod);
    assert(state != NULL);
    return state;
}


// Rather than trying to hop around multiple C Files,
// initalize the mod_state pointer here (less annoying that way)
// Hypothetically imagine you wanted to add a new attribute
// to the module state. Adding the struct field and adding the item
// here helps save time and removes complexitiy from the other scripts.

mod_state* mod_state_init(PyObject* module){
    /* Temporary Python Module to import, grab attributes, done
        rinse & repeat. */
    PyObject* temp_module = NULL;
    PyObject* temp = NULL;

    mod_state* state = (mod_state*)PyModule_GetState(module);
    // only time assert is innaproperate to use.
    if (state == NULL){
        return NULL;
    }

    state->context_kwname = Py_BuildValue("(s)", "context");
    if (state->context_kwname == NULL){
        return NULL;
    }

    state->call_soon_name = PyUnicode_InternFromString("call_soon");
    if (state->call_soon_name == NULL){
        return NULL;
    }

    state->cancel_name = PyUnicode_InternFromString("cancel");
    if (state->cancel_name == NULL){
        return NULL;
    }

/* Some Macros originate from (_asynciomodule.c) provided for syncing
 * data, objects and types. 
 * Others have been edited with names that might make better sense
 * such as setting an object to the module state, etc... */

#define WITH_MOD(NAME) \
    Py_CLEAR(temp_module); \
    temp_module = PyImport_ImportModule(NAME); \
    if (temp_module == NULL) { \
        goto error; \
    }

#define GET_MOD_ATTR(VAR, NAME) \
    VAR = PyObject_GetAttrString(temp_module, NAME); \
    if (VAR == NULL) { \
        goto error; \
    }

    
#define SET_OBJECT(VAR, NAME) \
    Py_INCREF(VAR); \
    if (PyModule_AddObject(module, NAME, VAR) < 0){ \
        Py_DECREF(VAR); \
        goto error; \
    }

#define SET_TYPE(VAR, NAME) \
    GET_MOD_ATTR(temp, NAME) \
    SET_OBJECT(temp, NAME) \
    state->VAR = (PyTypeObject*)temp;

#define SET_MOD_ATTR(VAR, NAME) \
    GET_MOD_ATTR(temp, NAME) \
    SET_OBJECT(temp, NAME) \
    state->VAR = temp;



    state->iscoroutine_typecache = PySet_New(NULL);
    if (state->iscoroutine_typecache == NULL) {
        goto error;
    }

    /* We get from _asyncio directly instead of "asyncio" 
     * this is a safety measure to ensure C Type objects are 
     * being obtained. */

     /* TODO (Vizonex): As a performance saving measure,
      * Try importing some items from just _asyncio only. 
      * However keep importing asyncio.coroutines.iscoroutine as is. */
    WITH_MOD("_asyncio")
    SET_TYPE(FutureType, "Future")
    SET_TYPE(TaskType, "Task")

    /* asyncio.exceptions */
    WITH_MOD("asyncio.exceptions")
    SET_MOD_ATTR(InvalidStateError, "InvalidStateError")
    SET_MOD_ATTR(CancelledError, "CancelledError")

    /* TODO: Remove _task_get_stack */
    WITH_MOD("asyncio.base_tasks")
    SET_MOD_ATTR(asyncio_task_get_stack_func, "_task_get_stack");

    
    WITH_MOD("asyncio.coroutines")
    SET_MOD_ATTR(asyncio_iscoroutine_func, "iscoroutine");

   

#undef WITH_MOD 
#undef SET_OBJECT
#undef SET_TYPE
#undef GET_MOD_ATTR
#undef SET_MOD_ATTR

    return state;
error:
    /* Leave de-refing the module param to outside functions. */
    Py_XDECREF(temp_module);
    return NULL;
}

/* Vizonex's special magical segfault tracker macro if you make a pull
request and it has this macro on it please remove it it's here for
catching segfaults and that's it. */
#define SEGFAULT_DEBUG(fmt, ...) \
    printf("[DEBUG %s:%d] " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__)


/* 
Shortcut for multiple Py_BEGIN_CRITICAL_SECTION and Py_END_CRITICAL_SECTION 
Marcos. Used primarly for 3.14 to remain accurate with locking assertions.
*/
#define AIOCAPI_CALL_CRITICAL_SECTION(RET, SELF, FUNC, ...) \
    Py_BEGIN_CRITICAL_SECTION(SELF); \
    RET = FUNC(__VA_ARGS__);        \
    Py_END_CRITICAL_SECTION()



#define MOD_STATE_CAST(op) _Py_CAST(mod_state*, (op))
/* Underscore is here to prevent overlapping with the real Future_Check etc... */
#define _Future_Check(state, obj) PyObject_TypeCheck(obj, MOD_STATE_CAST(state)->FutureType)
#define _Future_CheckExact(state, obj) \
    (Py_IS_TYPE(obj, MOD_STATE_CAST(state)->FutureType) || \
     PyObject_TypeCheck(obj, MOD_STATE_CAST(state)->FutureType) )

#define _Task_Check(state, obj) PyObject_TypeCheck(obj, MOD_STATE_CAST(state)->TaskType)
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
    PyObject* kwargs = NULL;
    PyObject* args = PyTuple_New(0);
    if (args == NULL){
        return -1;
    }
    if (loop != NULL){
        kwargs = PyDict_New();
        if (kwargs == NULL){
            Py_DECREF(args);
            return -1;
        }
        PyDict_SetItemString(kwargs, "loop", loop);
    }
    
    int ret = tp->tp_init(self, args, kwargs);
    Py_XDECREF(kwargs);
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