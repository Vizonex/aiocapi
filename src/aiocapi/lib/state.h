#ifndef __STATE_H__
#define __STATE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <Python.h>

typedef struct {
    PyTypeObject* FutureType;
    PyTypeObject* TaskType;
    PyObject* InvalidStateError;
    PyObject* CancelledError;

} mod_state;




#ifdef __cplusplus
}
#endif


#endif // __STATE_H__