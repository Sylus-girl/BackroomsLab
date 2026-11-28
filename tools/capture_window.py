"""启动交互模式并截取窗口（含标题栏），证明标题栏显示 FPS 与相机坐标。"""
import ctypes
import ctypes.wintypes as wt
import subprocess
import time
from PIL import ImageGrab

EXE = r"D:\BackroomsLab\bin\Debug\BackroomsLab.exe"
OUT = r"D:\BackroomsLab\screenshots\window_interactive.png"

user32 = ctypes.windll.user32
try:
    ctypes.windll.shcore.SetProcessDpiAwareness(2)   # 让 GetWindowRect 返回物理像素
except Exception:
    user32.SetProcessDPIAware()


def find_window(pids):
    result = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def cb(hwnd, lparam):
        pid = wt.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        if pid.value in pids and user32.IsWindowVisible(hwnd):
            length = user32.GetWindowTextLengthW(hwnd)
            if length > 0:
                result.append(hwnd)
        return True

    user32.EnumWindows(cb, 0)
    return result[0] if result else None


proc = subprocess.Popen([EXE], cwd=r"D:\BackroomsLab")
time.sleep(4)
hwnd = find_window({proc.pid})
if not hwnd:
    proc.kill()
    raise SystemExit("window not found")

title_buf = ctypes.create_unicode_buffer(512)
user32.GetWindowTextW(hwnd, title_buf, 512)
print("TITLE:", title_buf.value)

user32.ShowWindow(hwnd, 9)
user32.SetForegroundWindow(hwnd)
time.sleep(1.5)

rect = wt.RECT()
user32.GetWindowRect(hwnd, ctypes.byref(rect))
box = (rect.left, rect.top, rect.right, rect.bottom)
print("RECT:", box)

img = ImageGrab.grab(bbox=box)
img.save(OUT)
print("SAVED:", OUT, img.size)

time.sleep(0.4)
proc.kill()
proc.wait(timeout=5)
print("closed")
