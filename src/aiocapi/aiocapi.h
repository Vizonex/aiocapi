#ifndef __AIOCAPI_H__
#define __AIOCAPI_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <Python.h>

typedef enum FutureState {
    FUT_PENDING = 0,
    FUT_CANCELLED = 1,
    FUT_FINISHED = 2
};

typedef struct _aio_capi AioCAPI;

struct _aio_capi {

    /* Types */
    PyTypeObject* Future_Type;
    PyTypeObject* Task_Type;

    /* Exceptions */
    PyObject* Exc_CancelledError;
    PyObject* Exc_InvalidStateError;


    /* Future API */
    PyObject* (*Future_New)(PyObject* loop);

    /* Future functions, 0: success  -1: failure */
    int (*Future_SetResult)(PyObject* self, PyObject* result);
    int (*Future_SetException)(PyObject* self, PyObject* exc);
    int (*Future_Cancel)(PyObject* self, PyObject* msg);
    int (*Future_IsDone)(PyObject* self);
    int (*Future_Cancelled)(PyObject* self);
    int (*Future_AddDoneCallback)(PyObject* self, PyObject* fn);
    int (*Future_RemoveDoneCallback)(PyObject* self, PyObject* fn);

    /* Future Getters */
    int (*Future_GetState)(PyObject* self);
    PyObject* (*Future_GetLoop)(PyObject* self);
    PyObject* (*Future_GetCallbacks)(PyObject* self);


    /* Future object Outcomes vary so this should 
     * utilize the integer approch. */

    /* 0: success -1: exception raised. */
    int (*Future_GetResult)(PyObject* self, PyObject** result);

    /* 0: success 1: have exception -1: raised exception.*/
    int (*Future_GetException)(PyObject* self, PyObject** exception);
    

    /* Task API */
    
    /* parameters of Task_New can be simply left blank if a 
     * python version doesn't support it. */
    PyObject* (*Task_New)(
        PyObject* coro, 
        PyObject* loop, 
        PyObject* name, 
        PyObject* context,
        int eager_start
    );
    
    /* Task Getters */
    PyObject* (*Task_GetCoro)(PyObject* self);
    PyObject* (*Task_GetName)(PyObject* self);
    PyObject* (*Task_GetConext)(PyObject* self);
    PyObject* (*Task_GetStack)(PyObject* self, int limit);

    /* Task Setters */
    int (*Task_SetName)(PyObject* self, PyObject* name);


    /* Other Useful Apis, these detect both C & Pure Python types. */
    int (*IsCoroutine)(PyObject* obj);
    int (*IsFuture)(PyObject* obj);

    int (*Task_Cancel)(PyObject* self, PyObject* msg);

    /* 3.11+ */
    int (*Task_Cancelling)(PyObject* self);
    int (*Task_Uncancel)(PyObject* self, PyObject* msg);


    /* Other useful tooling, these detect both pure and C Python types. */
    int (*Asyncio_IsFuture)(PyObject* obj);
    int (*Asyncio_IsCoroutine)(PyObject* obj);
};





#ifdef __cplusplus
}
#endif
#endif // __AIOCAPI_H__