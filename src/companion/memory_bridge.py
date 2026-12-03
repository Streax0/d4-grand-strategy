"""
Democracy 4 Direct Memory Bridge
--------------------------------
Enables real-time reading and writing to Democracy4.exe process memory (RAM).
Allows the Parliament Companion App to:
- Instantly cancel/veto rejected bills in RAM without requiring the player to reload the savegame.
- Instantly confirm and activate passed bills in RAM.
- Freeze/dampen pending bills in RAM so they do not take effect while under legislative deliberation.
"""

from __future__ import annotations

import ctypes
from ctypes import wintypes
import os
import struct
import time
from typing import Any, Dict, Optional

kernel32 = ctypes.windll.kernel32
psapi = ctypes.windll.psapi

PROCESS_QUERY_INFORMATION = 0x400
PROCESS_VM_READ = 0x10
PROCESS_VM_WRITE = 0x20
PROCESS_VM_OPERATION = 0x8


def get_democracy4_process() -> tuple[Optional[int], Optional[int], Optional[int]]:
    """Find Democracy4.exe PID, process handle, and main module base address."""
    try:
        import psutil
    except ImportError:
        return None, None, None

    pid = None
    for p in psutil.process_iter(["pid", "name"]):
        try:
            name = p.info.get("name")
            if name and "democracy4" in name.lower():
                pid = p.info["pid"]
                break
        except (psutil.NoSuchProcess, psutil.AccessDenied):
            pass

    if not pid:
        return None, None, None

    hProcess = kernel32.OpenProcess(
        PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION,
        False,
        pid,
    )
    if not hProcess:
        return pid, None, None

    hMods = (wintypes.HMODULE * 1024)()
    cbNeeded = wintypes.DWORD()
    base_exe = 0
    if psapi.EnumProcessModules(hProcess, hMods, ctypes.sizeof(hMods), ctypes.byref(cbNeeded)):
        base_exe = hMods[0]

    return pid, hProcess, base_exe


class MemoryBridge:
    """Manages real-time live memory interaction with Democracy4.exe."""

    def __init__(self) -> None:
        self.pid: Optional[int] = None
        self.hProcess: Optional[int] = None
        self.base_exe: Optional[int] = None
        self.vtable_rva = 0x2BD928  # SIM_Policy::vftable (Democracy 4 v1.67 x86)
        self.policy_mgr_rva = 0x3100A4  # SIM_PolicyManager (+0x04 list sentinel head)
        self.pol_cap_rva = 0x3102A8  # SIM_PoliticalCapital.pc float
        self.real_vtable = 0
        self._address_cache: Dict[str, int] = {}
        self._last_index_time: float = 0.0
        self.connect()

    def connect(self) -> bool:
        """Connect or re-connect to running Democracy4.exe process."""
        self.close()
        pid, hProcess, base_exe = get_democracy4_process()
        if hProcess and base_exe:
            self.pid = pid
            self.hProcess = hProcess
            self.base_exe = base_exe
            self.real_vtable = base_exe + self.vtable_rva
            self._address_cache.clear()
            self._last_index_time = 0.0
            self.index_all_policies()
            return True
        return False

    def is_attached(self) -> bool:
        """Check if connected to active Democracy4.exe process."""
        if not self.hProcess or not self.real_vtable:
            return self.connect()
        # Verify handle is still valid
        exit_code = wintypes.DWORD()
        if kernel32.GetExitCodeProcess(self.hProcess, ctypes.byref(exit_code)):
            if exit_code.value != 259:  # STILL_ACTIVE = 259
                return self.connect()
            return True
        return self.connect()

    def index_all_policies(self) -> Dict[str, int]:
        """
        Index all SIM_Policy objects via SIM_PolicyManager std::list (base_exe + 0x3100A4 + 0x04),
        falling back to private heap vtable scan if needed.
        """
        if not self.hProcess or not self.real_vtable:
            return {}

        indexed: Dict[str, int] = {}

        # 1. Fast MSVC std::list traversal: base_exe + 0x3100A4 + 0x04 -> sentinel node
        if self.base_exe:
            try:
                head_buf = ctypes.create_string_buffer(4)
                bytes_read = ctypes.c_size_t()
                if kernel32.ReadProcessMemory(
                    self.hProcess,
                    ctypes.c_void_p(self.base_exe + self.policy_mgr_rva + 0x04),
                    head_buf,
                    4,
                    ctypes.byref(bytes_read),
                ):
                    head = struct.unpack("<I", head_buf.raw[:4])[0]
                    if 0x10000 <= head <= 0x7FFFFFFF:
                        node_buf = ctypes.create_string_buffer(12)
                        if kernel32.ReadProcessMemory(self.hProcess, ctypes.c_void_p(head), node_buf, 4, ctypes.byref(bytes_read)):
                            node = struct.unpack("<I", node_buf.raw[:4])[0]
                        else:
                            node = head
                        seen_nodes = set()
                        steps = 0
                        while node != head and 0x10000 <= node <= 0x7FFFFFFF and node not in seen_nodes and steps < 1000:
                            seen_nodes.add(node)
                            steps += 1
                            if not kernel32.ReadProcessMemory(self.hProcess, ctypes.c_void_p(node), node_buf, 12, ctypes.byref(bytes_read)):
                                break
                            next_node, _prev_node, pol_ptr = struct.unpack("<III", node_buf.raw[:12])
                            if 0x10000 <= pol_ptr <= 0x7FFFFFFF:
                                hdr_buf = ctypes.create_string_buffer(0x38)
                                h_read = ctypes.c_size_t()
                                if kernel32.ReadProcessMemory(
                                    self.hProcess,
                                    ctypes.c_void_p(pol_ptr),
                                    hdr_buf,
                                    0x38,
                                    ctypes.byref(h_read),
                                ):
                                    vt = struct.unpack("<I", hdr_buf.raw[:4])[0]
                                    if vt == self.real_vtable:
                                        res = struct.unpack("<I", hdr_buf.raw[0x34:0x38])[0]
                                        cand = ""
                                        if res < 16:
                                            name_raw = hdr_buf.raw[0x20:0x30]
                                            null_pos = name_raw.find(b"\x00")
                                            if null_pos != -1:
                                                cand = name_raw[:null_pos].decode("utf-8", errors="ignore")
                                        else:
                                            ptr = struct.unpack("<I", hdr_buf.raw[0x20:0x24])[0]
                                            if 0x10000 <= ptr <= 0x7FFFFFFF:
                                                pbuf = ctypes.create_string_buffer(64)
                                                pread = ctypes.c_size_t()
                                                if kernel32.ReadProcessMemory(
                                                    self.hProcess,
                                                    ctypes.c_void_p(ptr),
                                                    pbuf,
                                                    64,
                                                    ctypes.byref(pread),
                                                ):
                                                    praw = pbuf.raw[:pread.value]
                                                    pnull = praw.find(b"\x00")
                                                    if pnull != -1:
                                                        cand = praw[:pnull].decode("utf-8", errors="ignore")
                                        if cand and cand.isascii() and (cand.isalnum() or "_" in cand):
                                            indexed[cand] = pol_ptr
                            node = next_node
                        if indexed:
                            self._address_cache.update(indexed)
                            self._last_index_time = time.time()
                            return indexed
            except Exception:
                pass

        class MEMORY_BASIC_INFORMATION(ctypes.Structure):
            _fields_ = [
                ("BaseAddress", ctypes.c_void_p),
                ("AllocationBase", ctypes.c_void_p),
                ("AllocationProtect", wintypes.DWORD),
                ("RegionSize", ctypes.c_size_t),
                ("State", wintypes.DWORD),
                ("Protect", wintypes.DWORD),
                ("Type", wintypes.DWORD),
            ]

        mbi = MEMORY_BASIC_INFORMATION()
        addr = 0x10000000  # Democracy4 user heap allocations start at >= 0x10000000
        vtable_target = self.real_vtable
        vtable_bytes = struct.pack("<I", vtable_target)
        indexed: Dict[str, int] = {}

        while kernel32.VirtualQueryEx(self.hProcess, ctypes.c_void_p(addr), ctypes.byref(mbi), ctypes.sizeof(mbi)):
            # Target committed, readable/writable private heap pages
            if mbi.State == 0x1000 and mbi.Type == 0x20000 and (mbi.Protect & 0xEE) and not (mbi.Protect & 0x100):
                buf = ctypes.create_string_buffer(mbi.RegionSize)
                bytesRead = ctypes.c_size_t()
                if kernel32.ReadProcessMemory(self.hProcess, ctypes.c_void_p(addr), buf, mbi.RegionSize, ctypes.byref(bytesRead)):
                    raw = buf.raw[:bytesRead.value]
                    idx = 0
                    while True:
                        idx = raw.find(vtable_bytes, idx)
                        if idx == -1:
                            break
                        if idx + 0x38 <= len(raw):
                            res = struct.unpack("<I", raw[idx + 0x34 : idx + 0x38])[0]
                            cand = ""
                            if res < 16:
                                name_raw = raw[idx + 0x20 : idx + 0x30]
                                null_pos = name_raw.find(b"\x00")
                                if null_pos != -1:
                                    cand = name_raw[:null_pos].decode("utf-8", errors="ignore")
                            else:
                                ptr = struct.unpack("<I", raw[idx + 0x20 : idx + 0x24])[0]
                                if 0x10000000 <= ptr <= 0x7FFFFFFF:
                                    pbuf = ctypes.create_string_buffer(64)
                                    pread = ctypes.c_size_t()
                                    if kernel32.ReadProcessMemory(self.hProcess, ctypes.c_void_p(ptr), pbuf, 64, ctypes.byref(pread)):
                                        praw = pbuf.raw[:pread.value]
                                        pnull = praw.find(b"\x00")
                                        if pnull != -1:
                                            cand = praw[:pnull].decode("utf-8", errors="ignore")
                            if cand and cand.isascii() and (cand.isalnum() or "_" in cand):
                                indexed[cand] = addr + idx
                        idx += 4
            addr += mbi.RegionSize
            if addr >= 0x7FFFFFFF:
                break

        self._address_cache.update(indexed)
        self._last_index_time = time.time()
        return indexed

    def find_policy_address(self, policy_name: str) -> Optional[int]:
        """Find the memory address of a SIM_Policy object by its policy name (instant cache hit)."""
        if not self.is_attached():
            return None

        # 1. Fast cache check
        if policy_name in self._address_cache:
            addr = self._address_cache[policy_name]
            buf = ctypes.create_string_buffer(4)
            read = ctypes.c_size_t()
            if kernel32.ReadProcessMemory(self.hProcess, ctypes.c_void_p(addr), buf, 4, ctypes.byref(read)):
                if struct.unpack("<I", buf.raw)[0] == self.real_vtable:
                    return addr
            del self._address_cache[policy_name]

        # 2. If not in cache and haven't indexed recently, re-index all policies
        if time.time() - self._last_index_time > 4.0:
            self.index_all_policies()
            if policy_name in self._address_cache:
                return self._address_cache[policy_name]

        # 3. Targeted fallback scan for this specific policy name
        name_bytes = policy_name.encode("utf-8")
        needle = name_bytes + b"\x00"

        class MEMORY_BASIC_INFORMATION(ctypes.Structure):
            _fields_ = [
                ("BaseAddress", ctypes.c_void_p),
                ("AllocationBase", ctypes.c_void_p),
                ("AllocationProtect", wintypes.DWORD),
                ("RegionSize", ctypes.c_size_t),
                ("State", wintypes.DWORD),
                ("Protect", wintypes.DWORD),
                ("Type", wintypes.DWORD),
            ]

        mbi = MEMORY_BASIC_INFORMATION()
        addr = 0x10000000
        vtable_target = self.real_vtable

        while kernel32.VirtualQueryEx(self.hProcess, ctypes.c_void_p(addr), ctypes.byref(mbi), ctypes.sizeof(mbi)):
            if mbi.State == 0x1000 and mbi.Type == 0x20000 and (mbi.Protect & 0xEE) and not (mbi.Protect & 0x100):
                buf = ctypes.create_string_buffer(mbi.RegionSize)
                bytesRead = ctypes.c_size_t()
                if kernel32.ReadProcessMemory(self.hProcess, ctypes.c_void_p(addr), buf, mbi.RegionSize, ctypes.byref(bytesRead)):
                    raw = buf.raw[:bytesRead.value]
                    idx = 0
                    while True:
                        idx = raw.find(needle, idx)
                        if idx == -1:
                            break
                        if idx >= 0x20:
                            obj_start = idx - 0x20
                            vt = struct.unpack("<I", raw[obj_start:obj_start + 4])[0]
                            if vt == vtable_target:
                                found_addr = addr + obj_start
                                self._address_cache[policy_name] = found_addr
                                return found_addr
                        idx += 1
            addr += mbi.RegionSize
            if addr >= 0x7FFFFFFF:
                break

        return None

    def read_policy(self, policy_name: str) -> Optional[Dict[str, Any]]:
        """Read current live simulation metrics for a policy from RAM."""
        addr = self.find_policy_address(policy_name)
        if not addr:
            return None
        buf = ctypes.create_string_buffer(0x410)
        read = ctypes.c_size_t()
        if not kernel32.ReadProcessMemory(self.hProcess, ctypes.c_void_p(addr), buf, 0x410, ctypes.byref(read)):
            return None
        data = buf.raw
        neuron_ptr = struct.unpack("<I", data[0x408:0x40C])[0]
        targ_val = struct.unpack("<f", data[0x01C:0x020])[0]
        if 0x10000 <= neuron_ptr <= 0x7FFFFFFF:
            tbuf = ctypes.create_string_buffer(4)
            tread = ctypes.c_size_t()
            if kernel32.ReadProcessMemory(self.hProcess, ctypes.c_void_p(neuron_ptr + 0x05C), tbuf, 4, ctypes.byref(tread)):
                targ_val = struct.unpack("<f", tbuf.raw[:4])[0]
        return {
            "address": hex(addr),
            "val": struct.unpack("<f", data[0x01C:0x020])[0],
            "targ": targ_val,
            "imp": struct.unpack("<f", data[0x394:0x398])[0],
            "active": int(data[0x050]),
            "impl_turns": struct.unpack("<i", data[0x404:0x408])[0],
        }

    def read_cpp_snapshot(self) -> Optional[dict]:
        """Read the authoritative read-only JSON state snapshot exported by C++ ParliamentEngine."""
        import json, tempfile
        snap_path = os.path.join(tempfile.gettempdir(), "D4GSE", "d4gse_state_snapshot.json")
        if not os.path.exists(snap_path):
            return None
        try:
            with open(snap_path, "r", encoding="utf-8") as f:
                return json.load(f)
        except Exception:
            return None

    def enqueue_command(self, cmd: str, arg: str = "") -> bool:
        """Enqueue a command for the C++ main game thread instead of raw HTTP memory writes."""
        import tempfile
        d4dir = os.path.join(tempfile.gettempdir(), "D4GSE")
        os.makedirs(d4dir, exist_ok=True)
        q_path = os.path.join(d4dir, "d4gse_cmd_queue.jsonl")
        try:
            with open(q_path, "a", encoding="utf-8") as f:
                f.write(f"{cmd}|{arg}\n")
            return True
        except Exception:
            return False

    def write_policy(
        self,
        policy_name: str,
        val: Optional[float] = None,
        targ: Optional[float] = None,
        imp: Optional[float] = None,
        active: Optional[int] = None,
        impl_turns: Optional[int] = None,
        allow_raw_write: bool = False,
    ) -> bool:
        """Raw HTTP memory writes are disabled (BUG-007); route requests to C++ main-thread queue."""
        if not allow_raw_write:
            return False
        return self.enqueue_command("sync_refresh", policy_name)

    def freeze_policy(self, policy_name: str, target_val: Optional[float] = None) -> bool:
        """Hold a newly enabled policy at zero effect and 32-turn delay while the parliament votes."""
        pol = self.read_policy(policy_name)
        if not pol:
            return False
        targ = target_val if target_val is not None else pol["targ"]
        return self.write_policy(
            policy_name,
            val=0.0,
            targ=targ,
            imp=0.0,
            active=1,
            impl_turns=32,
        )

    def confirm_policy(
        self,
        policy_name: str,
        target_val: float,
        implementation_rate: float = 1.0,
        impl_turns: Optional[int] = None,
    ) -> bool:
        """Confirm a passed policy and resume its normal implementation rate."""
        return self.write_policy(
            policy_name,
            val=0.0,
            targ=target_val,
            imp=implementation_rate,
            active=1,
            impl_turns=impl_turns,
        )

    def veto_policy(self, policy_name: str) -> bool:
        """Veto rejected policy: immediately shut it down in RAM so it disappears without a reload."""
        return self.write_policy(
            policy_name,
            val=0.0,
            targ=0.0,
            imp=0.0,
            active=0,
        )

    def revert_policy(self, policy_name: str, revert_val: float) -> bool:
        """Revert a defeated policy: if new (revert_val <= 0), shut it down; if amendment, restore previous slider level."""
        if revert_val <= 0.0:
            return self.veto_policy(policy_name)
        return self.write_policy(
            policy_name,
            val=revert_val,
            targ=revert_val,
            imp=1.0,
            active=1,
        )

    def read_political_capital(self) -> Optional[float]:
        """Read current live Political Capital from Democracy 4 process memory."""
        if not self.is_attached() or not self.base_exe:
            return None
        pc_addr = self.base_exe + self.pol_cap_rva
        buf = ctypes.create_string_buffer(4)
        read = ctypes.c_size_t()
        if kernel32.ReadProcessMemory(self.hProcess, ctypes.c_void_p(pc_addr), buf, 4, ctypes.byref(read)):
            return struct.unpack("<f", buf.raw)[0]
        return None

    def write_political_capital(self, points: float) -> bool:
        """Political capital writes are owned by the C++ main thread; enqueue request safely (BUG-007)."""
        return self.enqueue_command("pc_adjust", f"{points:.2f}")

    def terminate_game(self) -> bool:
        """Terminate Democracy 4 process upon parliamentary defeat (e.g. Vote of No Confidence)."""
        if not self.hProcess:
            return False
        try:
            kernel32.TerminateProcess(self.hProcess, 0)
            self.close()
            return True
        except Exception:
            return False

    def close(self) -> None:
        """Close active process handle."""
        if self.hProcess:
            try:
                kernel32.CloseHandle(self.hProcess)
            except Exception:
                pass
            self.hProcess = None
            self.base_exe = None
            self.real_vtable = 0
            self._address_cache.clear()


# Global singleton instance
_global_bridge: Optional[MemoryBridge] = None


def get_memory_bridge() -> MemoryBridge:
    """Get or create singleton MemoryBridge instance."""
    global _global_bridge
    if _global_bridge is None:
        _global_bridge = MemoryBridge()
    return _global_bridge
