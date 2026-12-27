# Aiocapi
Low Level Helper Library for that exposes underlying asyncio functionality.



# How does it work?
Aiocapi exposes an underlying C-API to asyncio which allows
C to talk to asyncio in the fastest ways possible leading
to better preformance and less hotpaths (especially useful 
for cython and possibly rust) as well as multiple low level
event-loop implementations. 

It supports 3.10-3.15 currently as well as free-threading versions for 3.14 and 3.15.


## Implementing in C
It's possible to implement these features and more in C including

- Subclassing Future objects
- Manipulate Future & Task Objects 


```C
#include <Python.h>
#include "aiocapi.h"
#include "aiocapi_types.h"

#include <windows.h>

typedef struct {
    AioCAPI* asyncio_capi;
} mod_state;


typedef struct {
    PyFutureObject base;
    SOCKET fd;
} FutureWithSocket;


int fws_cancel_impl(mod_state* state, FutureWithSocket* self, PyObject* msg){
    closesocket(self->fd);

    if (Aio_Future_Cancel(state->asyncio_capi, self, msg) < 0){
        return -1;
    }
};
```


## Implementing in Cython
Like numpy this library is compile-able with cython support.
It is inspired by previous work done with multidict but in a friendlier format. 




```cython
from aiocapi cimport import_aiocapi, Future_New
# built the same as numpy as datetime likewise.
import_aiocapi()

cdef class MyLoop:
    ...
    
    def create_future(self):
        # Your eventloops now have something faster
        # to work with, no more suffering behind pure python 
        # calls & hot-paths, functions are all direct!
        return Future_New(self)
```

## Compilation of scripts
If your not using copies of `aiocapi.h` or `aiocapi_types.h` directly you can compile your projects the same way numpy does it.
```python

from setuptools import Extension, setup
import aiocapi

...
setup(
    Extension('extension_name', ...
        include_dirs=[aiocapi.get_include()])
)
...

```


## What isn't implemented yet

- `3.9` support is in the __I'll think about it state__ since
    `3.9` is being phased out and uvloop has yet to catch up and drop `3.9` support in favor of `3.10` for now if aiocapi is added immediately the `cherry-picker` going to be looked at if any changes are to be attempted for uvloop unless otherwise. `aiocapi` is planned for experiementation with `uvloop` regaurdless as it has lead to this project in the first place. Only reason `3.10` was added was because of uvloop still providing support for it.

- `Task_New` is going to be a bit confusing since we're limited
    to VectorCalls since we don't have direct access to task counters and stuff, it would require a bit of uneasy setups to work correctly so for now this feature is left dormant.




