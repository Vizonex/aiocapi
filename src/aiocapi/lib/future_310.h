#ifndef __FUTURE_310_H__
#define __FUTURE_310_H__

/* Scaffold for CPython 3.10
 *
 * Workflow:
 *   1. python tools/fetch.py download 3.10
 *   2. Copy FutureObj/TaskObj layout from refs/asyncio_310.c
 *      (or from tools/types.h) into the structs below.
 *   3. python tools/fetch.py scaffold 3.10
 *      -> fills generated stubs from aiocapi.h
 *   4. Implement stub bodies (remove NotImplementedError paths).
 *   5. python tools/fetch.py status 3.10
 *   6. python tools/fetch.py gen-capsule 3.10
 *
 * Capsule source of truth: src/aiocapi/aiocapi.h
 */

#include <Python.h>

#define CPYTHON_ASYNCIO_310

#if (PY_MAJOR_VERSION == 3 && PY_MINOR_VERSION == 10)
#  define CPYTHON_ASYNCIO_310
#endif

#ifdef CPYTHON_ASYNCIO_310

#ifdef __cplusplus
extern "C" {
#endif

/* get the capsule for later, it's a special tool that we save for later... */
#include "../aiocapi.h"
#include "state.h"
#include "pythoncapi_compat.h"

/***************************************************************************
 * Struct definitions (fill from refs/asyncio_310.c)
 ***************************************************************************/


typedef enum {
    STATE_PENDING,
    STATE_CANCELLED,
    STATE_FINISHED
} fut_state;

typedef struct {
    PyObject_HEAD
    PyObject* fut_loop;
    PyObject* fut_callback0;
    PyObject *fut_context0;
    PyObject* fut_callbacks;
    PyObject* fut_exception;
    PyObject* fut_exception_tb;
    PyObject* fut_result;
    PyObject* fut_source_tb;
    PyObject* fut_cancel_msg;
    fut_state fut_state;
    int fut_log_tb;
    int fut_log_blocking;
    PyObject* dict;
    PyObject* fut_weakreflist;
    _PyErr_StackItem fut_cancelled_exc_state;
} FutureObj;

typedef struct {
    PyObject_HEAD
    PyObject* task_loop;
    PyObject* task_callback0;
    PyObject* task_callbacks;
    PyObject* task_exception;
    PyObject* task_exception_tb;
    PyObject* task_result;
    PyObject* task_source_tb;
    PyObject* task_cancel_msg;
    fut_state task_state;
    int task_log_tb;
    int task_log_blocking;
    PyObject* dict;
    PyObject* task_weakreflist;
    _PyErr_StackItem task_cancelled_exc_state;
    PyObject *task_fut_waiter;
    PyObject *task_coro;
    PyObject *task_name;
    PyObject *task_context;
    int task_must_cancel;
    int task_log_destroy_pending;
} TaskObj;

#define _Future_CAST(op) _Py_CAST(FutureObj*, (op))
#define _Task_CAST(op) _Py_CAST(TaskObj*, (op))

// XXX: Compiler doesn't know where to find this function so will
// simply try overriding it, Just redefine them verbaitum


#ifndef Py_NORMALIZE_RECURSION_LIMIT
#define Py_NORMALIZE_RECURSION_LIMIT 32
#endif

/* Used in many places to normalize a raised exception, including in
   eval_code2(), do_raise(), and PyErr_Print()

   XXX: should PyErr_NormalizeException() also call
            PyException_SetTraceback() with the resulting value and tb?
*/
void
_PyErr_NormalizeException(PyThreadState *tstate, PyObject **exc,
                          PyObject **val, PyObject **tb)
{
    int recursion_depth = 0;
    tstate->recursion_headroom++;
    PyObject *type, *value, *initial_tb;

  restart:
    type = *exc;
    if (type == NULL) {
        /* There was no exception, so nothing to do. */
        tstate->recursion_headroom--;
        return;
    }

    value = *val;
    /* If PyErr_SetNone() was used, the value will have been actually
       set to NULL.
    */
    if (!value) {
        value = Py_None;
        Py_INCREF(value);
    }

    /* Normalize the exception so that if the type is a class, the
       value will be an instance.
    */
    if (PyExceptionClass_Check(type)) {
        PyObject *inclass = NULL;
        int is_subclass = 0;

        if (PyExceptionInstance_Check(value)) {
            inclass = PyExceptionInstance_Class(value);
            is_subclass = PyObject_IsSubclass(inclass, type);
            if (is_subclass < 0) {
                goto error;
            }
        }

        /* If the value was not an instance, or is not an instance
           whose class is (or is derived from) type, then use the
           value as an argument to instantiation of the type
           class.
        */
        if (!is_subclass) {
            PyObject *fixed_value = _PyErr_CreateException(type, value);
            if (fixed_value == NULL) {
                goto error;
            }
            Py_DECREF(value);
            value = fixed_value;
        }
        /* If the class of the instance doesn't exactly match the
           class of the type, believe the instance.
        */
        else if (inclass != type) {
            Py_INCREF(inclass);
            Py_DECREF(type);
            type = inclass;
        }
    }
    *exc = type;
    *val = value;
    tstate->recursion_headroom--;
    return;

  error:
    Py_DECREF(type);
    Py_DECREF(value);
    recursion_depth++;
    if (recursion_depth == Py_NORMALIZE_RECURSION_LIMIT) {
        _PyErr_SetString(tstate, PyExc_RecursionError,
                         "maximum recursion depth exceeded "
                         "while normalizing an exception");
    }
    /* If the new exception doesn't set a traceback and the old
       exception had a traceback, use the old traceback for the
       new exception.  It's better than nothing.
    */
    initial_tb = *tb;
    _PyErr_Fetch(tstate, exc, val, tb);
    assert(*exc != NULL);
    if (initial_tb != NULL) {
        if (*tb == NULL)
            *tb = initial_tb;
        else
            Py_DECREF(initial_tb);
    }
    /* Abort when Py_NORMALIZE_RECURSION_LIMIT has been exceeded, and the
       corresponding RecursionError could not be normalized, and the
       MemoryError raised when normalize this RecursionError could not be
       normalized. */
    if (recursion_depth >= Py_NORMALIZE_RECURSION_LIMIT + 2) {
        if (PyErr_GivenExceptionMatches(*exc, PyExc_MemoryError)) {
            Py_FatalError("Cannot recover from MemoryErrors "
                          "while normalizing exceptions.");
        }
        else {
            Py_FatalError("Cannot recover from the recursive normalization "
                          "of an exception.");
        }
    }
    goto restart;
}



void
_PyErr_ChainStackItem(_PyErr_StackItem *exc_info)
{
    PyThreadState *tstate = _PyThreadState_GET();
    assert(_PyErr_Occurred(tstate));

    int exc_info_given;
    if (exc_info == NULL) {
        exc_info_given = 0;
        exc_info = tstate->exc_info;
    } else {
        exc_info_given = 1;
    }
    if (exc_info->exc_type == NULL || exc_info->exc_type == Py_None) {
        return;
    }

    _PyErr_StackItem *saved_exc_info;
    if (exc_info_given) {
        /* Temporarily set the thread state's exc_info since this is what
           _PyErr_SetObject uses for implicit exception chaining. */
        saved_exc_info = tstate->exc_info;
        tstate->exc_info = exc_info;
    }

    PyObject *exc, *val, *tb;
    _PyErr_Fetch(tstate, &exc, &val, &tb);

    PyObject *exc2, *val2, *tb2;
    exc2 = exc_info->exc_type;
    val2 = exc_info->exc_value;
    tb2 = exc_info->exc_traceback;
    _PyErr_NormalizeException(tstate, &exc2, &val2, &tb2);
    if (tb2 != NULL) {
        PyException_SetTraceback(val2, tb2);
    }

    /* _PyErr_SetObject sets the context from PyThreadState. */
    _PyErr_SetObject(tstate, exc, val);
    Py_DECREF(exc);  // since _PyErr_Occurred was true
    Py_XDECREF(val);
    Py_XDECREF(tb);

    if (exc_info_given) {
        tstate->exc_info = saved_exc_info;
    }
}



/***************************************************************************
 * Borrowed asyncio function implementations                               *
 ***************************************************************************/

// All versions of python versions supported will 
// usually have an equivent of this laying around...
// Will keep it here to remain accurate to each of the  
// _asynciomodule.c scripts extracted.
// Anything else that is needed should be added in by hand 
// or with AI assistance.

static inline int
future_is_alive(FutureObj *fut)
{
    return fut->fut_loop != NULL;
}

static inline int
future_ensure_alive(FutureObj *fut)
{
    if (!future_is_alive(fut)) {
        PyErr_SetString(PyExc_RuntimeError,
                        "Future object is not initialized.");
        return -1;
    }
    return 0;
}


#define ENSURE_FUTURE_ALIVE(state, fut, FAIL)                         \
    do {                                                              \
        assert(_Future_Check(state, fut) || _Task_Check(state, fut)); \
        if (future_ensure_alive((FutureObj*)fut)) {                   \
            return FAIL;                                              \
        }                                                             \
    } while(0);

static int
_is_coroutine(void* state, PyObject *coro)
{
    /* 'coro' is not a native coroutine, call asyncio.iscoroutine()
       to check if it's another coroutine flavour.

       Do this check after 'future_init()'; in case we need to raise
       an error, __del__ needs a properly initialized object.
    */
    PyObject *res = PyObject_CallOneArg(MOD_STATE_CAST(state)->asyncio_iscoroutine_func, coro);
    if (res == NULL) {
        return -1;
    }

    int is_res_true = PyObject_IsTrue(res);
    Py_DECREF(res);
    if (is_res_true <= 0) {
        return is_res_true;
    }

    if (PySet_GET_SIZE(MOD_STATE_CAST(state)->iscoroutine_typecache) < 100) {
        /* Just in case we don't want to cache more than 100
           positive types.  That shouldn't ever happen, unless
           someone stressing the system on purpose.
        */
        if (PySet_Add(MOD_STATE_CAST(state)->iscoroutine_typecache, (PyObject*) Py_TYPE(coro))) {
            return -1;
        }
    }

    return 1;
}


static inline int
is_coroutine(void* state, PyObject *coro)
{
    if (PyCoro_CheckExact(coro)) {
        return 1;
    }

    /* Check if `type(coro)` is in the cache.
       Caching makes is_coroutine() function almost as fast as
       PyCoro_CheckExact() for non-native coroutine-like objects
       (like coroutines compiled with Cython).

       asyncio.iscoroutine() has its own type caching mechanism.
       This cache allows us to avoid the cost of even calling
       a pure-Python function in 99.9% cases.
    */
    int has_it = PySet_Contains(
        MOD_STATE_CAST(state)->iscoroutine_typecache, (PyObject*) Py_TYPE(coro));
    if (has_it == 0) {
        /* type(coro) is not in iscoroutine_typecache */
        return _is_coroutine(state, coro);
    }

    /* either an error has occurred or
       type(coro) is in iscoroutine_typecache
    */
    return has_it;
}



// Call_soon is safely backwards compatible from 3.11 so will put this here.
static int
call_soon(void* state, PyObject *loop, PyObject *func, PyObject *arg, PyObject *ctx)
{
    PyObject *handle;
    PyObject *stack[3];
    Py_ssize_t nargs;

    if (ctx == NULL) {
        handle = PyObject_CallMethodObjArgs(
            loop, MOD_STATE_CAST(state)->call_soon_name, func, arg, NULL);
    }
    else {
        /* Use FASTCALL to pass a keyword-only argument to call_soon */
        PyObject *callable = PyObject_GetAttr(loop, MOD_STATE_CAST(state)->call_soon_name);
        if (callable == NULL) {
            return -1;
        }

        /* All refs in 'stack' are borrowed. */
        nargs = 1;
        stack[0] = func;
        if (arg != NULL) {
            stack[1] = arg;
            nargs++;
        }
        stack[nargs] = (PyObject *)ctx;

        handle = PyObject_Vectorcall(callable, stack, nargs, MOD_STATE_CAST(state)->context_kwname);
        Py_DECREF(callable);
    }

    if (handle == NULL) {
        return -1;
    }
    Py_DECREF(handle);
    return 0;
}

static int
future_schedule_callbacks(void* state, FutureObj *fut)
{
    Py_ssize_t len;
    Py_ssize_t i;

    if (fut->fut_callback0 != NULL) {
        /* There's a 1st callback */

        int ret = call_soon(
            state, fut->fut_loop, fut->fut_callback0,
            (PyObject *)fut, fut->fut_context0);

        Py_CLEAR(fut->fut_callback0);
        Py_CLEAR(fut->fut_context0);
        if (ret) {
            /* If an error occurs in pure-Python implementation,
               all callbacks are cleared. */
            Py_CLEAR(fut->fut_callbacks);
            return ret;
        }

        /* we called the first callback, now try calling
           callbacks from the 'fut_callbacks' list. */
    }

    if (fut->fut_callbacks == NULL) {
        /* No more callbacks, return. */
        return 0;
    }

    len = PyList_GET_SIZE(fut->fut_callbacks);
    if (len == 0) {
        /* The list of callbacks was empty; clear it and return. */
        Py_CLEAR(fut->fut_callbacks);
        return 0;
    }

    for (i = 0; i < len; i++) {
        PyObject *cb_tup = PyList_GET_ITEM(fut->fut_callbacks, i);
        PyObject *cb = PyTuple_GET_ITEM(cb_tup, 0);
        PyObject *ctx = PyTuple_GET_ITEM(cb_tup, 1);

        if (call_soon(state, fut->fut_loop, cb, (PyObject *)fut, ctx)) {
            /* If an error occurs in pure-Python implementation,
               all callbacks are cleared. */
            Py_CLEAR(fut->fut_callbacks);
            return -1;
        }
    }

    Py_CLEAR(fut->fut_callbacks);
    return 0;
}

static int
future_set_result(void* state, FutureObj *fut, PyObject *res)
{
    if (future_ensure_alive(fut)) {
        return -1;
    }

    if (fut->fut_state != STATE_PENDING) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError, "invalid state");
        return -1;
    }

    assert(!fut->fut_result);
    Py_INCREF(res);
    fut->fut_result = res;
    fut->fut_state = STATE_FINISHED;
    return future_schedule_callbacks(state, fut);
}

static int
future_set_exception(void* state, FutureObj *fut, PyObject *exc)
{
    PyObject *exc_val = NULL;

    if (fut->fut_state != STATE_PENDING) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError, "invalid state");
        return -1;
    }

    if (PyExceptionClass_Check(exc)) {
        exc_val = PyObject_CallNoArgs(exc);
        if (exc_val == NULL) {
            return -1;
        }
        if (fut->fut_state != STATE_PENDING) {
            Py_DECREF(exc_val);
            PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError, "invalid state");
            return -1;
        }
    }
    else {
        exc_val = exc;
        Py_INCREF(exc_val);
    }
    if (!PyExceptionInstance_Check(exc_val)) {
        Py_DECREF(exc_val);
        PyErr_SetString(PyExc_TypeError, "invalid exception object");
        return -1;
    }
    if (Py_IS_TYPE(exc_val, (PyTypeObject *)PyExc_StopIteration)) {
        Py_DECREF(exc_val);
        PyErr_SetString(PyExc_TypeError,
                        "StopIteration interacts badly with generators "
                        "and cannot be raised into a Future");
        return -1;
    }

    assert(!fut->fut_exception);
    assert(!fut->fut_exception_tb);
    fut->fut_exception = exc_val;
    fut->fut_exception_tb = PyException_GetTraceback(exc_val);
    fut->fut_state = STATE_FINISHED;

    if (future_schedule_callbacks(state, fut) == -1) {
        return -1;
    }

    fut->fut_log_tb = 1;
    return 0;
}

static PyObject *
create_cancelled_error(void *state, PyObject *msg)
{
    PyObject *exc;
    if (msg == NULL || msg == Py_None) {
        exc = PyObject_CallNoArgs(MOD_STATE_CAST(state)->CancelledError);
    } else {
        exc = PyObject_CallOneArg(MOD_STATE_CAST(state)->CancelledError, msg);
    }
    return exc;
}

static void
future_set_cancelled_error(void *state, FutureObj *fut)
{
    PyObject *exc = create_cancelled_error(state, fut->fut_cancel_msg);
    PyErr_SetObject(MOD_STATE_CAST(state)->CancelledError, exc);
    Py_DECREF(exc);

    _PyErr_ChainStackItem(&fut->fut_cancelled_exc_state);
}

static int
future_get_result(void* state, FutureObj *fut, PyObject **result)
{
    /* set as NULL until found. */
    *result = NULL;
  
    if (fut->fut_state == STATE_CANCELLED) {
        future_set_cancelled_error(state, fut);
        return -1;
    }

    if (fut->fut_state != STATE_FINISHED) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError, "Result is not set.");
        return -1;
    }

    fut->fut_log_tb = 0;
    if (fut->fut_exception != NULL) {
        PyObject *tb = fut->fut_exception_tb;
        if (tb == NULL) {
            tb = Py_None;
        }
        if (PyException_SetTraceback(fut->fut_exception, tb) < 0) {
            return -1;
        }
        Py_INCREF(fut->fut_exception);
        *result = fut->fut_exception;
        Py_CLEAR(fut->fut_exception_tb);
        return 1;
    }

    Py_INCREF(fut->fut_result);
    *result = fut->fut_result;
    return 0;
}

/* _asyncio_Future_exception_impl but modified */
static int
future_exception(void* state, FutureObj *self, PyObject** exc)
{
    if (!future_is_alive(self)) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError,
                        "Future object is not initialized.");
        *exc = NULL;
        return -1;
    }

    if (self->fut_state == STATE_CANCELLED) {
        future_set_cancelled_error(state, self);
        *exc = NULL;
        return -1;
    }

    if (self->fut_state != STATE_FINISHED) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError, "Exception is not set.");
        *exc = NULL;
        return -1;
    }

    if (self->fut_exception != NULL) {
        self->fut_log_tb = 0;
        Py_INCREF(self->fut_exception);
        *exc = self->fut_exception;
        return 1;
    }
    return 0;
}

static int
future_add_done_callback(void* state, FutureObj *fut, PyObject *arg, PyObject *ctx)
{
    if (!future_is_alive(fut)) {
        PyErr_SetString(PyExc_RuntimeError, "uninitialized Future object");
        return -1;
    }

    if (fut->fut_state != STATE_PENDING) {
        /* The future is done/cancelled, so schedule the callback
           right away. */
        if (call_soon(state, fut->fut_loop, arg, (PyObject*) fut, ctx)) {
            return -1;
        }
    }
    else {
        /* The future is pending, add a callback.

           Callbacks in the future object are stored as follows:

              callback0 -- a pointer to the first callback
              callbacks -- a list of 2nd, 3rd, ... callbacks

           Invariants:

            * callbacks != NULL:
                There are some callbacks in in the list.  Just
                add the new callback to it.

            * callbacks == NULL and callback0 == NULL:
                This is the first callback.  Set it to callback0.

            * callbacks == NULL and callback0 != NULL:
                This is a second callback.  Initialize callbacks
                with a new list and add the new callback to it.
        */

        if (fut->fut_callbacks == NULL && fut->fut_callback0 == NULL) {
            Py_INCREF(arg);
            fut->fut_callback0 = arg;
            Py_INCREF(ctx);
            fut->fut_context0 = ctx;
        }
        else {
            PyObject *tup = PyTuple_New(2);
            if (tup == NULL) {
                return -1;
            }
            Py_INCREF(arg);
            PyTuple_SET_ITEM(tup, 0, arg);
            Py_INCREF(ctx);
            PyTuple_SET_ITEM(tup, 1, (PyObject *)ctx);

            if (fut->fut_callbacks != NULL) {
                int err = PyList_Append(fut->fut_callbacks, tup);
                if (err) {
                    Py_DECREF(tup);
                    return -1;
                }
                Py_DECREF(tup);
            }
            else {
                fut->fut_callbacks = PyList_New(1);
                if (fut->fut_callbacks == NULL) {
                    Py_DECREF(tup);
                    return -1;
                }

                PyList_SET_ITEM(fut->fut_callbacks, 0, tup);  /* borrow */
            }
        }
    }

    return 0;
}

static int
future_cancel(void* state, FutureObj *fut, PyObject *msg)
{
    fut->fut_log_tb = 0;

    if (fut->fut_state != STATE_PENDING) {
        return 0;
    }
    fut->fut_state = STATE_CANCELLED;

    Py_XINCREF(msg);
    Py_XSETREF(fut->fut_cancel_msg, msg);

    if (future_schedule_callbacks(state, fut) == -1) {
        return -1;
    }
    return 1;
}

/* _asyncio_Future_remove_done_callback renamed */
static Py_ssize_t
future_remove_done_callback(void* state, FutureObj *self, PyObject *fn)
/*[clinic end generated code: output=5ab1fb52b24ef31f input=0a43280a149d505b]*/
{
    PyObject *newlist;
    Py_ssize_t len, i, j=0;
    Py_ssize_t cleared_callback0 = 0;

    ENSURE_FUTURE_ALIVE(state, self, -1)

    if (self->fut_callback0 != NULL) {
        int cmp = PyObject_RichCompareBool(self->fut_callback0, fn, Py_EQ);
        if (cmp == -1) {
            return -1;
        }
        if (cmp == 1) {
            /* callback0 == fn */
            Py_CLEAR(self->fut_callback0);
            Py_CLEAR(self->fut_context0);
            cleared_callback0 = 1;
        }
    }

    if (self->fut_callbacks == NULL) {
        return cleared_callback0;
    }

    len = PyList_GET_SIZE(self->fut_callbacks);
    if (len == 0) {
        Py_CLEAR(self->fut_callbacks);
        return cleared_callback0;
    }

    if (len == 1) {
        PyObject *cb_tup = PyList_GET_ITEM(self->fut_callbacks, 0);
        int cmp = PyObject_RichCompareBool(
            PyTuple_GET_ITEM(cb_tup, 0), fn, Py_EQ);
        if (cmp == -1) {
            return -1;
        }
        if (cmp == 1) {
            /* callbacks[0] == fn */
            Py_CLEAR(self->fut_callbacks);
            return (1 + cleared_callback0);
        }
        /* callbacks[0] != fn and len(callbacks) == 1 */
        return cleared_callback0;
    }

    newlist = PyList_New(len);
    if (newlist == NULL) {
        return -1;
    }

    // Beware: PyObject_RichCompareBool below may change fut_callbacks.
    // See GH-97592.
    for (i = 0;
         self->fut_callbacks != NULL && i < PyList_GET_SIZE(self->fut_callbacks);
         i++) {
        int ret;
        PyObject *item = PyList_GET_ITEM(self->fut_callbacks, i);
        Py_INCREF(item);
        ret = PyObject_RichCompareBool(PyTuple_GET_ITEM(item, 0), fn, Py_EQ);
        if (ret == 0) {
            if (j < len) {
                PyList_SET_ITEM(newlist, j, item);
                j++;
                continue;
            }
            ret = PyList_Append(newlist, item);
        }
        Py_DECREF(item);
        if (ret < 0) {
            goto fail;
        }
    }

    // Note: fut_callbacks may have been cleared.
    if (j == 0 || self->fut_callbacks == NULL) {
        Py_CLEAR(self->fut_callbacks);
        Py_DECREF(newlist);
        return (len + cleared_callback0);
    }

    if (j < len) {
        Py_SET_SIZE(newlist, j);
    }
    j = PyList_GET_SIZE(newlist);
    len = PyList_GET_SIZE(self->fut_callbacks);
    if (j != len) {
        if (PyList_SetSlice(self->fut_callbacks, 0, len, newlist) < 0) {
            goto fail;
        }
    }
    Py_DECREF(newlist);
    return (len - j + cleared_callback0);

fail:
    Py_DECREF(newlist);
    return -1;
}

/* TODO: Perhaps this functional approch would be better 
than squashing functions into the C-API itself? */

/* Orgininal Name: FutureObj_get_callbacks */
static PyObject *
future_get_callbacks(void* state, FutureObj *fut)
{
    Py_ssize_t i;

    ENSURE_FUTURE_ALIVE(state, fut, NULL)

    if (fut->fut_callback0 == NULL) {
        if (fut->fut_callbacks == NULL) {
            Py_RETURN_NONE;
        }

        Py_INCREF(fut->fut_callbacks);
        return fut->fut_callbacks;
    }

    Py_ssize_t len = 1;
    if (fut->fut_callbacks != NULL) {
        len += PyList_GET_SIZE(fut->fut_callbacks);
    }


    PyObject *new_list = PyList_New(len);
    if (new_list == NULL) {
        return NULL;
    }

    PyObject *tup0 = PyTuple_New(2);
    if (tup0 == NULL) {
        Py_DECREF(new_list);
        return NULL;
    }

    Py_INCREF(fut->fut_callback0);
    PyTuple_SET_ITEM(tup0, 0, fut->fut_callback0);
    assert(fut->fut_context0 != NULL);
    Py_INCREF(fut->fut_context0);
    PyTuple_SET_ITEM(tup0, 1, (PyObject *)fut->fut_context0);

    PyList_SET_ITEM(new_list, 0, tup0);

    if (fut->fut_callbacks != NULL) {
        for (i = 0; i < PyList_GET_SIZE(fut->fut_callbacks); i++) {
            PyObject *cb = PyList_GET_ITEM(fut->fut_callbacks, i);
            Py_INCREF(cb);
            PyList_SET_ITEM(new_list, i + 1, cb);
        }
    }
    return new_list;
}

/* _asyncio_Task_cancel_impl */
static int
task_cancel(void* state, TaskObj *self, PyObject *msg)
/*[clinic end generated code: output=c66b60d41c74f9f1 input=f4ff8e8ffc5f1c00]*/
{
    self->task_log_tb = 0;

    /* On 3.10 this is apparently not an error... */
    if (self->task_state != STATE_PENDING) {
        return 0;
    }

    if (self->task_fut_waiter) {
        PyObject *res;
        int is_true;

        PyObject* cancel_name = PyUnicode_InternFromString("cancel");
        if (cancel_name == NULL){
            return -1;
        }
        res = PyObject_CallMethodOneArg(self->task_fut_waiter,
                                    cancel_name, msg);
        Py_DECREF(cancel_name);
        if (res == NULL) {
            return NULL;
        }
        is_true = PyObject_IsTrue(res);
        Py_DECREF(res);
        if (is_true < 0) {
            return -1;
        }

        if (is_true) {
            return 1;
        }
    }

    self->task_must_cancel = 1;
    Py_XINCREF(msg);
    Py_XSETREF(self->task_cancel_msg, msg);
    return 1;
}



/***************************************************************************
 * Capsule function implementations                                        *
 ***************************************************************************/

/* AIOCAPI_GENERATED_STUBS_BEGIN */
/* Auto-generated from src/aiocapi/aiocapi.h */
/* Re-run: python tools/fetch.py scaffold 3.10 */
/* Do not remove the BEGIN/END markers; bodies between them are yours. */

static PyObject*
aiocapi_310_Future_New(void* state, PyObject* loop)
{
    PyObject* self = future_tp_alloc(state);
    if (self == NULL){
        return NULL;
    }
    if (future_tp_init(state, self, loop) < 0){
        return NULL;
    }
    return self;
}

static int
aiocapi_310_Future_SetResult(void* state, PyObject* self, PyObject* result)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    FutureObj* fut = _Future_CAST(self);
    return future_set_result(state, fut, result);
}

static int
aiocapi_310_Future_SetException(void* state, PyObject* self, PyObject* exc)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    FutureObj* fut = _Future_CAST(self);
    return future_set_exception(state, fut, exc);
}

static int
aiocapi_310_Future_Cancel(void* state, PyObject* self, PyObject* msg)
{
    /* TODO(aiocapi): implement Future_Cancel for CPython 3.10
     *
     * Preferred order:
     *   1) direct field access on FutureObj/TaskObj when safe (getters/state)
     *   2) Python method fallback for tricky mutators (set_result, callbacks)
     *   3) full re-implementation once behaviour matches tests
     *
     * Capsule slot: AioCAPI.Future_Cancel
     */
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    FutureObj* fut = _Future_CAST(self);
    return future_cancel(state, fut, msg);
}

static int
aiocapi_310_Future_Done(void* state, PyObject* self)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }

    FutureObj* fut = _Future_CAST(self);

    /* future_is_alive */
    if (fut->fut_loop == NULL) {
        return 0;
    }
    int is_alive = (fut->fut_loop != NULL);
    return ((is_alive) && (fut->fut_state != STATE_PENDING));
}

static int
aiocapi_310_Future_Cancelled(void* state, PyObject* self)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    FutureObj* fut = _Future_CAST(self);
    int is_alive = (fut->fut_loop != NULL);
    return ((is_alive) && (fut->fut_state == STATE_CANCELLED));
}

static int
aiocapi_310_Future_AddDoneCallback(void* state, PyObject* self, PyObject* fn, PyObject* context)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    return future_add_done_callback(state, _Future_CAST(self), fn, context);
}

static Py_ssize_t
aiocapi_310_Future_RemoveDoneCallback(void* state, PyObject* self, PyObject* fn)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    return future_remove_done_callback(state, _Future_CAST(self), fn);
}

static int
aiocapi_310_Future_GetState(void* state, PyObject* self)
{
    /* TODO: Don't implement this in 3.9 because it has no state to carry IIRC otherwise will have
    to implement whatever it carries for us... */
    FutureObj* fut = _Future_CAST(self);
    if (fut->fut_loop == NULL) {
        PyErr_SetString(PyExc_RuntimeError,
                        "Future object is not initialized.");
        return -1;
    }
    return fut->fut_state;
}

static PyObject*
aiocapi_310_Future_GetLoop(void* state, PyObject* self)
{
    /* We can implement what we have for 3.11 here */
    if (future_tp_check(state, self) < 0){
        return NULL;
    }
    FutureObj* fut = _Future_CAST(self);
    if (fut->fut_loop == NULL){
        Py_RETURN_NONE;
    }
    /* easier shortcut than FutureObj_get_loop's implementation */
    return Py_NewRef(fut->fut_loop);
}

static PyObject*
aiocapi_310_Future_GetCallbacks(void* state, PyObject* self)
{
    if (future_tp_check(state, self) < 0){
        return NULL;
    }
    return future_get_callbacks(state, _Future_CAST(self));
}

static int
aiocapi_310_Future_GetResult(void* state, PyObject* self, PyObject** result)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    return future_get_result(state, _Future_CAST(self), result);
}

static int
aiocapi_310_Future_GetException(void* state, PyObject* self, PyObject** exception)
{
    /* TODO(aiocapi): implement Future_GetException for CPython 3.10
     *
     * Preferred order:
     *   1) direct field access on FutureObj/TaskObj when safe (getters/state)
     *   2) Python method fallback for tricky mutators (set_result, callbacks)
     *   3) full re-implementation once behaviour matches tests
     *
     * Capsule slot: AioCAPI.Future_GetException
     */
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    return future_exception(state, _Future_CAST(self), exception);
}

static PyObject*
aiocapi_310_Task_New(void* state, PyObject* coro, PyObject* loop, PyObject* name, PyObject* context, int eager_start)
{
    /* TODO(aiocapi): implement Task_New for CPython 3.10
     *
     * Preferred order:
     *   1) direct field access on FutureObj/TaskObj when safe (getters/state)
     *   2) Python method fallback for tricky mutators (set_result, callbacks)
     *   3) full re-implementation once behaviour matches tests
     *
     * Capsule slot: AioCAPI.Task_New
     */
    PyErr_SetString(PyExc_NotImplementedError,
                    "aiocapi_310_Task_New is not implemented yet");
    return NULL;
}

static PyObject*
aiocapi_310_Task_GetCoro(void* state, PyObject* self)
{
    /* TODO(aiocapi): implement Task_GetCoro for CPython 3.10
     *
     * Preferred order:
     *   1) direct field access on FutureObj/TaskObj when safe (getters/state)
     *   2) Python method fallback for tricky mutators (set_result, callbacks)
     *   3) full re-implementation once behaviour matches tests
     *
     * Capsule slot: AioCAPI.Task_GetCoro
     */
    if (task_tp_check(state, self) < 0){
        return NULL;
    }
    TaskObj* task = _Task_CAST(self);
    RETURN_PYOBJECT_IF_NOT_NULL(task->task_coro); 
}

static PyObject*
aiocapi_310_Task_GetName(void* state, PyObject* self)
{
    /* TODO(aiocapi): implement Task_GetName for CPython 3.10
     *
     * Preferred order:
     *   1) direct field access on FutureObj/TaskObj when safe (getters/state)
     *   2) Python method fallback for tricky mutators (set_result, callbacks)
     *   3) full re-implementation once behaviour matches tests
     *
     * Capsule slot: AioCAPI.Task_GetName
     */
    if (task_tp_check(state, self) < 0){
        return NULL;
    }
    TaskObj* task = _Task_CAST(self);
    RETURN_PYOBJECT_IF_NOT_NULL(task->task_name);
}

static PyObject*
aiocapi_310_Task_GetConext(void* state, PyObject* self)
{
    PyErr_SetString(PyExc_NotImplementedError,
                    "Task_GetConext is not implemented until 3.12");
    return NULL;
}


static int
aiocapi_310_Task_SetName(void* state, PyObject* self, PyObject* name)
{
    if (task_tp_check(state, self) < 0){
        return -1;
    }
    TaskObj* task = _Task_CAST(self);

    if (!PyUnicode_CheckExact(name)) {
        name = PyObject_Str(name);
        if (name == NULL) {
            return -1;
        }
    } else {
        Py_INCREF(name);
    }
    Py_XSETREF(task->task_name, name);
    return 0;
}

static int
aiocapi_310_Task_Cancel(void* state, PyObject* self, PyObject* msg)
{
    /* TODO(aiocapi): implement Task_Cancel for CPython 3.10
     *
     * Preferred order:
     *   1) direct field access on FutureObj/TaskObj when safe (getters/state)
     *   2) Python method fallback for tricky mutators (set_result, callbacks)
     *   3) full re-implementation once behaviour matches tests
     *
     * Capsule slot: AioCAPI.Task_Cancel
     */
    if (task_tp_check(state, self) < 0){
        return -1;
    }
    return task_cancel(state, _Task_CAST(self), msg);
}

static int
aiocapi_310_Task_Cancelling(void* state, PyObject* self)
{
    PyErr_SetString(PyExc_NotImplementedError,
                    "Task.cancelling not implemented until 3.11");
    return -1;
}

static int
aiocapi_310_Task_Uncancel(void* state, PyObject* self)
{
    PyErr_SetString(PyExc_NotImplementedError,
                    "Task.uncancel not implemented until 3.11");
    return -1;
}

static int
aiocapi_310_Asyncio_IsFuture(void* state, PyObject* obj)
{
    if (_Future_Check(state, obj) || _Task_Check(state, obj)){
        return 1;
    }
    return PyObject_HasAttrString(obj, "_asyncio_future_blocking");
}

static int
aiocapi_310_Asyncio_IsCoroutine(void* state, PyObject* obj)
{
    return is_coroutine(state, obj);
}



/***************************************************************************
 * Capsule Setup implementation                                            *
 ***************************************************************************/

static void
_capsule_free(AioCAPI* capi)
{
    PyMem_Free(capi);
}

static void
_capsule_destructor(PyObject* o)
{
    AioCAPI* capi =
        (AioCAPI*)PyCapsule_GetPointer(o, AioCAPI_CAPSULE_NAME);
    _capsule_free(capi);
}

static PyObject*
new_capsule(mod_state* state) 
{
    AioCAPI* capi = (AioCAPI*)PyMem_Malloc(sizeof(AioCAPI));
    if (capi == NULL){
        PyErr_NoMemory();
        return NULL;
    }

    capi->state = ((void*)state);
    capi->version = AioCAPI_VERSION;

    /* Types & Exceptions */
    capi->Future_Type = state->FutureType;
    capi->Task_Type = state->TaskType;
    capi->Exc_CancelledError = state->CancelledError;
    capi->Exc_InvalidStateError = state->InvalidStateError;

    /* Functions */
    capi->Future_New = aiocapi_310_Future_New;
    capi->Future_SetResult = aiocapi_310_Future_SetResult;
    capi->Future_SetException = aiocapi_310_Future_SetException;
    capi->Future_Cancel = aiocapi_310_Future_Cancel;
    capi->Future_Done = aiocapi_310_Future_Done;
    capi->Future_Cancelled = aiocapi_310_Future_Cancelled;
    capi->Future_AddDoneCallback = aiocapi_310_Future_AddDoneCallback;
    capi->Future_RemoveDoneCallback = aiocapi_310_Future_RemoveDoneCallback;
    capi->Future_GetState = aiocapi_310_Future_GetState;
    capi->Future_GetLoop = aiocapi_310_Future_GetLoop;
    capi->Future_GetCallbacks = aiocapi_310_Future_GetCallbacks;
    capi->Future_GetResult = aiocapi_310_Future_GetResult;
    capi->Future_GetException = aiocapi_310_Future_GetException;
    capi->Task_New = aiocapi_310_Task_New;
    capi->Task_GetCoro = aiocapi_310_Task_GetCoro;
    capi->Task_GetName = aiocapi_310_Task_GetName;
    capi->Task_GetConext = aiocapi_310_Task_GetConext;
    capi->Task_SetName = aiocapi_310_Task_SetName;
    capi->Task_Cancel = aiocapi_310_Task_Cancel;
    capi->Task_Cancelling = aiocapi_310_Task_Cancelling;
    capi->Task_Uncancel = aiocapi_310_Task_Uncancel;
    capi->Asyncio_IsFuture = aiocapi_310_Asyncio_IsFuture;
    capi->Asyncio_IsCoroutine = aiocapi_310_Asyncio_IsCoroutine;


    PyObject* ret =
        PyCapsule_New(capi, AioCAPI_CAPSULE_NAME, _capsule_destructor);
    if (ret == NULL) {
        _capsule_free(capi);
    }
    return ret;
}

#ifdef __cplusplus
}
#endif

#endif /* CPYTHON_ASYNCIO_310 */

#endif /* __FUTURE_310_H__ */
