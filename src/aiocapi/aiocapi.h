#ifndef __AIOCAPI_H__
#define __AIOCAPI_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <Python.h>

typedef enum FutureState {
    /* Error is an addtional feature to help programmers error check. */
    FUT_ERROR = -1,
    FUT_PENDING = 0,
    FUT_CANCELLED = 1,
    FUT_FINISHED = 2
};

typedef struct _aio_capi AioCAPI;

/* Setup is based off Multidict's Newer C-API */

struct _aio_capi {

    /* Module state */
    void* state;

    /* C-API Version */
    int version;

    /* Types */
    PyTypeObject* Future_Type;
    PyTypeObject* Task_Type;

    /* Exceptions */
    PyObject* Exc_CancelledError;
    PyObject* Exc_InvalidStateError;


    /* Future API */
    PyObject* (*Future_New)(void* state, PyObject* loop);

    /* Future functions, 0: success  -1: failure */
    int (*Future_SetResult)(void* state, PyObject* self, PyObject* result);
    int (*Future_SetException)(void* state, PyObject* self, PyObject* exc);
    int (*Future_Cancel)(void* state, PyObject* self, PyObject* msg);
    int (*Future_Done)(void* state, PyObject* self);
    int (*Future_Cancelled)(void* state, PyObject* self);
    int (*Future_AddDoneCallback)(void* state, PyObject* self, PyObject* fn);
    int (*Future_RemoveDoneCallback)(void* state, PyObject* self, PyObject* fn);

    /* Future Getters */
    int (*Future_GetState)(void* state, PyObject* self);
    PyObject* (*Future_GetLoop)(void* state, PyObject* self);
    PyObject* (*Future_GetCallbacks)(void* state, PyObject* self);


    /* Future object Outcomes vary so this should 
     * utilize the integer approch. */

    /* 0: success -1: exception raised. */
    int (*Future_GetResult)(void* state, PyObject* self, PyObject** result);

    /* 0: success 1: have exception -1: raised exception.*/
    int (*Future_GetException)(void* state, PyObject* self, PyObject** exception);
    

    /* Task API */
    
    /* parameters of Task_New can be simply left blank if a 
     * python version doesn't support it. */
    PyObject* (*Task_New)(void* state, 
        PyObject* coro, 
        PyObject* loop, 
        PyObject* name, 
        PyObject* context,
        int eager_start
    );
    
    /* Task Getters */
    PyObject* (*Task_GetCoro)(void* state, PyObject* self);
    PyObject* (*Task_GetName)(void* state, PyObject* self);
    PyObject* (*Task_GetConext)(void* state, PyObject* self);
    PyObject* (*Task_GetStack)(void* state, PyObject* self, int limit);

    /* Task Setters */
    int (*Task_SetName)(void* state, PyObject* self, PyObject* name);

    int (*Task_Cancel)(void* state, PyObject* self, PyObject* msg);

    /* 3.11+ */
    int (*Task_Cancelling)(void* state, PyObject* self);
    int (*Task_Uncancel)(void* state, PyObject* self, PyObject* msg);


    /* Other useful tooling, these detect both pure and C Python types. */
    int (*Asyncio_IsFuture)(void* state, PyObject* obj);
    int (*Asyncio_IsCoroutine)(void* state, PyObject* obj);
};





#ifdef __cplusplus
}
#endif
#endif // __AIOCAPI_H__
