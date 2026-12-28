"""Win32 primitives for local project transactions."""
from contextlib import contextmanager
import ctypes as C
from ctypes import wintypes as W
import msvcrt
import os

kernel = C.WinDLL("kernel32", use_last_error=True)
kernel.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, W.LPVOID, W.DWORD, W.DWORD, W.HANDLE]
kernel.CreateFileW.restype = W.HANDLE
kernel.CloseHandle.argtypes = [W.HANDLE]
kernel.GetFileInformationByHandleEx.argtypes = [W.HANDLE, C.c_int, W.LPVOID, W.DWORD]
kernel.MoveFileExW.argtypes = [W.LPCWSTR, W.LPCWSTR, W.DWORD]


def open_handle(path, access, sharing, disposition):
    # OPEN_REPARSE_POINT protects the final component of the checked path.
    handle = kernel.CreateFileW(str(path), access, sharing, None, disposition, 0x200000, None)
    if handle == W.HANDLE(-1).value:
        error = C.get_last_error()
        if error in (2, 3):
            raise FileNotFoundError(2, "Project file not found", path)
        raise C.WinError(error)
    info = (W.DWORD * 2)()
    if not kernel.GetFileInformationByHandleEx(handle, 9, C.byref(info), C.sizeof(info)):
        error = C.get_last_error()
        kernel.CloseHandle(handle)
        raise C.WinError(error)
    if info[0] & (0x400 | 0x10):
        kernel.CloseHandle(handle)
        raise ValueError(f"Use a regular file without reparse points · {path}")
    return handle


def read_fd(path):
    handle = open_handle(path, 0x80000000, 7, 3)
    try:
        return msvcrt.open_osfhandle(handle, os.O_RDONLY | os.O_BINARY)
    except BaseException:
        kernel.CloseHandle(handle)
        raise


@contextmanager
def lock(root):
    # Retain the lockfile. Deleting and recreating it can split cooperating writers.
    try:
        handle = open_handle(root / ".gped-lock", 0xC0000000, 0, 4)
    except OSError as exc:
        if exc.winerror == 32:
            raise ValueError("Another project save is running · retry after it finishes") from None
        raise
    try:
        yield
    finally:
        kernel.CloseHandle(handle)


def move(source, target, replace=False):
    if not kernel.MoveFileExW(str(source), str(target), 8 | int(replace)):
        raise C.WinError(C.get_last_error())
