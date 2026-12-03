"""
src/companion/parliament_appbar.py
Lightweight, elegant floating app-bar button for Democracy 4: Grand Strategy Expansion.
Provides a persistent on-screen button [🏛️ PARLAMENT | GŁOSOWANIA] that directly
opens the Parliament Hemicycle and Legislative Voting Chamber.
"""

import os
import sys
import subprocess
import time
import urllib.request
import webbrowser
from pathlib import Path

# Add project root to sys.path
PROJECT_ROOT = Path(__file__).resolve().parent.parent.parent
if str(PROJECT_ROOT) not in sys.path:
    sys.path.insert(0, str(PROJECT_ROOT))

from src.companion.launch_parliament_direct import start_server_daemon, open_window, is_server_running

def run_appbar():
    import tkinter as tk

    # Start background daemon if not already alive
    start_server_daemon()

    root = tk.Tk()
    root.title("D4GSE Parliament Bar")
    root.overrideredirect(True)
    root.wm_attributes("-topmost", True)
    root.configure(bg="#0f172a")

    screen_w = root.winfo_screenwidth()
    screen_h = root.winfo_screenheight()

    # Position at top-right corner of screen (x = screen_w - 280, y = 10)
    bar_w = 265
    bar_h = 42
    init_x = screen_w - bar_w - 20
    init_y = 10
    root.geometry(f"{bar_w}x{bar_h}+{init_x}+{init_y}")

    # Draggable logic
    drag_data = {"x": 0, "y": 0}

    def start_drag(event):
        drag_data["x"] = event.x
        drag_data["y"] = event.y

    def do_drag(event):
        dx = event.x - drag_data["x"]
        dy = event.y - drag_data["y"]
        x = root.winfo_x() + dx
        y = root.winfo_y() + dy
        root.geometry(f"+{x}+{y}")

    # Frame with golden border
    border_frame = tk.Frame(root, bg="#f59e0b", padx=1, pady=1)
    border_frame.pack(fill=tk.BOTH, expand=True)

    main_frame = tk.Frame(border_frame, bg="#1e293b")
    main_frame.pack(fill=tk.BOTH, expand=True)

    # Drag grip icon
    grip = tk.Label(main_frame, text="⋮⋮", font=("Arial", 11, "bold"), fg="#64748b", bg="#1e293b", cursor="fleur")
    grip.pack(side=tk.LEFT, padx=(6, 2))
    grip.bind("<Button-1>", start_drag)
    grip.bind("<B1-Motion>", do_drag)

    # Action on click
    def on_click():
        open_window()

    # Main Action Button: [🏛️ PARLAMENT | GŁOSOWANIA]
    btn = tk.Button(
        main_frame,
        text="🏛️ PARLAMENT | GŁOSOWANIA",
        font=("Segoe UI", 9, "bold"),
        fg="#f8fafc",
        bg="#0f172a",
        activebackground="#d97706",
        activeforeground="#000000",
        relief=tk.FLAT,
        padx=6,
        cursor="hand2",
        command=on_click
    )
    btn.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=4, pady=3)

    # Close button [✕]
    close_btn = tk.Button(
        main_frame,
        text="✕",
        font=("Arial", 9, "bold"),
        fg="#94a3b8",
        bg="#1e293b",
        activebackground="#ef4444",
        activeforeground="#ffffff",
        relief=tk.FLAT,
        padx=4,
        command=root.destroy
    )
    close_btn.pack(side=tk.RIGHT, padx=(0, 4))

    # Bind F9 globally to root
    root.bind_all("<F9>", lambda event: on_click())

    main_frame.bind("<Button-1>", start_drag)
    main_frame.bind("<B1-Motion>", do_drag)

    # Polling for live pending proposals from Democracy 4
    import json
    def poll_pending():
        try:
            req = urllib.request.Request("http://127.0.0.1:8080/api/state", headers={"User-Agent": "D4GSE-Bar"})
            with urllib.request.urlopen(req, timeout=1.0) as resp:
                data = json.loads(resp.read().decode("utf-8"))
                pending = data.get("pending_count", 0)
                if pending > 0:
                    btn.config(
                        text=f"🔴 GŁOSOWANIE SEJMOWE ({pending})",
                        bg="#991b1b",
                        fg="#ffffff",
                        activebackground="#dc2626"
                    )
                    border_frame.config(bg="#ef4444")
                else:
                    btn.config(
                        text="🏛️ PARLAMENT | GŁOSOWANIA",
                        bg="#0f172a",
                        fg="#f8fafc",
                        activebackground="#d97706"
                    )
                    border_frame.config(bg="#f59e0b")
        except Exception:
            pass
        root.after(2500, poll_pending)

    root.after(1000, poll_pending)
    root.mainloop()

if __name__ == "__main__":
    run_appbar()
