"""
src/companion/launch_parliament_direct.py
Direct one-click launcher for the Parliament Voting Chamber.
Starts the backend server and opens Microsoft Edge in dedicated App Mode.
"""

import os
import sys
import subprocess
import time
import urllib.request
import webbrowser
from pathlib import Path

# Project root: c:\Users\damia\OneDrive\Pulpit\mod
PROJECT_ROOT = Path(__file__).resolve().parent.parent.parent
if str(PROJECT_ROOT) not in sys.path:
    sys.path.insert(0, str(PROJECT_ROOT))

SERVER_PORT = 8080
URL = f"http://127.0.0.1:{SERVER_PORT}/"

def is_server_running():
    try:
        with urllib.request.urlopen(URL + "api/state", timeout=1) as resp:
            return resp.status == 200
    except Exception:
        return False

def start_server_daemon():
    if is_server_running():
        return
    pyw = sys.executable.replace("python.exe", "pythonw.exe")
    script = PROJECT_ROOT / "src" / "companion" / "dashboard" / "app.py"
    # Launch completely detached background server
    subprocess.Popen(
        [pyw, str(script)],
        cwd=str(PROJECT_ROOT),
        creationflags=subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP
    )
    # Wait for server to become responsive
    for _ in range(30):
        time.sleep(0.15)
        if is_server_running():
            break

def open_window():
    edge_paths = [
        r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
        r"C:\Program Files\Microsoft\Edge\Application\msedge.exe"
    ]
    edge = "msedge"
    for ep in edge_paths:
        if os.path.exists(ep):
            edge = ep
            break

    try:
        subprocess.Popen([
            edge,
            f"--app={URL}",
            "--window-size=1280,860",
            "--window-name=Democracy4Parliament"
        ])
    except Exception as e:
        print(f"[WARN] Edge app mode error: {e}. Opening browser.")
        webbrowser.open(URL)

if __name__ == "__main__":
    start_server_daemon()
    open_window()
