import ctypes
import glob
import os
import struct
import xml.etree.ElementTree as ET
from collections import Counter, defaultdict
from ctypes import wintypes
from dataclasses import dataclass, field
from pathlib import Path

PROVIDER = "f78a07b0-796a-5da4-5c20-61aa526e77af"
PROCESS_TRACE_MODE_EVENT_RECORD = 0x10000000
INVALID_HANDLE = 0xFFFFFFFFFFFFFFFF


class GUID(ctypes.Structure):
    _fields_ = [("Data1", wintypes.DWORD), ("Data2", wintypes.WORD), ("Data3", wintypes.WORD), ("Data4", ctypes.c_ubyte * 8)]

    def __str__(self) -> str:
        d4 = bytes(self.Data4)
        return f"{self.Data1:08x}-{self.Data2:04x}-{self.Data3:04x}-{d4[:2].hex()}-{d4[2:].hex()}"


class EVENT_DESCRIPTOR(ctypes.Structure):
    _fields_ = [("Id", ctypes.c_ushort), ("Version", ctypes.c_ubyte), ("Channel", ctypes.c_ubyte),
                ("Level", ctypes.c_ubyte), ("Opcode", ctypes.c_ubyte), ("Task", ctypes.c_ushort),
                ("Keyword", ctypes.c_ulonglong)]


class EVENT_HEADER(ctypes.Structure):
    _fields_ = [("Size", ctypes.c_ushort), ("HeaderType", ctypes.c_ushort), ("Flags", ctypes.c_ushort),
                ("EventProperty", ctypes.c_ushort), ("ThreadId", ctypes.c_ulong), ("ProcessId", ctypes.c_ulong),
                ("TimeStamp", ctypes.c_longlong), ("ProviderId", GUID), ("EventDescriptor", EVENT_DESCRIPTOR),
                ("ProcessorTime", ctypes.c_ulonglong), ("ActivityId", GUID)]


class ETW_BUFFER_CONTEXT(ctypes.Structure):
    _fields_ = [("ProcessorNumber", ctypes.c_ubyte), ("Alignment", ctypes.c_ubyte), ("LoggerId", ctypes.c_ushort)]


class EVENT_RECORD(ctypes.Structure):
    _fields_ = [("EventHeader", EVENT_HEADER), ("BufferContext", ETW_BUFFER_CONTEXT),
                ("ExtendedDataCount", ctypes.c_ushort), ("UserDataLength", ctypes.c_ushort),
                ("ExtendedData", ctypes.c_void_p), ("UserData", ctypes.c_void_p), ("UserContext", ctypes.c_void_p)]


class EVENT_TRACE_HEADER(ctypes.Structure):
    _fields_ = [("Size", ctypes.c_ushort), ("FieldTypeFlags", ctypes.c_ushort), ("Version", ctypes.c_ulong),
                ("ThreadId", ctypes.c_ulong), ("ProcessId", ctypes.c_ulong), ("TimeStamp", ctypes.c_longlong),
                ("Guid", GUID), ("ProcessorTime", ctypes.c_ulonglong)]


class EVENT_TRACE(ctypes.Structure):
    _fields_ = [("Header", EVENT_TRACE_HEADER), ("InstanceId", ctypes.c_ulong), ("ParentInstanceId", ctypes.c_ulong),
                ("ParentGuid", GUID), ("MofData", ctypes.c_void_p), ("MofLength", ctypes.c_ulong),
                ("ClientContext", ctypes.c_ulong)]


class SYSTEMTIME(ctypes.Structure):
    _fields_ = [(n, ctypes.c_ushort) for n in ("wYear", "wMonth", "wDayOfWeek", "wDay", "wHour", "wMinute", "wSecond", "wMilliseconds")]


class TIME_ZONE_INFORMATION(ctypes.Structure):
    _fields_ = [("Bias", ctypes.c_long), ("StandardName", ctypes.c_wchar * 32), ("StandardDate", SYSTEMTIME),
                ("StandardBias", ctypes.c_long), ("DaylightName", ctypes.c_wchar * 32), ("DaylightDate", SYSTEMTIME),
                ("DaylightBias", ctypes.c_long)]


class TRACE_LOGFILE_HEADER(ctypes.Structure):
    _fields_ = [("BufferSize", ctypes.c_ulong), ("Version", ctypes.c_ulong), ("ProviderVersion", ctypes.c_ulong),
                ("NumberOfProcessors", ctypes.c_ulong), ("EndTime", ctypes.c_longlong),
                ("TimerResolution", ctypes.c_ulong), ("MaximumFileSize", ctypes.c_ulong),
                ("LogFileMode", ctypes.c_ulong), ("BuffersWritten", ctypes.c_ulong), ("LogInstanceGuid", GUID),
                ("LoggerName", ctypes.c_void_p), ("LogFileName", ctypes.c_void_p), ("TimeZone", TIME_ZONE_INFORMATION),
                ("BootTime", ctypes.c_longlong), ("PerfFreq", ctypes.c_longlong), ("StartTime", ctypes.c_longlong),
                ("ReservedFlags", ctypes.c_ulong), ("BuffersLost", ctypes.c_ulong)]


EVENT_RECORD_CALLBACK = ctypes.WINFUNCTYPE(None, ctypes.POINTER(EVENT_RECORD))
BUFFER_CALLBACK = ctypes.WINFUNCTYPE(ctypes.c_ulong, ctypes.c_void_p)


class EVENT_TRACE_LOGFILEW(ctypes.Structure):
    _fields_ = [("LogFileName", ctypes.c_wchar_p), ("LoggerName", ctypes.c_wchar_p), ("CurrentTime", ctypes.c_longlong),
                ("BuffersRead", ctypes.c_ulong), ("ProcessTraceMode", ctypes.c_ulong), ("CurrentEvent", EVENT_TRACE),
                ("LogfileHeader", TRACE_LOGFILE_HEADER), ("BufferCallback", BUFFER_CALLBACK),
                ("BufferSize", ctypes.c_ulong), ("Filled", ctypes.c_ulong), ("EventsLost", ctypes.c_ulong),
                ("EventRecordCallback", EVENT_RECORD_CALLBACK), ("IsKernelTrace", ctypes.c_ulong),
                ("Context", ctypes.c_void_p)]


@dataclass
class RawEvent:
    id: int
    version: int
    opcode: int
    timestamp: int
    pid: int
    tid: int
    payload: bytes


def read_events(etl: Path, provider: str = PROVIDER) -> tuple[list[RawEvent], Counter, int]:
    advapi = ctypes.WinDLL("advapi32")
    advapi.OpenTraceW.restype = ctypes.c_ulonglong
    advapi.OpenTraceW.argtypes = [ctypes.POINTER(EVENT_TRACE_LOGFILEW)]
    advapi.ProcessTrace.restype = ctypes.c_ulong
    advapi.ProcessTrace.argtypes = [ctypes.POINTER(ctypes.c_ulonglong), ctypes.c_ulong, ctypes.c_void_p, ctypes.c_void_p]
    advapi.CloseTrace.restype = ctypes.c_ulong
    advapi.CloseTrace.argtypes = [ctypes.c_ulonglong]

    events: list[RawEvent] = []
    providers: Counter = Counter()

    def on_event(rec_ptr):
        rec = rec_ptr.contents
        h = rec.EventHeader
        pid = str(h.ProviderId)
        providers[pid] += 1
        if pid != provider:
            return
        d = h.EventDescriptor
        data = ctypes.string_at(rec.UserData, rec.UserDataLength) if rec.UserDataLength else b""
        events.append(RawEvent(d.Id, d.Version, d.Opcode, h.TimeStamp, h.ProcessId, h.ThreadId, data))

    cb = EVENT_RECORD_CALLBACK(on_event)
    logfile = EVENT_TRACE_LOGFILEW()
    logfile.LogFileName = str(Path(etl).resolve())
    logfile.ProcessTraceMode = PROCESS_TRACE_MODE_EVENT_RECORD
    logfile.EventRecordCallback = cb
    handle = advapi.OpenTraceW(ctypes.byref(logfile))
    if handle == INVALID_HANDLE:
        raise OSError(ctypes.get_last_error() or ctypes.GetLastError(), f"OpenTraceW failed for {etl}")
    try:
        h = ctypes.c_ulonglong(handle)
        status = advapi.ProcessTrace(ctypes.byref(h), 1, None, None)
        if status not in (0, 1223):
            raise OSError(status, f"ProcessTrace failed for {etl}")
    finally:
        advapi.CloseTrace(handle)
    return events, providers, logfile.LogfileHeader.PerfFreq


def find_manifest() -> Path | None:
    roots = [os.environ.get("ProgramFiles", r"C:\Program Files"), os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")]
    hits = []
    for root in roots:
        hits += glob.glob(os.path.join(root, "Microsoft Visual Studio", "*", "*", "Common7", "IDE", "CommonExtensions",
                                       "Platform", "CppBuildInsights", "CppBuildInsightsEtw.xml"))
    return Path(sorted(hits)[-1]) if hits else None


def load_manifest(path: Path) -> dict[tuple[int, int], tuple[str, list[tuple[str, str]]]]:
    text = path.read_text(encoding="utf-8", errors="replace")
    root = ET.fromstring(text)
    ns = {"e": "http://schemas.microsoft.com/win/2004/08/events"}
    templates: dict[str, list[tuple[str, str]]] = {}
    for t in root.iter("{%s}template" % ns["e"]):
        templates[t.get("tid")] = [(d.get("name"), d.get("inType")) for d in t.findall("e:data", ns)]
    out = {}
    for ev in root.iter("{%s}event" % ns["e"]):
        tid = ev.get("template")
        if tid in templates:
            out[(int(ev.get("value")), int(ev.get("version") or 0))] = (ev.get("symbol"), templates[tid])
    return out


def decode(payload: bytes, fields: list[tuple[str, str]]) -> dict:
    out = {}
    pos = 0
    n = len(payload)
    for name, kind in fields:
        if pos > n:
            break
        if kind == "win:AnsiString":
            end = payload.find(b"\0", pos)
            end = n if end < 0 else end
            out[name] = payload[pos:end].decode("utf-8", errors="replace")
            pos = end + 1
        elif kind == "win:UnicodeString":
            end = pos
            while end + 1 < n and payload[end:end + 2] != b"\0\0":
                end += 2
            out[name] = payload[pos:end].decode("utf-16-le", errors="replace")
            pos = end + 2
        else:
            fmt = {"win:UInt8": "<B", "win:UInt16": "<H", "win:UInt32": "<I", "win:Int32": "<i",
                   "win:UInt64": "<Q", "win:Int64": "<q", "win:Boolean": "<i", "win:Pointer": "<Q"}.get(kind)
            if fmt is None:
                raise ValueError(f"unsupported inType {kind}")
            size = struct.calcsize(fmt)
            if pos + size > n:
                break
            out[name] = struct.unpack_from(fmt, payload, pos)[0]
            pos += size
    return out


def norm(path: str) -> str:
    return os.path.normcase(os.path.normpath(path)) if path else ""


@dataclass
class Trace:
    path: Path
    kinds: Counter = field(default_factory=Counter)
    tus: dict[str, dict] = field(default_factory=dict)
    files: dict[str, dict] = field(default_factory=dict)
    file_tu: dict[str, dict[str, list[int]]] = field(default_factory=dict)
    display: dict[str, str] = field(default_factory=dict)
    wall_ms: int = 0
    timelines: int = 0
    invocations: int = 0
    link_ms: int = 0
    codegen_threads: int = 0
    compiler: str = ""


def decode_events(etl: Path, manifest: Path | None = None) -> list[tuple[str, dict]]:
    manifest = manifest or find_manifest()
    if manifest is None:
        raise FileNotFoundError("CppBuildInsightsEtw.xml not found; pass --manifest")
    schema = load_manifest(manifest)
    raw, _, _ = read_events(etl)
    decoded = []
    for ev in raw:
        entry = schema.get((ev.id, ev.version))
        if entry is None:
            decoded.append((f"unknown:{ev.id}.{ev.version}", {"_ts": ev.timestamp}))
            continue
        d = decode(ev.payload, entry[1])
        d["_ts"] = ev.timestamp
        decoded.append((entry[0].rsplit("_V", 1)[0], d))
    return decoded


def load_trace(etl: Path, manifest: Path | None = None) -> Trace:
    tr = Trace(Path(etl))
    start = None
    end = 0
    timelines = set()
    invocations = set()
    for kind, d in decode_events(etl, manifest):
        tr.kinds[kind] += 1
        if kind == "CppBuildInsightsBuildExplorerActivity":
            ts = d["_ts"]
            dur = d.get("InclusiveMillisecondDuration", 0)
            start = ts if start is None else min(start, ts)
            end = max(end, ts + dur * 10_000)
            timelines.add(d.get("TimelineId"))
            invocations.add((d.get("Tool"), d.get("InvocationId")))
            act = d.get("ActivityName")
            if act == "Linker":
                tr.link_ms += dur
            elif act == "CodeGenerationThread":
                tr.codegen_threads += 1
            elif act in ("FrontEndPass", "BackEndPass") and d.get("Tool") == "CL":
                key = norm(d.get("Component", ""))
                tr.display.setdefault(key, d.get("Component", ""))
                tu = tr.tus.setdefault(key, {"fe": 0, "be": 0, "wall": 0, "inv": d.get("InvocationId")})
                tu["fe" if act == "FrontEndPass" else "be"] += dur
                tu["wall"] += d.get("WallClockMillisecondTimeResponsibility", 0)
        elif kind == "CppBuildInsightsBuildExplorerAnsiStringProperty" and d.get("Name") == "Version":
            tr.compiler = d.get("Value", "")
        elif kind == "CppBuildInsightsFileActivity":
            tu_key = norm(d.get("Component", ""))
            f_key = norm(d.get("IncludedPath", ""))
            tr.display.setdefault(f_key, d.get("IncludedPath", ""))
            incl = d.get("InclusiveMillisecondDuration", 0)
            excl = d.get("ExclusiveMillisecondDuration", 0)
            if f_key == tu_key:
                tu = tr.tus.setdefault(tu_key, {"fe": 0, "be": 0, "wall": 0, "inv": d.get("InvocationId")})
                tu["parse"] = tu.get("parse", 0) + incl
                continue
            f = tr.files.setdefault(f_key, {"incl": 0, "excl": 0, "tus": set(), "n": 0})
            f["incl"] += incl
            f["excl"] += excl
            f["n"] += 1
            f["tus"].add(tu_key)
            per = tr.file_tu.setdefault(tu_key, {})
            cur = per.setdefault(f_key, [0, 0])
            cur[0] += incl
            cur[1] += excl
    tr.wall_ms = (end - start) // 10_000 if start is not None else 0
    tr.timelines = len(timelines)
    tr.invocations = len(invocations)
    return tr
