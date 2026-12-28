from typing import Any

from aiocapi import Future, Task

class CythonFuture(Future):
    """Tests a base future with capi functions"""

class CythonTask(Task):
    """Tests a base task with capi functions"""

class HybridFuture(Future):
    """
    Tests a future featuring a hanful of 
    hybrid subclassed cpdef functions to work with.
    Tests that allow this to co-exist can always be made
    incase some functionality doesn't match up.
    """

class HybridTask(Task):
    """Tests a task featuring cpdef functions to work with."""


class ModifiedCythonFuture(CythonFuture):
    """A Cython future with addtional fields for testing inheritance works
    and can be harmonized. this uses a Py_ssize_t object that must be 
    memorized during the test. Test sees if subclassing with extra
    attributes is possible."""

    def set_value(self, value: int) -> None:
        ...

    def get_value(self) -> int:
        ...


class ModifiedCythonTask(CythonTask):
    """A Cython future with addtional fields for testing inheritance works
    and can be harmonized. this uses a Py_ssize_t object that must be 
    memorized during the test. Test sees if subclassing with extra
    attributes is possible."""

    def set_value(self, value: int) -> None:
        ...

    def get_value(self) -> int:
        ...

# don't forget Future_New (important for code coverage)
def default_future_factory(loop=None) -> Future[Any]:...
# Task factory for Task_New coverage
def default_task_factory(coro, *, loop=None, name=None, context=None, eager_start=False) -> Task[Any]:...

