"""Verify desktop and job membership without reading any input events."""
import ctypes as C
from ctypes import wintypes as W
import json

u = C.WinDLL('user32', use_last_error=True)
k = C.WinDLL('kernel32', use_last_error=True)
u.GetThreadDesktop.argtypes = [W.DWORD]
u.GetThreadDesktop.restype = W.HANDLE
u.OpenInputDesktop.argtypes = [W.DWORD, W.BOOL, W.DWORD]
u.OpenInputDesktop.restype = W.HANDLE
u.GetUserObjectInformationW.argtypes = [W.HANDLE, C.c_int, W.LPVOID, W.DWORD, C.POINTER(W.DWORD)]
u.CloseDesktop.argtypes = [W.HANDLE]
k.GetCurrentThreadId.restype = W.DWORD
k.GetCurrentProcess.restype = W.HANDLE
k.IsProcessInJob.argtypes = [W.HANDLE, W.HANDLE, C.POINTER(W.BOOL)]


def name(desktop):
    buffer = C.create_unicode_buffer(256)
    size = W.DWORD()
    if not desktop or not u.GetUserObjectInformationW(desktop, 2, buffer, C.sizeof(buffer), C.byref(size)):
        raise C.WinError(C.get_last_error())
    return buffer.value


private = name(u.GetThreadDesktop(k.GetCurrentThreadId()))
active = u.OpenInputDesktop(0, False, 1)
try:
    visible = name(active)
finally:
    if active:
        u.CloseDesktop(active)
in_job = W.BOOL()
if not k.IsProcessInJob(k.GetCurrentProcess(), None, C.byref(in_job)):
    raise C.WinError(C.get_last_error())
assert private.startswith('RPCS3Test_') and private != visible and in_job.value
print(json.dumps(dict(process_desktop=private, input_desktop=visible, in_job=True)))
print('INPUT_ISOLATION_PASS')
