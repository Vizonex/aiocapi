#ifndef __STATE_H__
#define __STATE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <Python.h>
#include <stdint.h>
#include "pythoncapi_compat.h"


#define TASK_KW_NAME(XX) \
    XX(loop) \
    XX(name) \
    XX(context) \
    XX(eager_start) \
    XX(get_debug)



typedef struct {
    PyTypeObject* FutureType;
    PyTypeObject* TaskType;

    /* asyncio_InvalidStateError */
    PyObject* InvalidStateError;

    /* asyncio_CancelledError */
    PyObject* CancelledError;

    PyObject* iscoroutine_typecache;
    PyObject* asyncio_get_event_loop;
    PyObject* asyncio_iscoroutine_func; 
    /* Python fallback for loop.call_soon hooks coming in a later update. */
    PyObject* context_kwname;
    PyObject* call_soon_name;
    PyObject* cancel_name;


    /* traceback.extract_stack */
    PyObject* traceback_extract_stack;
 
    
    // names to add to different keyword arguments for each
    // task vectorcall (helps keep things relatively dynamic each time).

    // TODO: Rename Task_names to intern_##NAME##_kw strings.
#define DEFINE_TASK_KW(NAME) \
    PyObject* task_##NAME##_kw;
    TASK_KW_NAME(DEFINE_TASK_KW)
#undef DEFINE_TASK_KW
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

#define ADD_INTERNAL_TASK_KW_NAME(NAME) \
    state->task_##NAME##_kw = PyUnicode_InternFromString( #NAME ); \
    if (state->task_##NAME##_kw == NULL){ \
        return NULL; \
    }
    TASK_KW_NAME(ADD_INTERNAL_TASK_KW_NAME);

#undef ADD_INTERNAL_TASK_KW_NAME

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

    /* TODO: Try to improve get_event_loop in a later update maybe we could
    consider giving it it's own C-API slot. Throw an issue on github if you 
    need this as a direct C Function */
    SET_MOD_ATTR(asyncio_get_event_loop, "get_event_loop");

    /* asyncio.exceptions */
    WITH_MOD("asyncio.exceptions")
    SET_MOD_ATTR(InvalidStateError, "InvalidStateError")
    SET_MOD_ATTR(CancelledError, "CancelledError")

    WITH_MOD("asyncio.coroutines")
    SET_MOD_ATTR(asyncio_iscoroutine_func, "iscoroutine")

    WITH_MOD("traceback")
    SET_MOD_ATTR(traceback_extract_stack, "extract_stack")

   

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


/* Used for quickly setting up ready-to-use vectorcalls.
   (that includes keyword arguments) 
*/
#define ADD_PY_ARRAY_ARG(arg, nargs, obj) \
    arg[nargs] = obj; nargs++

#define ADD_PY_DICT_ARG(NAME, KWNAMES, STATE) \
    if (NAME != NULL){\
        if (PyDict_SetItem(KWNAMES, MOD_STATE_CAST(STATE)->task_##NAME##_kw, NAME) < 0){\
            Py_DECREF(KWNAMES);\
            return NULL;\
        }\
    }

// Coming soon when direct vectorcalls are figured out.
// #define ADD_DYNAMIC_ARG(NAME, state, args, nargs, kw_list, nkwargs) \
//     if (NAME != NULL){ \
//         ADD_PY_ARRAY_ARG(args, nargs, NAME);\
//         ADD_PY_ARRAY_ARG(kw_list, nkwargs, MOD_STATE_CAST(state)->task_##NAME##_kw);\
//     }

/* Future and Task types that can be implemented accross the board. */

/* Futures */

static PyObject* 
future_tp_alloc(void* state){
   return PyType_GenericAlloc(MOD_STATE_CAST(state)->FutureType, 0);
}

// if you think we should call future_init functions form _asynciomoudle.c directly
// please throw an issue about it...
// Uncomment if were working with a new version of python.
// static int
// future_tp_init(void* state, PyObject* self, PyObject* loop){
//     PyTypeObject* tp = MOD_STATE_CAST(state)->FutureType;
//     PyObject* kwargs = NULL;
//     PyObject* args = PyTuple_New(0);
//     if (args == NULL){
//         return -1;
//     }
//     if (loop != NULL){
//         kwargs = PyDict_New();
//         if (kwargs == NULL){
//             Py_DECREF(args);
//             return -1;
//         }
//         PyDict_SetItemString(kwargs, "loop", loop);
//     }
    
//     int ret = tp->tp_init(self, args, kwargs);
//     Py_XDECREF(kwargs);
//     Py_DECREF(args);
//     return ret;
// }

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

static PyObject* task_tp_new(
    void* state, 
    Py_ssize_t nargs,
    PyObject *const *args,
    PyObject* kwds
){
    PyObject* ret = PyObject_VectorcallDict(
        (_PyObject_CAST(MOD_STATE_CAST(state)->TaskType)),
        args,
        nargs,
        kwds
    );
    /* free our keywords here, it's lazier this way... */
    Py_DECREF(kwds);
    return ret;
};



/* Added for a shortcut around the future_init functions.
Throw an issue on github if you want this function exposed 
in C & Cython. */
static int 
Loop_GetDebug(void* state, PyObject* loop){
    int is_true;
    PyObject * res = PyObject_CallMethodNoArgs(loop, MOD_STATE_CAST(state)->task_get_debug_kw);
    if (res == NULL){
        return -1;
    }
    is_true = PyObject_IsTrue(res);
    Py_DECREF(res);
    /* have is_true handle -1 results */
    return is_true;
}

/* Calls _asyncio.get_event_loop */
static PyObject*
Asyncio_GetEventLoop(void* state){
    return PyObject_CallNoArgs(MOD_STATE_CAST(state)->asyncio_get_event_loop);
}

/* Shortcut for calling traceback.extract_stack
 * because writing over multiple versions can get 
 * annoying. */
static inline PyObject* 
Traceback_ExtractStack(void* state){
    return PyObject_CallNoArgs(MOD_STATE_CAST(state)->traceback_extract_stack);
}



#ifdef __cplusplus
}
#endif


#endif // __STATE_H__