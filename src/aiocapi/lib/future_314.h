#ifndef __FUTURE_314_H__
#define __FUTURE_314_H__

#include <Python.h>

#if (PY_MAJOR_VERSION == 3 && PY_MINOR_VERSION == 14)
#  define CPYTHON_ASYNCIO_314
#endif

#ifdef CPYTHON_ASYNCIO_314

#ifdef __cplusplus
extern "C" {
#endif

/* get the capsule for later, it's a special tool that we save for later... */
#include "../aiocapi.h"
#include "state.h"
#include "pythoncapi_compat.h"
#include "llist_port.h"

/***************************************************************************
 * Struct definitions (fill from refs/asyncio_314.c)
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
    PyObject* fut_context0;
    PyObject* fut_callbacks;
    PyObject* fut_exception;
    PyObject* fut_exception_tb;
    PyObject* fut_result;
    PyObject* fut_source_tb;
    PyObject* fut_cancel_msg;
    PyObject* fut_cancelled_exc;
    PyObject* fut_awaited_by;
    fut_state fut_state;
    char fut_is_task;
    char fut_awaited_by_is_set;
    unsigned fut_log_tb: 1;
    unsigned fut_blocking: 1;
} FutureObj;

typedef struct {
    PyObject_HEAD
    PyObject *task_loop;
    PyObject *task_callback0;
    PyObject *task_context0;
    PyObject *task_callbacks;
    PyObject *task_exception;
    PyObject *task_exception_tb;
    PyObject *task_result;
    PyObject *task_source_tb;
    PyObject *task_cancel_msg;
    PyObject *task_cancelled_exc;
    PyObject *task_awaited_by;
    fut_state task_state;
    char task_is_task;
    char task_awaited_by_is_set;
    unsigned task_log_tb: 1;
    unsigned task_blocking: 1;
    unsigned task_must_cancel: 1;
    unsigned task_log_destroy_pending: 1;
    int task_num_cancels_requested;
    PyObject *task_fut_waiter;
    PyObject *task_coro;
    PyObject *task_name;
    PyObject *task_context;
    struct llist_node task_node;
#ifdef Py_GIL_DISABLED
    uint64_t task_tstate_id;
#endif
} TaskObj;

#define _Future_CAST(op) _Py_CAST(FutureObj*, (op))
#define _Task_CAST(op) _Py_CAST(TaskObj*, (op))

/* Compatibility for _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED
 * This is an internal CPython debug assertion for free-threaded builds.
 * On every public / stable build (including normal 3.14) it is a no-op.
 * Do not try to re-implement the real check — the required internals
 * are not part of the public or stable ABI.
 */
#ifndef _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED
#  define _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED(op)  /* no-op */
#endif

// Needed, Do not try this at home!
extern PyAPI_FUNC(int) _Py_IsInterpreterFinalizing(PyInterpreterState *interp);


#ifdef Py_GIL_DISABLED
/* Don't try this at home kids. It's only used to follow the **exact** instructons outlined in
  unregister_task function. You should **never** try using these things for other purposes. */
extern PyAPI_FUNC(void) _PyEval_StopTheWorld(PyInterpreterState *interp);
extern PyAPI_FUNC(void) _PyEval_StartTheWorld(PyInterpreterState *interp);
#endif /* Py_GIL_DISABLED */




/***************************************************************************
 * Borrowed asyncio function implementations                               *
 ***************************************************************************/

static int
call_soon(void *state, PyObject *loop, PyObject *func, PyObject *arg,
          PyObject *ctx)
{
    PyObject *handle;

    if (ctx == NULL) {
        PyObject *stack[] = {loop, func, arg};
        size_t nargsf = 3 | PY_VECTORCALL_ARGUMENTS_OFFSET;
        handle = PyObject_VectorcallMethod(
            MOD_STATE_CAST(state)->call_soon_name, stack, nargsf, NULL);
    }
    else {
        /* All refs in 'stack' are borrowed. */
        PyObject *stack[4];
        size_t nargs = 2;
        stack[0] = loop;
        stack[1] = func;
        if (arg != NULL) {
            stack[2] = arg;
            nargs++;
        }
        stack[nargs] = (PyObject *)ctx;
        size_t nargsf = nargs | PY_VECTORCALL_ARGUMENTS_OFFSET;
        handle = PyObject_VectorcallMethod(
            MOD_STATE_CAST(state)->call_soon_name, 
            stack, nargsf, MOD_STATE_CAST(state)->context_kwname
        );
    }

    if (handle == NULL) {
        return -1;
    }
    Py_DECREF(handle);
    return 0;
}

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
    PyObject* iscoroutine_typecache = MOD_STATE_CAST(state)->iscoroutine_typecache;

    if (PySet_GET_SIZE(iscoroutine_typecache) < 100) {
        /* Just in case we don't want to cache more than 100
           positive types.  That shouldn't ever happen, unless
           someone stressing the system on purpose.
        */
        if (PySet_Add(iscoroutine_typecache, (PyObject*) Py_TYPE(coro))) {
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


static inline void
unregister_task_safe(TaskObj *task)
{
    if (task->task_node.next == NULL) {
        // not registered
        assert(task->task_node.prev == NULL);
        return;
    }
    llist_remove(&task->task_node);
}

static void
unregister_task(TaskObj *task)
{
#ifdef Py_GIL_DISABLED
    PyThreadState *tstate = PyThreadState_GET();
    // The task can only be on this thread's list if this thread state
    // registered it, in which case no locking is needed.
    if (task->task_tstate_id == tstate->id) {
        unregister_task_safe(task);
    }
    else {
        // The task is on another thread's list or on the interpreter's
        // list of lingering tasks: stop the world to remove it.
        _PyEval_StopTheWorld(tstate->interp);
        unregister_task_safe(task);
        _PyEval_StartTheWorld(tstate->interp);
    }
#else
    unregister_task_safe(task);
#endif
}


static int
future_schedule_callbacks(void *state, FutureObj *fut)
{
    _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED(fut);

    assert(fut->fut_state != STATE_PENDING);

    if (_Task_Check(state, fut)) {
        // remove task from linked-list of tasks
        // as it is finished now
        TaskObj *task = (TaskObj *)fut;
        unregister_task(task);
    }

    if (fut->fut_callback0 != NULL) {
        /* There's a 1st callback */

        // Beware: An evil call_soon could alter fut_callback0 or fut_context0.
        // Since we are anyway clearing them after the call, whether call_soon
        // succeeds or not, the idea is to transfer ownership so that external
        // code is not able to alter them during the call.
        PyObject *fut_callback0 = fut->fut_callback0;
        fut->fut_callback0 = NULL;
        PyObject *fut_context0 = fut->fut_context0;
        fut->fut_context0 = NULL;

        int ret = call_soon(state, fut->fut_loop, fut_callback0,
                            (PyObject *)fut, fut_context0);
        Py_CLEAR(fut_callback0);
        Py_CLEAR(fut_context0);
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

    // Beware: An evil call_soon could change fut->fut_callbacks.
    // The idea is to transfer the ownership of the callbacks list
    // so that external code is not able to mutate the list during
    // the iteration.
    PyObject *callbacks = fut->fut_callbacks;
    fut->fut_callbacks = NULL;
    Py_ssize_t n = PyList_GET_SIZE(callbacks);
    for (Py_ssize_t i = 0; i < n; i++) {
        assert(PyList_GET_SIZE(callbacks) == n);
        PyObject *cb_tup = PyList_GET_ITEM(callbacks, i);
        PyObject *cb = PyTuple_GET_ITEM(cb_tup, 0);
        PyObject *ctx = PyTuple_GET_ITEM(cb_tup, 1);

        if (call_soon(state, fut->fut_loop, cb, (PyObject *)fut, ctx)) {
            Py_DECREF(callbacks);
            return -1;
        }
    }
    Py_DECREF(callbacks);
    return 0;
}

static int
future_set_result(void *state, FutureObj *fut, PyObject *res)
{
    _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED(fut);

    if (future_ensure_alive(fut)) {
        return -1;
    }

    if (fut->fut_state != STATE_PENDING) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError, "invalid state");
        return -1;
    }

    assert(!fut->fut_result);
    fut->fut_result = Py_NewRef(res);
    fut->fut_state = STATE_FINISHED;

    if (future_schedule_callbacks(state, fut) == -1) {
        return -1;
    }
    return 0;
}

static int
future_set_exception(void *state, FutureObj *fut, PyObject *exc)
{
    _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED(fut);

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
        exc_val = Py_NewRef(exc);
    }
    if (!PyExceptionInstance_Check(exc_val)) {
        Py_DECREF(exc_val);
        PyErr_SetString(PyExc_TypeError, "invalid exception object");
        return -1;
    }
    if (PyErr_GivenExceptionMatches(exc_val, PyExc_StopIteration)) {
        const char *msg = "StopIteration interacts badly with "
                          "generators and cannot be raised into a "
                          "Future";
        PyObject *message = PyUnicode_FromString(msg);
        if (message == NULL) {
            Py_DECREF(exc_val);
            return -1;
        }
        PyObject *err = PyObject_CallOneArg(PyExc_RuntimeError, message);
        Py_DECREF(message);
        if (err == NULL) {
            Py_DECREF(exc_val);
            return -1;
        }
        assert(PyExceptionInstance_Check(err));

        PyException_SetCause(err, Py_NewRef(exc_val));
        PyException_SetContext(err, Py_NewRef(exc_val));
        Py_DECREF(exc_val);
        exc_val = err;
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
create_cancelled_error(void *state, FutureObj *fut)
{
    _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED(fut);

    PyObject *exc;
    if (fut->fut_cancelled_exc != NULL) {
        /* transfer ownership */
        exc = fut->fut_cancelled_exc;
        fut->fut_cancelled_exc = NULL;
        return exc;
    }
    PyObject *msg = fut->fut_cancel_msg;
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
    _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED(fut);

    PyObject *exc = create_cancelled_error(state, fut);
    if (exc == NULL) {
        return;
    }
    PyErr_SetObject(MOD_STATE_CAST(state)->CancelledError, exc);
    Py_DECREF(exc);
}

static int
future_get_result(void *state, FutureObj *fut, PyObject **result)
{
    _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED(fut);

    if (fut->fut_state == STATE_CANCELLED) {
        future_set_cancelled_error(state, fut);
        *result = NULL;
        return -1;
    }

    if (fut->fut_state != STATE_FINISHED) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError,
                        "Result is not set.");
        *result = NULL;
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
        *result = Py_NewRef(fut->fut_exception);
        Py_CLEAR(fut->fut_exception_tb);
        return 1;
    }

    *result = Py_NewRef(fut->fut_result);
    return 0;
}

static int
future_add_done_callback(void *state, FutureObj *fut, PyObject *arg,
                         PyObject *ctx)
{
    _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED(fut);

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
            fut->fut_callback0 = Py_NewRef(arg);
            fut->fut_context0 = Py_NewRef(ctx);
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
future_cancel(void *state, FutureObj *fut, PyObject *msg)
{
    _Py_CRITICAL_SECTION_ASSERT_OBJECT_LOCKED(fut);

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

static Py_ssize_t
future_remove_done_callback(void* state, FutureObj *self, 
                                          PyObject *fn)
{
    PyObject *newlist;
    Py_ssize_t len, i, j=0;
    Py_ssize_t cleared_callback0 = 0;


    ENSURE_FUTURE_ALIVE(state, self, -1)

    if (self->fut_callback0 != NULL) {
        // Beware: An evil PyObject_RichCompareBool could free fut_callback0
        // before a recursive call is made with that same arg. For details, see
        // https://github.com/python/cpython/pull/125967#discussion_r1816593340.
        PyObject *fut_callback0 = Py_NewRef(self->fut_callback0);
        int cmp = PyObject_RichCompareBool(fut_callback0, fn, Py_EQ);
        Py_DECREF(fut_callback0);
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
        return (cleared_callback0);
    }

    len = PyList_GET_SIZE(self->fut_callbacks);
    if (len == 0) {
        Py_CLEAR(self->fut_callbacks);
        return (cleared_callback0);
    }

    if (len == 1) {
        PyObject *cb_tup = PyList_GET_ITEM(self->fut_callbacks, 0);
        Py_INCREF(cb_tup);
        int cmp = PyObject_RichCompareBool(
            PyTuple_GET_ITEM(cb_tup, 0), fn, Py_EQ);
        Py_DECREF(cb_tup);
        if (cmp == -1) {
            return -1;
        }
        if (cmp == 1) {
            /* callbacks[0] == fn */
            Py_CLEAR(self->fut_callbacks);
            return (1 + cleared_callback0);
        }
        /* callbacks[0] != fn and len(callbacks) == 1 */
        return (cleared_callback0);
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

static PyObject *
future_get_callbacks(void* state, FutureObj *self)
{
    ENSURE_FUTURE_ALIVE(state, self, NULL)

    Py_ssize_t len = 0;
    if (self->fut_callback0 != NULL) {
        len++;
    }
    if (self->fut_callbacks != NULL) {
        len += PyList_GET_SIZE(self->fut_callbacks);
    }

    if (len == 0) {
        Py_RETURN_NONE;
    }

    PyObject *callbacks = PyList_New(len);
    if (callbacks == NULL) {
        return NULL;
    }

    Py_ssize_t i = 0;
    if (self->fut_callback0 != NULL) {
        PyObject *tup0 = PyTuple_New(2);
        if (tup0 == NULL) {
            Py_DECREF(callbacks);
            return NULL;
        }
        PyTuple_SET_ITEM(tup0, 0, Py_NewRef(self->fut_callback0));
        assert(self->fut_context0 != NULL);
        PyTuple_SET_ITEM(tup0, 1, Py_NewRef(self->fut_context0));
        PyList_SET_ITEM(callbacks, i, tup0);
        i++;
    }

    if (self->fut_callbacks != NULL) {
        for (Py_ssize_t j = 0; j < PyList_GET_SIZE(self->fut_callbacks); j++) {
            PyObject *cb = PyList_GET_ITEM(self->fut_callbacks, j);
            Py_INCREF(cb);
            PyList_SET_ITEM(callbacks, i, cb);
            i++;
        }
    }

    return callbacks;
}

// This is a critial section (Can't be inlined like previous versions)

static int 
future_get_exception(void* state, FutureObj* fut, PyObject** exception){
    if (!future_is_alive(fut)) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError,
                        "Future object is not initialized.");
        *exception = NULL;
        return -1;
    }

    if (fut->fut_state == STATE_CANCELLED) {
        future_set_cancelled_error(state, fut);
        *exception = NULL;
        return -1;
    }

    if (fut->fut_state != STATE_FINISHED) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError,
                        "Exception is not set.");
        return -1;
    }

    if (fut->fut_state != STATE_FINISHED) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError, "Exception is not set.");
        return -1;
    }

    if (fut->fut_exception != NULL) {
        fut->fut_log_tb = 0;
        *exception = Py_NewRef(fut->fut_exception);
        return 1;
    }
    return 0;
}

/* Really all of these can't be inlined because they belong to a critical section. 
(except for get_context) contextvars is listed as being threadsafe 
will still give it a function however to keep things in sync.
*/

static PyObject *
task_get_coro(TaskObj *self)
{
    if (self->task_coro) {
        return Py_NewRef(self->task_coro);
    }
    Py_RETURN_NONE;
}

static PyObject *
task_get_context(TaskObj *self)
{
    if (self->task_context) {
        return Py_NewRef(self->task_context);
    }
    Py_RETURN_NONE;
}

static PyObject *
task_get_name(TaskObj *self)
/*[clinic end generated code: output=0ecf1570c3b37a8f input=92a8f30c85034249]*/
{
    if (self->task_name) {
        if (PyLong_CheckExact(self->task_name)) {
            // Formatting can run arbitrary code (e.g. a GC finalizer that logs
            // and re-enters get_name()), which may replace self->task_name.
            // Hold a strong reference to the counter while formatting it.
            PyObject *counter = Py_NewRef(self->task_name);
            PyObject *name = PyUnicode_FromFormat("Task-%S", counter);
            Py_DECREF(counter);
            if (name == NULL) {
                return NULL;
            }
            Py_SETREF(self->task_name, name);
        }
        return Py_NewRef(self->task_name);
    }

    Py_RETURN_NONE;
}

static int
task_set_name(TaskObj *self, PyObject *value)
{
    if (!PyUnicode_CheckExact(value)) {
        value = PyObject_Str(value);
        if (value == NULL) {
            return -1;
        }
    } else {
        Py_INCREF(value);
    }

    Py_XSETREF(self->task_name, value);
    return 0;
}


static int
task_cancel(void* state, TaskObj *self, PyObject *msg)
{
    self->task_log_tb = 0;

    if (self->task_state != STATE_PENDING) {
        return 0;
    }

    self->task_num_cancels_requested += 1;

    // These three lines are controversial.  See discussion starting at
    // https://github.com/python/cpython/pull/31394#issuecomment-1053545331
    // and corresponding code in tasks.py.
    // if (self->task_num_cancels_requested > 1) {
    //     Py_RETURN_FALSE;
    // }

    if (self->task_fut_waiter) {
        PyObject *res;
        int is_true;

        PyObject *fut_waiter = Py_NewRef(self->task_fut_waiter);
        res = PyObject_CallMethodOneArg(fut_waiter, MOD_STATE_CAST(state)->cancel_name, msg);
        Py_DECREF(fut_waiter);
        if (res == NULL) {
            return -1;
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


static int
future_init(void* state, FutureObj *fut, PyObject *loop)
{
    int is_true;

    Py_CLEAR(fut->fut_loop);
    Py_CLEAR(fut->fut_callback0);
    Py_CLEAR(fut->fut_context0);
    Py_CLEAR(fut->fut_callbacks);
    Py_CLEAR(fut->fut_result);
    Py_CLEAR(fut->fut_exception);
    Py_CLEAR(fut->fut_exception_tb);
    Py_CLEAR(fut->fut_source_tb);
    Py_CLEAR(fut->fut_cancel_msg);
    Py_CLEAR(fut->fut_cancelled_exc);
    Py_CLEAR(fut->fut_awaited_by);

    fut->fut_state = STATE_PENDING;
    fut->fut_log_tb = 0;
    fut->fut_blocking = 0;
    fut->fut_awaited_by_is_set = 0;
    fut->fut_is_task = 0;

    if (loop == Py_None || loop == NULL) {
        loop = Asyncio_GetEventLoop(state);
        if (loop == NULL) {
            return -1;
        }
    }
    else {
        Py_INCREF(loop);
    }
    fut->fut_loop = loop;
    is_true = Loop_GetDebug(state, fut->fut_loop);
    if (is_true < 0){
        return -1;
    }
    if (is_true && !_Py_IsInterpreterFinalizing(PyInterpreterState_GET())) {
        /* Only try to capture the traceback if the interpreter is not being
           finalized.  The original motivation to add a `Py_IsFinalizing()`
           call was to prevent SIGSEGV when a Future is created in a __del__
           method, which is called during the interpreter shutdown and the
           traceback module is already unloaded.
        */
        fut->fut_source_tb = Traceback_ExtractStack(state);
        if (fut->fut_source_tb == NULL) {
            return -1;
        }
    }
    return 0;
}


/***************************************************************************
 * Capsule function implementations                                        *
 ***************************************************************************/

/* AIOCAPI_GENERATED_STUBS_BEGIN */
/* Auto-generated from src/aiocapi/aiocapi.h */
/* Re-run: python tools/fetch.py scaffold 3.14 */
/* Do not remove the BEGIN/END markers; bodies between them are yours. */

static PyObject*
aiocapi_314_Future_New(void* state, PyObject* loop)
{
    PyObject* self = future_tp_alloc(state);
    if (self == NULL){
        return NULL;
    }
    if (future_init(state, _Future_CAST(self), loop) < 0){
        Py_DECREF(self);
        return NULL;
    }
    return self;
}

static int
aiocapi_314_Future_SetResult(void* state, PyObject* self, PyObject* result)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    ENSURE_FUTURE_ALIVE(state, self, -1);
    int ret = -1;
    AIOCAPI_CALL_CRITICAL_SECTION(ret, self, future_set_result, state, _Future_CAST(self), result);
    return ret;
}

static int
aiocapi_314_Future_SetException(void* state, PyObject* self, PyObject* exc)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    ENSURE_FUTURE_ALIVE(state, self, -1);
    int ret = -1;
    AIOCAPI_CALL_CRITICAL_SECTION(ret, self, future_set_exception, state, _Future_CAST(self), exc);
    return ret;
}

static int
aiocapi_314_Future_Cancel(void* state, PyObject* self, PyObject* msg)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    ENSURE_FUTURE_ALIVE(state, self, -1);
    int ret = -1;
    AIOCAPI_CALL_CRITICAL_SECTION(ret, self, future_cancel, state, _Future_CAST(self), msg);
    return ret;
}

static int
aiocapi_314_Future_Done(void* state, PyObject* self)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    /* it's a lot harder to stay accurate to asyncio once we hit Free-Threading 
    (as code can and will become messier) 
    so we will stay true to _asyncio_Future_done_impl for 3.14+
    */
    if (!future_is_alive(_Future_CAST(self)) || ((_Future_CAST(self)->fut_state) == STATE_PENDING)) {
        return 0;
    }
    else {
        return 1;
    }
}

static int
aiocapi_314_Future_Cancelled(void* state, PyObject* self)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    /* it's a lot harder to stay accurate to asyncio once we hit Free-Threading 
    (as code can and will become messier) 
    so we will stay true to _asyncio_Future_done_impl for 3.14+
    */
    if (future_is_alive(_Future_CAST(self)) && ((_Future_CAST(self)->fut_state) == STATE_CANCELLED)) {
        return 1;
    }
    else {
        return 0;
    }
}

static int
aiocapi_314_Future_AddDoneCallback(void* state, PyObject* self, PyObject* fn, PyObject* context)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    int ret = -1;
    Py_BEGIN_CRITICAL_SECTION(self);
    if (context == Py_None) {
        context = PyContext_CopyCurrent();
        if (context == NULL) {
            return -1;
        }
        ret = future_add_done_callback(state, _Future_CAST(self), fn, context);
        Py_DECREF(context);
    } else {
        ret = future_add_done_callback(state, _Future_CAST(self), fn, context);
    }
    Py_END_CRITICAL_SECTION();
    return ret;
}

static Py_ssize_t
aiocapi_314_Future_RemoveDoneCallback(void* state, PyObject* self, PyObject* fn)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    Py_ssize_t ret = -1;
    AIOCAPI_CALL_CRITICAL_SECTION(ret, self, future_remove_done_callback, state, _Future_CAST(self), fn);
    return ret;
}

static int
aiocapi_314_Future_GetState(void* state, PyObject* self)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    ENSURE_FUTURE_ALIVE(state, self, -1)
    return _Future_CAST(self)->fut_state;
}

static PyObject*
aiocapi_314_Future_GetLoop(void* state, PyObject* self)
{
    if (future_tp_check(state, self) < 0){
        return NULL;
    }
    ENSURE_FUTURE_ALIVE(state, self, NULL);

    PyObject* loop = NULL;
    FutureObj* fut = _Future_CAST(self);
    Py_BEGIN_CRITICAL_SECTION(self);
    loop = Py_NewRef(fut->fut_loop);
    Py_END_CRITICAL_SECTION();
    return loop;
}

static PyObject*
aiocapi_314_Future_GetCallbacks(void* state, PyObject* self)
{
    if (future_tp_check(state, self) < 0){
        return NULL;
    }
    PyObject* callbacks = NULL;
    AIOCAPI_CALL_CRITICAL_SECTION(callbacks, self, future_get_callbacks, state, _Future_CAST(self))
    return callbacks;
}

static int
aiocapi_314_Future_GetResult(void* state, PyObject* self, PyObject** result)
{
    if (future_tp_check(state, self) < 0){
        *result = NULL;
        return -1;
    }
    if (!future_is_alive(_Future_CAST(self))) {
        PyErr_SetString(MOD_STATE_CAST(state)->InvalidStateError,
                        "Future object is not initialized.");
        *result = NULL;
        return -1;
    }
    int res = -1;
    PyObject* _result = NULL;
    AIOCAPI_CALL_CRITICAL_SECTION(res, self, future_get_result, state, _Future_CAST(self), &_result)

    if (res == -1){
        *result = NULL;
        return -1;
    }
    if (res == 0){
        *result = _result;
        return 0;
    }
    // set result to NULL and raise obtained exception.
    PyErr_SetObject(PyExceptionInstance_Class(_result), _result);
    Py_DECREF(_result);
    *result = NULL;
    return -1;
}

static int
aiocapi_314_Future_GetException(void* state, PyObject* self, PyObject** exception)
{
    if (future_tp_check(state, self) < 0){
        return -1;
    }
    *exception = NULL;
    int ret = -1;
    AIOCAPI_CALL_CRITICAL_SECTION(ret, self, future_get_exception, state, _Future_CAST(self), exception)
    return ret;
}

static PyObject*
aiocapi_314_Task_New(void* state, PyObject* coro, PyObject* loop, PyObject* name, PyObject* context, int eager_start)
{
    PyObject* args[1];
    Py_ssize_t nargs = 0;
    PyObject* kwnames = PyDict_New();
    if (kwnames == NULL){
        return NULL;
    }

    // Macros that take care of the messy logic.
    ADD_PY_ARRAY_ARG(args, nargs, coro);
    ADD_PY_DICT_ARG(loop, kwnames, state);
    ADD_PY_DICT_ARG(name, kwnames, state);
    ADD_PY_DICT_ARG(context, kwnames, state);
    PyObject* eagar_start_obj = PyBool_FromLong(eager_start);
    if (eagar_start_obj == NULL){
        Py_DECREF(kwnames);
        return NULL;
    }
    if (PyDict_SetItem(kwnames, MOD_STATE_CAST(state)->task_eager_start_kw, eagar_start_obj) < 0){
        Py_DECREF(kwnames);
        return NULL;
    }
    return task_tp_new(state, nargs, args, kwnames);
}

static PyObject*
aiocapi_314_Task_GetCoro(void* state, PyObject* self)
{
    if (task_tp_check(state, self) < 0){
        return NULL;
    }
    PyObject* coro = NULL;
    AIOCAPI_CALL_CRITICAL_SECTION(coro, self, task_get_coro, _Task_CAST(self));
    return coro;
}

static PyObject*
aiocapi_314_Task_GetName(void* state, PyObject* self)
{
    if (task_tp_check(state, self) < 0){
        return NULL;
    }
    PyObject* coro = NULL;
    AIOCAPI_CALL_CRITICAL_SECTION(coro, self, task_get_name, _Task_CAST(self));
    return coro;
}

static PyObject*
aiocapi_314_Task_GetConext(void* state, PyObject* self)
{
    // NOTE: Contextvars is threadsafe, no Ciritcal Section required.
    // will give it an external function to keep the code organized however.
    if (task_tp_check(state, self) < 0){
        return NULL;
    }
    return task_get_context(_Task_CAST(self));
}


static int
aiocapi_314_Task_SetName(void* state, PyObject* self, PyObject* name)
{
    if (task_tp_check(state, self) < 0){
        return -1;
    }
    int ret = -1;
    AIOCAPI_CALL_CRITICAL_SECTION(ret, self, task_set_name, _Task_CAST(self), name);
    return ret;
}

static int
aiocapi_314_Task_Cancel(void* state, PyObject* self, PyObject* msg)
{
    if (task_tp_check(state, self) < 0){
        return -1;
    }
    int ret = -1;
    AIOCAPI_CALL_CRITICAL_SECTION(ret, self, task_cancel, state, _Task_CAST(self), msg);
    return ret;
}

static int
aiocapi_314_Task_Cancelling(void* state, PyObject* self)
{
    if (task_tp_check(state, self) < 0){
        return -1;
    }
    
    int ret;
    Py_BEGIN_CRITICAL_SECTION(self);
        ret = _Task_CAST(self)->task_num_cancels_requested;
    Py_END_CRITICAL_SECTION();
    return ret;
}

static int
aiocapi_314_Task_Uncancel(void* state, PyObject* self)
{
    if (task_tp_check(state, self) < 0){
        return -1;
    }
    int ret;
    TaskObj* task = _Task_CAST(self);
    Py_BEGIN_CRITICAL_SECTION(self);
    if (task->task_num_cancels_requested > 0) {
        task->task_num_cancels_requested -= 1;
        if (task->task_num_cancels_requested == 0) {
            task->task_must_cancel = 0;
        }
    }
    ret = task->task_num_cancels_requested;
    Py_END_CRITICAL_SECTION();
    return ret;
}

static int
aiocapi_314_Asyncio_IsFuture(void* state, PyObject* obj)
{
    // SEE: future_311.h aiocapi_311_Asyncio_IsFuture 
    // for a better detailed explanation of this function.
    // For now it's mostly custom and is meant to provide 
    // a speed boost for libraries like uvloop.
    if (_Future_Check(state, obj) || _Task_Check(state, obj)){
        return 1;
    }
    return PyObject_HasAttrString(obj, "_asyncio_future_blocking");
}

static int
aiocapi_314_Asyncio_IsCoroutine(void* state, PyObject* obj)
{
    return is_coroutine(state, obj);
}

/* AIOCAPI_GENERATED_STUBS_END */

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
    capi->Future_New = aiocapi_314_Future_New;
    capi->Future_SetResult = aiocapi_314_Future_SetResult;
    capi->Future_SetException = aiocapi_314_Future_SetException;
    capi->Future_Cancel = aiocapi_314_Future_Cancel;
    capi->Future_Done = aiocapi_314_Future_Done;
    capi->Future_Cancelled = aiocapi_314_Future_Cancelled;
    capi->Future_AddDoneCallback = aiocapi_314_Future_AddDoneCallback;
    capi->Future_RemoveDoneCallback = aiocapi_314_Future_RemoveDoneCallback;
    capi->Future_GetState = aiocapi_314_Future_GetState;
    capi->Future_GetLoop = aiocapi_314_Future_GetLoop;
    capi->Future_GetCallbacks = aiocapi_314_Future_GetCallbacks;
    capi->Future_GetResult = aiocapi_314_Future_GetResult;
    capi->Future_GetException = aiocapi_314_Future_GetException;
    capi->Task_New = aiocapi_314_Task_New;
    capi->Task_GetCoro = aiocapi_314_Task_GetCoro;
    capi->Task_GetName = aiocapi_314_Task_GetName;
    capi->Task_GetConext = aiocapi_314_Task_GetConext;
    capi->Task_SetName = aiocapi_314_Task_SetName;
    capi->Task_Cancel = aiocapi_314_Task_Cancel;
    capi->Task_Cancelling = aiocapi_314_Task_Cancelling;
    capi->Task_Uncancel = aiocapi_314_Task_Uncancel;
    capi->Asyncio_IsFuture = aiocapi_314_Asyncio_IsFuture;
    capi->Asyncio_IsCoroutine = aiocapi_314_Asyncio_IsCoroutine;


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

#endif /* CPYTHON_ASYNCIO_314 */

#endif /* __FUTURE_314_H__ */
