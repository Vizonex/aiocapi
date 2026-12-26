import faulthandler
import unittest
from asyncio import new_event_loop

from test.test_asyncio.test_futures import (
    BaseFutureDoneCallbackTests,
    BaseFutureTests,
)

from aiocapi import Future
from aiocapi._testcythonapi import (
    CythonFuture,
    HybridFuture,
    ModifiedCythonFuture,
    default_future_factory,
)

# if you didn't see _testcythonapi's code
# the classes are as follows.
# CythonFuture -> test Future CAPI in cython
# HybridFuture -> cpdef functions on everything possible with CAPI-backed code.
# ModifiedFuture -> subclass of C asyncio.Future with a Py_ssize_t exension value.


class FutureTests(BaseFutureTests):
    def new_test_loop(self):
        return new_event_loop()

class DoneCallbackTests(BaseFutureDoneCallbackTests):
    def new_test_loop(self):
        return new_event_loop()

    def _new_future(self):
        return self.cls(loop=self.loop)


class TestFutureNew(FutureTests, unittest.TestCase):
    cls = Future

    def _new_future(self, *args, **kwargs):
        return default_future_factory(*args, **kwargs)


# @unittest.skipIf(sys.version_info[:2] == (3,14), "TODO")
class TestCythonFuture(FutureTests, unittest.TestCase):
    cls = CythonFuture


# @unittest.skipIf(sys.version_info[:2] == (3,14), "TODO")
class TestHybridFuture(FutureTests, unittest.TestCase):
    cls = HybridFuture


# @unittest.skipIf(sys.version_info[:2] == (3,14), "TODO")
class TestCExtFuture(FutureTests, unittest.TestCase):
    cls = ModifiedCythonFuture

    def test_C_extension_modified_attributes(self):
        async def run():
            fut = self._new_future()
            fut.set_value(10)
            fut.set_result(20)
            result = await fut
            assert result == 20
            assert fut.get_value() == 10

        self.loop.run_until_complete(run())


# @unittest.skipIf(sys.version_info[:2] == (3,14), "TODO")
class TestCythonFutureDoneCallbacks(DoneCallbackTests, unittest.TestCase):
    cls = CythonFuture


# @unittest.skipIf(sys.version_info[:2] == (3,14), "TODO")
class TestHybridFutureDoneCallbacks(DoneCallbackTests, unittest.TestCase):
    cls = HybridFuture


# @unittest.skipIf(sys.version_info[:2] == (3,14), "TODO")
class TestCExtFutureDoneCallbacks(DoneCallbackTests, unittest.TestCase):
    cls = ModifiedCythonFuture


if __name__ == "__main__":
    # Enable if were diagnosing a problem...
    faulthandler.enable()
    unittest.main()
