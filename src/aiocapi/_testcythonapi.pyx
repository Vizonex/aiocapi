# cython: freethreading_compatible = True

# NOTE: importing everything because the extension used to 
# code with cython has a few bugs https://github.com/ktnrg45/vs-code-cython
# where it fails to detect ctypedef class externs so if you
# see any awkard imports now you know, it's 
# made as workarounds for to an incomplete vscode extenison to read and understand.

from aiocapi cimport (
    Future, Future_AddDoneCallback,
    Future_Cancel, Future_Cancelled, Future_CancelNoMessage, 
    Future_Done, Future_GetCallbacks,
    Future_GetException, Future_GetLoop, Future_GetResult,
    Future_New, Future_RemoveDoneCallback,
    Future_SetException, Future_SetResult,
    import_aiocapi, AioAPI, Task, Task_Cancel, Task_Cancelling, Task_Check,
    Task_CheckExact, Task_GetContext, Task_GetCoro, Task_GetName,
    Task_GetStack, Task_New, Task_SetName, Task_Uncancel
)
from asyncio import Task as aio_Task
# be sure this is in your code otherwise (be in for the segafault festivals)
if import_aiocapi() < 0:
    raise
assert AioAPI != NULL, "NULL AFTER IMPORT DO NOT RUN!!!"


# XXX: Instead of needing to try and rely on multiple different
# defined functions you can simply subclass and build off of what
# python already provides you. we use the standard library's 
# test_asyncio.test_futures module and friends to give the best results
# back to us which ensures accuracy for each different python version 
# supported.

# C-API although a bit slower than CPython 

# (really you should only be subclassing functions that you 
# really need)

# NOTE: For best results you should make your cdef class exensions
# with external behaviors. 


cdef class CythonFuture(Future):
    def __init__(self, *, loop=None) -> None:
        super().__init__(loop=loop)

    def get_loop(self):
        return Future_GetLoop(self)

    # modified version of _callbacks
    @property
    def _callbacks(self):
        return Future_GetCallbacks(self)
    
    # NOTE: futures already have a _callbacks property but we can override it for now 
    # unless it crashes (which then I need to bring in more hacks & workarounds)

    def add_done_callback(self, fn, *, context = None) -> None:
        Future_AddDoneCallback(self, fn, context)

    def cancel(self, msg=None) -> bool:
        print("cacnel func")
        if not msg:
            return Future_CancelNoMessage(self)
        else:
            return Future_Cancel(self, msg)
    
    def cancelled(self) -> bool:
        # incase type is inquired transform the number into a boolean.
        return bool(Future_Cancelled(self)) 

    def done(self) -> bool:
        return bool(Future_Done(self))
    
    def result(self):
        return Future_GetResult(self)
    
    def exception(self) -> BaseException | None:
        return Future_GetException(self)
    
    def remove_done_callback(self, fn):
        return Future_RemoveDoneCallback(self, fn)

    def set_exception(self, exception) -> None:
        Future_SetException(self, exception)

    def set_result(self, object result) -> None:
        Future_SetResult(self, result)


cdef class CythonTask(Task):
    def __init__(self, *args, **kwargs) -> None:
        super().__init__(*args, **kwargs)
    
    def get_coro(self):
        return Task_GetCoro(self)
    
    def get_name(self) -> str:
        return Task_GetName(self)
    
    def set_name(self, name: object) -> None:
        Task_SetName(self, name)
    
    # GetStack is a Todo
    # def get_stack(self, *, limit: int | None = None):
    #     return Task_GetStack(self, limit or 0)

    def cancelling(self) -> int:
        return Task_Cancelling(self)
    
    def uncancel(self) -> int:
        return Task_Uncancel(self)
    


cdef class HybridTask(Task):
    def __init__(self, *args, **kwargs) -> None:
        super().__init__(*args, **kwargs)
    
    cpdef get_coro(self):
        return Task_GetCoro(self)
    
    cpdef get_name(self):
        return Task_GetName(self)
    
    cpdef set_name(self, object name):
        Task_SetName(self, name)
    
    # def get_stack(self, *, limit: int | None = None):
    #     return Task_GetStack(self, limit or 0)

    cpdef cancelling(self):
        return Task_Cancelling(self)
    
    cpdef uncancel(self):
        return Task_Uncancel(self)



cdef class HybridFuture(Future):
    """
    Tests a future featuring a hanful of 
    hybrid subclassed cpdef functions to work with.
    Tests that allow this to co-exist can always be made
    incase some functionality doesn't match up.
    """
    def __init__(self, *, loop=None) -> None:
        super().__init__(loop=loop)

    cpdef object get_loop(self):
        return Future_GetLoop(self)

    @property
    def _callbacks(self):
        return Future_GetCallbacks(self)
    
    # NOTE: futures already have a _callbacks property but we can override it for now 
    # unless it crashes (which then I need to bring in more hacks & workarounds)

    def add_done_callback(self, fn, *, context = None) -> None:
        Future_AddDoneCallback(self, fn, context)

    cpdef cancel(self, msg=None):
        if not msg:
            return Future_CancelNoMessage(self)
        else:
            return Future_Cancel(self, msg)
    
    cpdef bint cancelled(self):
        # incase type is inquired transform the number into a boolean.
        return <bint>Future_Cancelled(self)

    cpdef bint done(self):
        return <bint>Future_Done(self)
   
    cpdef object result(self):
        return Future_GetResult(self)
    
    cpdef object exception(self):
        return Future_GetException(self)
    
    cpdef remove_done_callback(self, fn):
        return Future_RemoveDoneCallback(self, fn)

    cpdef set_exception(self, exception):
        Future_SetException(self, exception)

    cpdef set_result(self, object result):
        Future_SetResult(self, result)
    

# This test determines how aiocapi could help _SyncSocketReaderFuture
# with uvloop at a later time.

cdef class ModifiedCythonFuture(CythonFuture):
    """A Cython future with addtional fields for testing inheritance works
    and can be harmonized. this uses a Py_ssize_t object that must be 
    memorized during the test. Test sees if subclassing with extra
    attributes is possible."""
    cdef:
        Py_ssize_t value

    def __init__(self, *, loop=None) -> None:
        super().__init__(loop=loop)
        self.value = 0

    cpdef set_value(self, Py_ssize_t value):
        self.value = value

    cpdef Py_ssize_t get_value(self):
        return self.value

cdef class ModifiedCythonTask(CythonTask):
    """A Cython future with addtional fields for testing inheritance works
    and can be harmonized. this uses a Py_ssize_t object that must be 
    memorized during the test. Test sees if subclassing with extra
    attributes is possible."""
    cdef:
        Py_ssize_t value

    def __init__(self, *args, **kwargs) -> None:
        super().__init__(*args, **kwargs)
        self.value = 0

    cpdef set_value(self, Py_ssize_t value):
        self.value = value

    cpdef Py_ssize_t get_value(self):
        return self.value


def default_future_factory(*, loop=None):
    return Future_New(loop)
