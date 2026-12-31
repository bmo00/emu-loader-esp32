#!/usr/bin/env python3
"""Tests on a real board, over USB (serial port, esptool) and over the network (web API).

Commands:
  ports                                       serial ports found
  chip     --port P                           chip, MAC and flash size (esptool)
  backup   --port P [--out F]                 the whole flash to a file (esptool read_flash)
  verify   --port P --image F                 the loader partition (0x220000) holds loader-<v>.bin
  monitor  --port P [--seconds N] [--reset] [--out F]
                                              serial output with times and a summary of what it saw;
                                              --reset restarts the board first (to watch a boot)
  serial   --port P [--timeout S] [--out F] <command> [arguments]
                                              a command over the serial port (docs/en/serial.md; the
                                              board needs serial_control=1): info, list, boot <id>
                                              [preset], key <name>, shot, log [bytes], settings, nvs,
                                              ls [folder], get <file>, restart. Prints the answer; get
                                              writes the file (--out, or its own name here). It ends
                                              with 1 if the board says error, 2 if it does not answer
  web      --host H [--write]                 the web API: reads everything; with --write it also
                                              creates, checks, renames and deletes a test folder on
                                              the card (/_board_test) and writes a setting back
                                              with its own value
  flash    --host H --path P [--entry E]      flashes an image from the WiFi mode and waits for the
                                              board to come back with it loaded
  log      --host H                           /loader.old.log and /loader.log
  memory   --host H [--save F] [--baseline F] the memory of the WiFi mode now (free internal RAM, its
                                              largest block and its lowest since the start; PSRAM;
                                              the two tightest stacks) as a Markdown table; --save
                                              keeps the numbers, --baseline compares with a file
                                              saved before. A board with PSRAM and one without (or
                                              the build of tools/build_nopsram.sh) give the two
                                              columns that no build on a PC can
  modes    --host H [--only M,M] [--no-extras] [--save F]   every video mode, one after another: starts the board in it,
                                              searches for new versions, downloads one of an emulator
                                              that is not on the card (compared with the one on GitHub,
                                              and deleted) and measures the memory, as a Markdown
                                              table. A release needs it from a
                                              board with PSRAM and one without. It changes video= and
                                              video_sync= in loader.ini, and puts the file back as it
                                              was at the end, also after Ctrl+C. Switch a 15 kHz
                                              television off first: the VGA modes are not for it. The
                                              board must have an emulator loaded. GitHub allows 60
                                              questions an hour from an address, and a mode asks up to 10 (20 with the extra emulators):
                                              it waits when few are left (this computer and the board share
                                              the address). --no-extras does it without the extra emulators
  edges    --host H [--quick] [--https] [--ftp-password P] [--floor KB] [--save F]
                                              only with the build of tools/build_edges.sh: leaves the
                                              board short of memory on purpose, level by level, and
                                              uses the page, the card, FTP and (--https) GitHub in each
                                              one. What does not fit may be refused; it fails if the
                                              board restarts, stops answering, gives other bytes or
                                              does not come back to normal. Writes and deletes
                                              /_board_test on the card. --floor also fails if the
                                              memory went under it with nothing taken on purpose

Every line the loader logs also goes out of the serial port at 115200 baud, with or without the log
file. pyserial and esptool come with ESP-IDF (. .tools/env.sh), or: pip install pyserial esptool
"""

import argparse
import base64
import contextlib
import ftplib
import http.client
import importlib.util
import json
import os
import re
import socket
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import zlib
from collections.abc import Callable
from pathlib import Path
from typing import TYPE_CHECKING, Any

if TYPE_CHECKING:
    import serial

SERIAL_BAUD = 115200
ESPTOOL_BAUD = "460800"
FLASH_SIZE = 0x400000
LOADER_PARTITION = 0x220000
SERIAL_MARK = "@emu"
TEST_FOLDER = "_board_test"
TEST_FILE_SIZE = 70000
# what the summary of the serial output counts, and which of them are worth reading first
PATTERNS = [
    ("panic", r"Guru Meditation|abort\(\)|panic|Backtrace:"),
    ("watchdog", r"wdt|watchdog"),
    ("brownout", r"[Bb]rownout"),
    ("reset", r"^rst:0x"),
    ("loader", r"^loader: "),
    ("boot", r"^loader: version "),
    ("fingerprint", r"^loader: fingerprint "),
    ("video sync", r"^loader: video sync"),
    ("joystick sync", r"^loader: joystick sync"),
    ("reset button", r"^loader: reset button"),
    ("bluetooth", r"^loader: Bluetooth|^loader: bluetooth"),
    ("error", r"(?i)\berror\b|failed|fail:"),
]
WORTH_READING = ("panic", "watchdog", "brownout", "error")


# ---- USB: esptool and the serial port ----


def esptool_command() -> list[str]:
    """Returns how to run esptool: as a module (pip install esptool), or the script inside ESP-IDF."""
    if importlib.util.find_spec("esptool"):
        return [sys.executable, "-m", "esptool"]
    script = Path(os.environ.get("IDF_PATH", ""), "components", "esptool_py", "esptool", "esptool.py")
    if script.exists():
        return [sys.executable, str(script)]
    sys.exit("esptool not found: pip install esptool, or . .tools/env.sh")


def esptool(port: str, *args: str, capture: bool = False) -> subprocess.CompletedProcess:
    """Runs esptool on the board at `port`; capture: keep its output instead of showing it."""
    command = [*esptool_command(), "--chip", "esp32", "--port", port, *args]
    print("$", " ".join(command))
    return subprocess.run(command, capture_output=capture, text=capture, check=False)


def cmd_ports(_: argparse.Namespace) -> None:
    """Lists the serial ports."""
    from serial.tools import list_ports  # noqa: PLC0415 (pyserial is only needed by the USB commands)

    for port in list_ports.comports():
        print(f"{port.device:16} {port.description}  {port.hwid}")


def cmd_chip(args: argparse.Namespace) -> None:
    """Prints the chip, its MAC and the flash."""
    for what in ("chip_id", "read_mac", "flash_id"):
        result = esptool(args.port, what, capture=True)
        for line in result.stdout.splitlines():
            if re.search(r"Chip is|MAC:|Detected flash size|Manufacturer|Device|Crystal|Features", line):
                print("  " + line.strip())
        if result.returncode:
            print(result.stdout[-800:], result.stderr[-800:])
            sys.exit(result.returncode)


def cmd_backup(args: argparse.Namespace) -> None:
    """Copies the whole flash to a file and checks its size."""
    out = args.out or time.strftime("backup-%Y%m%d-%H%M%S.bin")
    result = esptool(args.port, "--baud", ESPTOOL_BAUD, "read_flash", "0", hex(FLASH_SIZE), out)
    if result.returncode:
        sys.exit(result.returncode)
    size = Path(out).stat().st_size
    print(f"{out}: {size} bytes", "ok" if size == FLASH_SIZE else f"EXPECTED {FLASH_SIZE}")


def cmd_verify(args: argparse.Namespace) -> None:
    """Checks that the loader partition holds the image given."""
    result = esptool(args.port, "--baud", ESPTOOL_BAUD, "verify_flash", hex(LOADER_PARTITION), args.image)
    print("the loader partition holds", args.image if result.returncode == 0 else "SOMETHING ELSE")
    sys.exit(result.returncode)


def reset_board(port: "serial.Serial") -> None:
    """Restarts the board: EN low through RTS, as its auto-reset circuit does, with IO0 high (DTR)."""
    port.dtr = False
    port.rts = True
    time.sleep(0.15)
    port.rts = False


def cmd_monitor(args: argparse.Namespace) -> None:
    """Shows the serial output with times, then a summary of what it saw."""
    import serial  # noqa: PLC0415 (pyserial is only needed by the USB commands)

    port = serial.Serial(args.port, SERIAL_BAUD, timeout=0.2)
    if args.reset:
        reset_board(port)
    counts = dict.fromkeys((name for name, _ in PATTERNS), 0)
    worth = []
    start = time.time()
    pending = b""
    with contextlib.ExitStack() as stack:
        out = stack.enter_context(Path(args.out).open("a", encoding="utf-8")) if args.out else None
        with contextlib.suppress(KeyboardInterrupt):
            while args.seconds <= 0 or time.time() - start < args.seconds:
                pending += port.read(4096)
                while b"\n" in pending:
                    raw, pending = pending.split(b"\n", 1)
                    line = raw.decode("utf-8", "replace").rstrip("\r")
                    stamp = f"{time.time() - start:8.2f}"
                    print(stamp, line, flush=True)
                    if out:
                        out.write(f"{stamp} {line}\n")
                    for name, pattern in PATTERNS:
                        if re.search(pattern, line):
                            counts[name] += 1
                            if name in WORTH_READING:
                                worth.append(f"{stamp} {line}")
    print("\n--- summary:", ", ".join(f"{name} {count}" for name, count in counts.items() if count))
    for line in worth[-20:]:
        print("   ", line)


def serial_command(port: "serial.Serial", words: list[str], timeout: float) -> tuple[list[str], str]:
    """Sends a command of the loader and returns the lines of its answer and how it ended.

    The end is "ok", "error <code>", or "" if nothing came for `timeout` seconds. What the port brings
    in between that is not of the answer (the log) is left out. `port` reads with a short timeout of
    its own.
    """
    # an empty line first: whatever noise came before does not take the command with it
    port.write(f"\n{SERIAL_MARK} {' '.join(words)}\n".encode())
    lines: list[str] = []
    pending = b""
    end = time.time() + timeout
    while time.time() < end:
        part = port.read(4096)
        if part:
            end = time.time() + timeout  # a long file takes its time: what counts is the silence
        pending += part
        while b"\n" in pending:
            raw, pending = pending.split(b"\n", 1)
            line = raw.decode("utf-8", "replace").rstrip("\r")
            if line.startswith(SERIAL_MARK + ": "):
                lines.append(line[len(SERIAL_MARK) + 2 :])
            elif line == SERIAL_MARK + " ok" or line.startswith(SERIAL_MARK + " error "):
                return lines, line[len(SERIAL_MARK) + 1 :]
    return lines, ""


def serial_file(lines: list[str]) -> bytes:
    """Returns the file that the answer of `get` holds: its size, then lines of base64."""
    if not lines or not lines[0].startswith("size="):
        raise ValueError("no size")
    data = b"".join(base64.b64decode(line, validate=True) for line in lines[1:])
    if len(data) != int(lines[0][5:]):
        raise ValueError(f"{len(data)} bytes of {lines[0][5:]}")
    return data


def cmd_serial(args: argparse.Namespace) -> None:
    """Sends a command over the serial port and prints its answer."""
    import serial  # noqa: PLC0415 (pyserial is only needed by the USB commands)

    port = serial.Serial(baudrate=SERIAL_BAUD, timeout=0.1)
    port.port = args.port
    port.dtr = port.rts = False  # opening the port must not restart the board
    port.open()
    with port:
        port.reset_input_buffer()
        lines, end = serial_command(port, args.words, args.timeout)
    if args.words[0].lower() == "get" and end == "ok":
        out = Path(args.out or Path(args.words[-1]).name)
        try:
            out.write_bytes(serial_file(lines))
        except ValueError as problem:
            sys.exit(f"the file came damaged: {problem}")
        print(f"{out}: {out.stat().st_size} bytes")
    else:
        for line in lines:
            print(line)
    if end != "ok":
        print(end or "no answer: is serial_control=1 in loader.ini, and the menu on screen?", file=sys.stderr)
        sys.exit(1 if end else 2)


# ---- Network: the web API of the WiFi mode ----


class Api:
    """The web API of the board."""

    def __init__(self, host: str) -> None:
        self.base = host if host.startswith("http") else "http://" + host

    def call(self, method: str, path: str, body: bytes | None = None, timeout: float = 30) -> tuple[int, Any]:
        """Returns the HTTP status and the answer: decoded JSON, or the bytes received."""
        request = urllib.request.Request(self.base + path, data=body, method=method)
        if body is not None:
            request.add_header("Content-Type", "application/octet-stream")
        try:
            with urllib.request.urlopen(request, timeout=timeout) as response:
                data = response.read()
                is_json = "json" in response.headers.get("Content-Type", "")
                return response.status, json.loads(data) if is_json else data
        except urllib.error.HTTPError as e:
            data = e.read()
            try:
                return e.code, json.loads(data)
            except ValueError:
                return e.code, data


def query(**values: str | int | None) -> str:
    """Returns the query string of the values given (None values are left out)."""
    return urllib.parse.urlencode({key: value for key, value in values.items() if value is not None})


class Checks:
    """The results of the web checks, printed as they come."""

    def __init__(self) -> None:
        self.results: list[tuple[str, bool]] = []

    def check(self, name: str, ok: bool, detail: object = "") -> None:
        """Records and prints a result."""
        self.results.append((name, ok))
        print(f"{'ok  ' if ok else 'FAIL'} {name}{': ' + str(detail) if detail else ''}", flush=True)

    def finish(self) -> None:
        """Prints how many passed and exits with 1 if any failed."""
        failed = [name for name, ok in self.results if not ok]
        passed = len(self.results) - len(failed)
        print(
            f"\n{passed} of {len(self.results)} passed" + (": failed " + ", ".join(failed) if failed else "")
        )
        sys.exit(1 if failed else 0)


def network_name(network: dict | None) -> str:
    """Returns the network of the board as /api/info gives it: the one joined, or its own."""
    if not network:
        return "none"
    return "own network" if network.get("ap") else f"{network.get('ssid')} ({network.get('rssi')} dBm)"


def check_reading(api: Api, checks: Checks) -> dict:
    """Reads every part of the API; returns the settings of the board (empty if not read)."""
    status, info = api.call("GET", "/api/info")
    if isinstance(info, dict):
        detail = (
            f"version {info.get('version')}, board {info.get('board')}, psram {info.get('psram')}, "
            f"loaded {info.get('loaded') or 'none'}, network {network_name(info.get('network'))}"
        )
    else:
        info, detail = {}, status
    checks.check("info", status == 200 and "version" in info, detail)

    status, settings = api.call("GET", "/api/settings")
    settings = settings if isinstance(settings, dict) else {}
    checks.check(
        "settings", status == 200 and bool(settings), f"{len(settings)} keys" if settings else status
    )

    status, db = api.call("GET", "/api/db")
    count = len(db) if isinstance(db, list) else status
    checks.check(
        "fingerprint list", status == 200 and isinstance(db, list) and len(db) > 50, f"{count} entries"
    )

    emulators = [e.get("key") for e in info.get("emulators", [])] or ["espectrum", "cpcesp", "mspx"]
    for emulator in emulators:
        status, files = api.call("GET", "/api/list?" + query(emu=emulator), timeout=60)
        if status == 200 and isinstance(files, list | dict):
            items = files if isinstance(files, list) else files.get("files", [])
            recognised = sum(1 for f in items if isinstance(f, dict) and f.get("check") in (2, 3))
            checks.check(f"list {emulator}", True, f"{len(items)} files, {recognised} recognised")
        else:
            checks.check(f"list {emulator}", False, status)

    status, root = api.call("GET", "/api/sd?" + query(op="list", dir=""))
    checks.check("card root", status == 200, len(root) if isinstance(root, list) else root)
    status, _ = api.call("GET", "/api/shots")
    checks.check("screenshots", status == 200)
    status, log = api.call("GET", "/api/log", timeout=60)
    checks.check("log", status == 200, f"{len(log)} bytes" if isinstance(log, bytes) else "")
    status, answer = api.call("POST", "/api/sd?" + query(op="mkdir", path=".loader/_x"))
    checks.check("/.loader is read only", status != 200, answer)
    return settings


def upload(api: Api, path: str, data: bytes, crc: int) -> tuple[int, Any]:
    """Uploads a file to the card with the CRC32 the board checks (in hexadecimal, as the page sends it)."""
    return api.call(
        "POST",
        "/api/sd?" + query(op="upload", path=path, mtime=int(time.time()), crc=f"{crc:08x}"),
        data,
        timeout=120,
    )


def check_writing(api: Api, checks: Checks, settings: dict) -> None:
    """Creates, checks, renames and deletes a test folder on the card, and writes a setting back."""
    data = os.urandom(TEST_FILE_SIZE)
    crc = zlib.crc32(data)
    api.call("POST", "/api/sd?" + query(op="delete", path=TEST_FOLDER))  # left by a previous run
    status, answer = api.call("POST", "/api/sd?" + query(op="mkdir", path=TEST_FOLDER))
    checks.check("new folder", status == 200, answer if status != 200 else "")
    status, answer = upload(api, f"{TEST_FOLDER}/test.bin", data, crc)
    checks.check("upload with CRC32", status == 200, answer if status != 200 else "")
    status, answer = upload(api, f"{TEST_FOLDER}/bad.bin", data, crc ^ 1)
    checks.check("upload with a wrong CRC32 is refused", status != 200, answer)
    status, back = api.call("GET", "/api/sd?" + query(op="get", path=f"{TEST_FOLDER}/test.bin"), timeout=120)
    checks.check("download is the same", status == 200 and back == data)
    rename = query(op="rename", path=f"{TEST_FOLDER}/test.bin")  # the new path goes in the body
    status, answer = api.call("POST", "/api/sd?" + rename, f"{TEST_FOLDER}/renamed.bin".encode())
    checks.check("rename", status == 200, answer if status != 200 else "")
    status, listing = api.call("GET", "/api/sd?" + query(op="list", dir=TEST_FOLDER))
    names = [item.get("name") for item in listing] if isinstance(listing, list) else []
    checks.check("listed after rename", "renamed.bin" in names and "test.bin" not in names, names)
    status, answer = api.call("POST", "/api/sd?" + query(op="delete", path=TEST_FOLDER))
    checks.check("delete the folder", status == 200, answer if status != 200 else "")
    if "autoboot" in settings:
        status, answer = api.call("POST", "/api/settings?" + query(autoboot=settings["autoboot"]))
        written = isinstance(answer, dict) and answer.get("autoboot") == settings["autoboot"]
        checks.check("setting written back", status == 200 and written)


def cmd_web(args: argparse.Namespace) -> None:
    """Checks the web API, reading only unless --write."""
    api, checks = Api(args.host), Checks()
    settings = check_reading(api, checks)
    if args.write:
        check_writing(api, checks, settings)
    checks.finish()


def cmd_flash(args: argparse.Namespace) -> None:
    """Flashes an image from the WiFi mode and waits for the board to come back with it loaded."""
    api = Api(args.host)
    status, answer = api.call("POST", "/api/boot?" + query(path=args.path, entry=args.entry, then="flash"))
    print("boot request:", status, answer)
    if status != 200:
        sys.exit(1)
    wanted = answer.get("id") if isinstance(answer, dict) else None
    start = time.time()
    went_away = False
    while time.time() - start < args.timeout:
        time.sleep(3)
        try:
            status, info = api.call("GET", "/api/info", timeout=5)
        except OSError:
            went_away = True
            print(f"{time.time() - start:5.0f} s  not answering (flashing)")
            continue
        if status == 200 and went_away:
            print(f"{time.time() - start:5.0f} s  back: loaded {info.get('loaded')}")
            ok = not wanted or info.get("loaded") == wanted
            print("ok" if ok else f"FAIL: expected {wanted}")
            sys.exit(0 if ok else 1)
    print("FAIL: the board did not come back in", args.timeout, "s")
    sys.exit(1)


def cmd_log(args: argparse.Namespace) -> None:
    """Prints the log files of the card."""
    _, data = Api(args.host).call("GET", "/api/log", timeout=60)
    sys.stdout.write(data.decode("utf-8", "replace") if isinstance(data, bytes) else json.dumps(data))


def cmd_memory(args: argparse.Namespace) -> None:
    """Prints the memory of the board as a Markdown table, next to a measure saved before."""
    status, stats = Api(args.host).call("GET", "/api/stats")
    if status != 200 or not isinstance(stats, dict):
        sys.exit(f"/api/stats: HTTP {status}")
    now = {
        "internal RAM free": stats["ram"],
        "largest free block": stats["ramLargest"],
        "lowest since the start": stats["ramMin"],
        "PSRAM free": stats["ps"] if stats["psram"] else None,
    }
    now.update({f"stack left, {s['name']}": s["free"] for s in stats.get("stacks", [])})
    before = json.loads(Path(args.baseline).read_text()) if args.baseline else {}
    print(f"| bytes ({'with' if stats['psram'] else 'without'} PSRAM) | now | before | change |")
    print("|---|--:|--:|--:|")
    for name, value in now.items():
        old = before.get(name)
        change = f"{value - old:+,d}" if value is not None and old is not None else "-"
        shown = "-" if value is None else f"{value:,d}"
        print(f"| {name} | {shown} | {'-' if old is None else format(old, ',d')} | {change} |")
    if args.save:
        Path(args.save).write_text(json.dumps(now, indent=1) + "\n")


# ---- Short memory on purpose (tools/test_memory.cpp) ----

# what is left at each level, in KB: internal RAM free, its longest piece, PSRAM free
EDGES = {"free": [40, 30, 20, 15, 10, 6], "largest": [16, 8, 4], "psram": [512, 128, 32]}
EDGES_QUICK = {"free": [20, 10], "largest": [8], "psram": [128]}
EDGE_FILE_SIZE = 300000
NO_ANSWER = (OSError, http.client.HTTPException, ftplib.Error, EOFError)


class Edges:
    """The board of the test build, and what is done with it at each level."""

    def __init__(self, args: argparse.Namespace) -> None:
        self.api = Api(args.host)
        self.https = args.https
        self.password = args.ftp_password
        self.settle = args.settle
        self.host = urllib.parse.urlsplit(self.api.base).hostname or args.host
        self.ftp_port = args.ftp_port
        status, settings = self.api.call("GET", "/api/settings")
        self.settings = settings if status == 200 and isinstance(settings, dict) else {}
        self.data = os.urandom(EDGE_FILE_SIZE)
        self.normal: dict[str, str] = {}  # with all its memory
        self.ftp_open = bool(self.settings.get("ftp")) and self.reaches_ftp()

    def reaches_ftp(self) -> bool:
        """Tells if the port of the FTP server can be reached from this computer (a firewall may not let it)."""
        try:
            socket.create_connection((self.host, self.ftp_port), timeout=5).close()
        except OSError as e:
            print(f"FTP is not tested: port {self.ftp_port} cannot be reached from here ({e})")
            return False
        return True

    def memory(self, **asked: int) -> dict:
        """Asks for a level (or nothing) and returns the memory before it is applied."""
        path = "/api/memtest" + ("?" + query(**asked) if asked else "")
        status, answer = self.api.call("GET", path, timeout=10)
        if status != 200 or not isinstance(answer, dict):
            sys.exit(f"/api/memtest: HTTP {status}. Is it the build of tools/build_edges.sh?")
        return answer

    def wait(self, seconds: float) -> dict | None:
        """Returns the memory once the board answers, or None if it does not in that time."""
        end = time.time() + seconds
        while time.time() < end:
            with contextlib.suppress(*NO_ANSWER):
                return self.memory()
            time.sleep(min(1, self.settle))
        return None

    def page(self) -> str:
        """The web page and what it asks for first."""
        for path in ("/", "/api/info", "/api/sd?" + query(op="list", dir="")):
            status, _ = self.api.call("GET", path, timeout=20)
            if status != 200:
                return f"refused ({status})"
        return "ok"

    def card(self) -> str:
        """A file to the card and back."""
        path = f"{TEST_FOLDER}/edge.bin"
        self.api.call("POST", "/api/sd?" + query(op="mkdir", path=TEST_FOLDER))
        self.api.call("POST", "/api/sd?" + query(op="delete", path=path))  # of the level before
        status, answer = upload(self.api, path, self.data, zlib.crc32(self.data))
        if status != 200:
            return f"refused ({status} {answer.get('error') if isinstance(answer, dict) else ''})"
        status, back = self.api.call("GET", "/api/sd?" + query(op="get", path=path), timeout=60)
        if status != 200:
            return f"refused ({status})"
        return "ok" if back == self.data else "OTHER BYTES"

    def ftp(self) -> str:
        """Two FTP connections at once, as the programs open them."""
        sessions = []
        try:
            for _ in range(2):
                session = ftplib.FTP(timeout=20)
                sessions.append(session)
                session.connect(self.host, self.ftp_port)
                session.login(self.settings.get("ftp_user") or "anonymous", self.password or "")
                session.nlst()
        finally:
            for session in sessions:
                session.close()
        return "ok"

    def github(self) -> str:
        """The list of releases over HTTPS, which takes the longest piece of memory."""
        status, answer = self.api.call("POST", "/api/memtest/https", timeout=60)
        if status != 200 or not isinstance(answer, dict):
            return f"refused ({status})"
        why = answer.get("error")
        return f"refused ({why})" if why else "ok"

    def use(self) -> dict[str, str]:
        """Does everything and returns how each thing went; not answering is not a failure by itself."""
        steps: dict[str, Callable[[], str]] = {"page": self.page, "card": self.card}
        if self.ftp_open and (self.password or not self.settings.get("ftp_password")):
            steps["ftp"] = self.ftp
        if self.https:
            steps["https"] = self.github
        results = {}
        for name, step in steps.items():
            try:
                results[name] = step()
            except (*NO_ANSWER, ValueError) as e:  # ValueError: an answer cut short
                results[name] = f"refused ({type(e).__name__})"
        return results

    def level(self, kind: str, kb: int) -> tuple[bool, str]:
        """Leaves the board with that memory, uses it, gives it back and checks that it is well."""
        before = self.memory(**{kind: kb})
        time.sleep(self.settle)
        held = self.wait(10)
        results = self.use()
        # it gives the memory back on its own after 90 s, if it cannot be asked
        try:
            self.memory(clear=1)
        except NO_ANSWER:
            held = None
        time.sleep(self.settle)
        after = self.wait(120)
        text = ", ".join(f"{name} {result}" for name, result in results.items())
        if after is None:
            return False, "STOPPED ANSWERING; " + text
        if after["boot"] != before["boot"]:
            return False, f"RESTARTED (reason {after['reset']}); " + text
        if "OTHER BYTES" in results.values():
            return False, text
        again = self.use()
        # what already failed with all its memory is told once, in "normal"
        if any(result != "ok" and self.normal.get(name) == "ok" for name, result in again.items()):
            return False, text + "; WITH THE MEMORY BACK: " + ", ".join(f"{n} {r}" for n, r in again.items())
        left = (
            f"{held['free'] // 1024} KB free, longest {held['largest'] // 1024}" if held else "not measured"
        )
        return True, f"{left}; {text}"


def cmd_edges(args: argparse.Namespace) -> None:
    """Leaves the board short of memory, level by level, and checks that it refuses instead of failing."""
    board, checks = Edges(args), Checks()
    start = board.memory(clear=1)
    info = {}
    with contextlib.suppress(*NO_ANSWER, ValueError):  # without PSRAM it can be cut short already
        _, answer = board.api.call("GET", "/api/info")
        info = answer if isinstance(answer, dict) else {}
    print(f"{info.get('board')}, {info.get('version')}, PSRAM {info.get('psram')} KB", flush=True)
    results = board.normal = board.use()
    now = board.wait(10) or start
    enough = not args.floor or now["lowest"] >= args.floor * 1024
    checks.check(
        "normal",
        enough and all(result == "ok" for result in results.values()),
        f"lowest {now['lowest'] // 1024} KB; " + ", ".join(f"{n} {r}" for n, r in results.items()),
    )
    report = {"board": info.get("board"), "version": info.get("version"), "normal": now, "levels": {}}
    for kind, levels in (EDGES_QUICK if args.quick else EDGES).items():
        for kb in levels:
            if now[kind] <= kb * 1024:
                continue  # it has no more than that already
            ok, text = board.level(kind, kb)
            checks.check(f"{kind} {kb} KB", ok, text)
            report["levels"][f"{kind} {kb}"] = {"ok": ok, "result": text}
            if not ok:
                if board.wait(60) is None:
                    checks.check("the board answers", False)
                    checks.finish()
                break  # with less it would be the same
    with contextlib.suppress(*NO_ANSWER):
        board.api.call("POST", "/api/sd?" + query(op="delete", path=TEST_FOLDER))
    if args.save:
        Path(args.save).write_text(json.dumps(report, indent=1) + "\n")
    checks.finish()


# ---- Every video mode ----

VIDEO_MODES = (
    "vga384_60",
    "vga400_60",
    "vga720_60",
    "vga384_50",
    "vga400_50",
    "vga720_50",
    "crt384",
    "crt384_2e",
    "crt768",
    "vga720x576_50",
)
LOADER_INI = "loader.ini"
QUESTIONS_OF_A_MODE = 10  # to GitHub: the search at the start of the WiFi mode and the whole one
QUESTIONS_WITH_EXTRAS = 20  # with the extra emulators, each from a repository of its own
RESTART_TIMEOUT = 300  # video=auto shows every mode three times before the board goes on
WRITE_TIMEOUT = 120  # a board that failed may be starting again
SEARCH_TIMEOUT = 300
FIRST_SEARCH_WAIT = 20
DOWNLOAD_TIMEOUT = 600


def with_setting(ini: bytes, key: str, value: str) -> bytes:
    """Returns loader.ini with a setting changed: its line, or a new one at the end."""
    line = re.compile(rb"(?im)^([ \t]*" + key.encode() + rb"[ \t]*=)[^\r\n]*")
    if line.search(ini):
        return line.sub(lambda m: m[1] + value.encode(), ini)
    return ini.rstrip(b"\r\n") + f"\n{key}={value}\n".encode()


def without_extras(ini: bytes) -> bytes:
    """Returns loader.ini with the lines of the extra emulators commented out."""
    return re.sub(rb"(?im)^([ \t]*extra_emulator\d+[ \t]*=)", rb";\1", ini)


def github_file(offer: dict) -> bytes:
    """Returns the file of a version found, from GitHub (a download is not one of its questions)."""
    path = urllib.parse.quote(f"{offer['repo']}/releases/download/{offer['tag']}/{offer['asset']}")
    with urllib.request.urlopen(f"https://github.com/{path}", timeout=60) as response:
        return response.read()


def questions_left() -> tuple[int, float]:
    """Returns how many questions GitHub still answers to this address, and the seconds until all of them do."""
    try:
        with urllib.request.urlopen("https://api.github.com/rate_limit", timeout=15) as response:
            core = json.loads(response.read())["resources"]["core"]
    except (OSError, ValueError, KeyError):
        return QUESTIONS_OF_A_MODE, 0  # not known: the board will tell
    return core["remaining"], max(0.0, core["reset"] - time.time())


class Modes:
    """A board taken through the video modes."""

    def __init__(self, args: argparse.Namespace) -> None:
        self.api = Api(args.host)
        self.poll = args.poll
        status, info = self.api.call("GET", "/api/info")
        if status != 200 or not isinstance(info, dict):
            sys.exit(f"/api/info: HTTP {status}")
        self.info = info
        self.loaded = info.get("loaded")
        if not self.loaded:
            sys.exit("no emulator is loaded: start one from the menu first (the board restarts through it)")
        status, ini = self.api.call("GET", "/api/sd?" + query(op="get", path=LOADER_INI))
        if status != 200 or not isinstance(ini, bytes):
            sys.exit(f"{LOADER_INI}: HTTP {status}")
        self.ini = ini
        self.tested = without_extras(ini) if args.no_extras else ini
        self.picked: tuple[dict, bytes] | None = None  # the version every mode downloads, and its bytes

    def write_ini(self, ini: bytes) -> None:
        """Puts a loader.ini on the card, and tries again if the network fails."""
        problem: object = ""
        end = time.time() + WRITE_TIMEOUT
        while time.time() < end:
            try:
                path = query(op="upload", path=LOADER_INI, replace=1, crc=f"{zlib.crc32(ini):08x}")
                status, answer = self.api.call("POST", "/api/sd?" + path, ini, timeout=60)
                if status == 200:
                    return
                problem = f"HTTP {status} {answer}"
            except NO_ANSWER as e:
                problem = e
            time.sleep(self.poll)
        raise OSError(f"{LOADER_INI} not written: {problem}")

    def restart(self) -> None:
        """Restarts the board and waits for its WiFi mode: it is asked for the version it has loaded already."""
        status, answer = self.api.call("POST", "/api/boot?" + query(id=self.loaded, then="flash"), timeout=60)
        if status != 200:
            raise OSError(f"it does not restart: HTTP {status} {answer}")
        went_away = False
        end = time.time() + RESTART_TIMEOUT
        while time.time() < end:
            time.sleep(self.poll)
            try:
                status, _ = self.api.call("GET", "/api/stats", timeout=4)
            except NO_ANSWER:
                went_away = True
                continue
            if went_away and status == 200:
                return
        raise OSError("it did not come back" if went_away else "it did not restart")

    def in_mode(self, mode: str) -> bool:
        """Tells if the board started in a mode: loader.ini still has it, and the page says if it is a CRT one."""
        _, ini = self.api.call("GET", "/api/sd?" + query(op="get", path=LOADER_INI))
        _, settings = self.api.call("GET", "/api/settings")
        return (
            isinstance(ini, bytes)
            and with_setting(ini, "video", mode) == ini
            and isinstance(settings, dict)
            and settings.get("crt") == int(mode.startswith("crt"))
        )

    def first_search(self) -> None:
        """Waits for the search at the start of the WiFi mode: without PSRAM two TLS connections do not fit."""
        end = time.time() + FIRST_SEARCH_WAIT  # for it to start: it may be off in the options
        while time.time() < end:
            with contextlib.suppress(*NO_ANSWER, ValueError):
                _, found = self.api.call("GET", "/api/github/scan", timeout=30)
                if isinstance(found, dict) and found.get("running"):
                    end = time.time() + SEARCH_TIMEOUT
                elif isinstance(found, dict) and found.get("steps"):
                    return
            time.sleep(self.poll)

    def pick(self, offers: list[dict]) -> tuple[dict, bytes] | None:
        """Returns a version to download, the same one in every mode, and its bytes as GitHub gives them.

        Of an emulator, because the loader would install itself, and not on the card, where it is deleted later.
        """
        for offer in offers:
            if offer["target"] == "loader" or offer["state"] != "new" or offer["web"] or not offer["sha256"]:
                continue
            if self.picked:
                if all(offer[key] == self.picked[0][key] for key in ("target", "tag", "asset")):
                    return offer, self.picked[1]
                continue
            with contextlib.suppress(OSError):  # kept with another name than the one on GitHub: the next one
                self.picked = offer, github_file(offer)
                return self.picked
        return None

    def download(self, offers: list[dict]) -> tuple[str, int]:
        """Downloads a version found to the card, reads it back and deletes it; returns how it went and its KB/s."""
        picked = self.pick(offers)
        if not picked:
            return "no version to download that is not on the card", 0
        offer, data = picked
        path = f"{offer['target']}/{offer['asset']}"
        start = time.time()
        try:
            status, got = self.api.call(
                "POST",
                "/api/github/get?" + query(id=offer["id"], tag=offer["tag"], asset=offer["asset"]),
                timeout=DOWNLOAD_TIMEOUT,
            )
            seconds = time.time() - start
            if status != 200 or not isinstance(got, dict) or got.get("done") != "saved":
                return str(got.get("error") if isinstance(got, dict) else f"HTTP {status}"), 0
            status, back = self.api.call("GET", "/api/download?" + query(path=path), timeout=DOWNLOAD_TIMEOUT)
            if status != 200:
                return f"not read back: HTTP {status}", 0
            return ("ok" if back == data else "OTHER BYTES"), round(len(data) / 1024 / max(seconds, 0.001))
        finally:
            with contextlib.suppress(*NO_ANSWER):
                self.api.call("POST", "/api/delete?" + query(path=path), timeout=60)

    def search(self) -> tuple[str, list[dict]]:
        """Searches for new versions of everything; returns how it went and what it found."""
        end = time.time() + SEARCH_TIMEOUT
        method, path, last = "POST", "/api/github/scan?start=1", "no answer"
        while time.time() < end:
            try:
                status, found = self.api.call(method, path, timeout=30)
            except (*NO_ANSWER, ValueError) as e:  # busy with TLS, or an answer cut short
                last = type(e).__name__
                time.sleep(self.poll)
                continue
            if status != 200 or not isinstance(found, dict):
                last = f"HTTP {status}"
            elif found.get("running"):
                method, path, last = "GET", "/api/github/scan", "it does not end"
            elif found.get("partial"):  # the one of the loader alone, at the start of the WiFi mode
                method, path = "POST", "/api/github/scan?start=1"
            else:
                errors, offers = found.get("errors", []), found.get("offers", [])
                return ("; ".join(errors) or ("ok" if offers else "nothing found")), offers
            time.sleep(self.poll)
        return last, []

    def measure(self, mode: str) -> dict[str, Any]:
        """Does everything in a mode and returns its row of the table."""
        ini = with_setting(with_setting(self.tested, "video", mode), "video_sync", "0")
        self.write_ini(ini)  # video_sync=0: the emulator loaded keeps its own mode
        self.restart()
        if not self.in_mode(mode):
            return {"ok": False, "problem": "it started in another mode"}
        self.first_search()
        search, offers = self.search()
        download, speed = self.download(offers)
        _, stats = self.api.call("GET", "/api/stats")
        return {
            "ok": download == search == "ok",
            "download": download,
            "speed": speed,
            "search": search,
            "found": len(offers),
            "free": stats["ram"],
            "largest": stats["ramLargest"],
            "lowest": stats["ramMin"],
        }

    def put_back(self) -> None:
        """Leaves loader.ini as it was and restarts; if it cannot, keeps the file here (it may have passwords)."""
        try:
            self.write_ini(self.ini)
        except OSError as e:
            kept = Path(f"loader-ini-{time.strftime('%Y%m%d-%H%M%S')}.ini")
            kept.touch(mode=0o600)
            kept.write_bytes(self.ini)
            sys.exit(f"FAIL: {e}. The {LOADER_INI} of the board is in {kept}: copy it to the card")
        try:
            self.restart()
        except OSError as e:
            sys.exit(f"FAIL: {LOADER_INI} is as it was, but {e}")


def modes_table(info: dict, rows: dict[str, dict[str, Any]]) -> str:
    """Returns the Markdown table of the modes measured."""
    psram = "with" if info.get("psram") else "without"
    lines = [
        f"Emu Loader {info.get('version')}, {info.get('board')}, {psram} PSRAM",
        "",
        "| mode | download | KB/s | search | versions | RAM free | largest block | lowest | |",
        "|---|---|--:|---|--:|--:|--:|--:|---|",
    ]
    for mode, row in rows.items():
        result = "ok" if row["ok"] else "**FAIL**"
        if "problem" in row:
            lines.append(f"| {mode} | {row['problem']} | | | | | | | {result} |")
            continue
        numbers = " | ".join(f"{row[name]:,d}" for name in ("free", "largest", "lowest"))
        lines.append(
            f"| {mode} | {row['download']} | {row['speed']} | {row['search']} | {row['found']} | {numbers} | {result} |"
        )
    return "\n".join(lines)


def cmd_modes(args: argparse.Namespace) -> None:
    """Uses the board in every video mode and prints the table a release needs."""
    wanted = args.only.split(",") if args.only else list(VIDEO_MODES)
    unknown = [mode for mode in wanted if mode not in VIDEO_MODES]
    if unknown:
        sys.exit(f"no such mode: {', '.join(unknown)}. They are {', '.join(VIDEO_MODES)}")
    board = Modes(args)
    rows: dict[str, dict[str, Any]] = {}
    extras = not args.no_extras and any(e.get("extra") for e in board.info.get("emulators", []))
    questions = QUESTIONS_WITH_EXTRAS if extras else QUESTIONS_OF_A_MODE
    try:
        for mode in wanted:
            left, seconds = questions_left()
            if left < questions and seconds:
                print(f"GitHub answers {left} more questions: waiting {seconds / 60:.0f} min", flush=True)
                time.sleep(seconds + 5)
            print(f"{time.strftime('%H:%M:%S')} {mode}", flush=True)
            try:
                rows[mode] = board.measure(mode)
            except (*NO_ANSWER, ValueError, KeyError, TypeError) as e:
                rows[mode] = {"ok": False, "problem": str(e) or type(e).__name__}
    except KeyboardInterrupt:
        print(f"\nstopped: {len(rows)} of {len(wanted)} modes done")
    finally:
        print(f"{time.strftime('%H:%M:%S')} {LOADER_INI} as it was", flush=True)
        board.put_back()
    table = modes_table(board.info, rows)
    print("\n" + table)
    if args.save:
        Path(args.save).write_text(table + "\n", encoding="utf-8")
    sys.exit(0 if len(rows) == len(wanted) and all(row["ok"] for row in rows.values()) else 1)


# ---- Command line ----

COMMANDS: dict[str, Callable[[argparse.Namespace], None]] = {
    "ports": cmd_ports,
    "chip": cmd_chip,
    "backup": cmd_backup,
    "verify": cmd_verify,
    "monitor": cmd_monitor,
    "serial": cmd_serial,
    "web": cmd_web,
    "flash": cmd_flash,
    "log": cmd_log,
    "memory": cmd_memory,
    "modes": cmd_modes,
    "edges": cmd_edges,
}


def parse_arguments() -> argparse.Namespace:
    """Returns the command and its options."""
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("ports", help="serial ports found")
    for name, text in (
        ("chip", "chip, MAC and flash"),
        ("backup", "the whole flash to a file"),
        ("verify", "the loader partition holds an image"),
        ("monitor", "serial output with a summary"),
    ):
        command = commands.add_parser(name, help=text)
        command.add_argument("--port", required=True, help="serial port of the board")
        if name == "backup":
            command.add_argument("--out", help="file to write (default: backup-<date>.bin)")
        if name == "verify":
            command.add_argument("--image", required=True, help="loader-<version>.bin of a release")
        if name == "monitor":
            command.add_argument("--seconds", type=float, default=0, help="stop after this time (0: Ctrl+C)")
            command.add_argument("--reset", action="store_true", help="restart the board first")
            command.add_argument("--out", help="also append the output to this file")
    command = commands.add_parser("serial", help="a command over the serial port")
    command.add_argument("--port", required=True, help="serial port of the board")
    command.add_argument(
        "--timeout", type=float, default=10, help="seconds without anything from the board before giving up"
    )
    command.add_argument("--out", help="file that get writes (default: the name of the file, here)")
    command.add_argument("words", nargs="+", metavar="command", help="the command and its arguments")
    command = commands.add_parser("web", help="check the web API")
    command.add_argument("--host", required=True, help="address of the board")
    command.add_argument("--write", action="store_true", help="also write a test folder on the card")
    command = commands.add_parser("flash", help="flash an image from the WiFi mode")
    command.add_argument("--host", required=True, help="address of the board")
    command.add_argument("--path", required=True, help="image, as the web page names it")
    command.add_argument("--entry", help="image inside a zip")
    command.add_argument("--timeout", type=float, default=180, help="seconds to wait for the board")
    command = commands.add_parser("log", help="print the log files")
    command.add_argument("--host", required=True, help="address of the board")
    command = commands.add_parser("memory", help="the memory of the WiFi mode, as a table")
    command.add_argument("--host", required=True, help="address of the board")
    command.add_argument("--save", help="write the numbers to this JSON file")
    command.add_argument("--baseline", help="JSON file of an earlier --save to compare with")
    command = commands.add_parser("modes", help="downloads, searches and memory in every video mode")
    command.add_argument("--host", required=True, help="address of the board, in its WiFi mode")
    command.add_argument("--only", help="these modes, separated by commas (default: all)")
    command.add_argument(
        "--no-extras", action="store_true", help="without the extra emulators: fewer questions"
    )
    command.add_argument("--save", help="write the table to this file")
    command.add_argument("--poll", type=float, default=2, help=argparse.SUPPRESS)
    command = commands.add_parser("edges", help="short memory on purpose (tools/build_edges.sh)")
    command.add_argument("--host", required=True, help="address of the board")
    command.add_argument("--quick", action="store_true", help="fewer levels")
    command.add_argument("--https", action="store_true", help="also GitHub, over the Internet")
    command.add_argument(
        "--ftp-password", help="of the FTP server, if it has one (without it, FTP is not used)"
    )
    command.add_argument("--ftp-port", type=int, default=21, help=argparse.SUPPRESS)
    command.add_argument("--floor", type=int, default=0, help="KB of internal RAM it must never go under")
    command.add_argument("--save", help="write the results to this JSON file")
    command.add_argument("--settle", type=float, default=1, help=argparse.SUPPRESS)
    return parser.parse_args()


def main() -> None:
    """Runs the command given on the command line."""
    args = parse_arguments()
    COMMANDS[args.command](args)


if __name__ == "__main__":
    main()
