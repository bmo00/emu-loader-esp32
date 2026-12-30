#!/usr/bin/env python3
"""FTP server of the WiFi mode with a real client (ftplib): test_ftp.py <ftp_server> <its folder>."""

import ftplib
import io
import os
import shutil
import socket
import struct
import subprocess
import sys
import threading
import unittest
from collections.abc import Callable
from pathlib import Path

SERVER, ROOT = sys.argv[1], Path(sys.argv[2])


def names(folder: Path) -> list[str]:
    """Returns what a folder holds."""
    return sorted(f.name for f in folder.iterdir())


def app(size: int = 3000) -> bytes:
    """The start of an ESP32 image: enough for the check of its contents."""
    return bytes([0xE9, 1, 2, 0x20]) + bytes(size)


class Ftp(unittest.TestCase):
    """A server and a client connected to it."""

    ARGS = []

    def setUp(self) -> None:
        """Starts the server and connects."""
        self.server = subprocess.Popen([SERVER] + self.ARGS, stdout=subprocess.PIPE, text=True)
        self.addCleanup(self.close)
        self.port = int(self.server.stdout.readline().split()[1])
        self.ftp = self.connect()

    def close(self) -> None:
        """Stops the server, and empties its folder: what a test that fails leaves is not for the next one."""
        self.server.kill()
        self.server.wait()
        self.server.stdout.close()
        shutil.rmtree(ROOT)

    def wait_gone(self) -> None:
        """Waits until the server is done with a client that left, 10 seconds at most."""
        limit = threading.Timer(10, self.server.kill)  # then what it says ends
        limit.start()
        try:
            gone = any(line.startswith("client gone") for line in self.server.stdout)
        finally:
            limit.cancel()
        self.assertTrue(gone, "the server is not done with the client that left")

    def connect(self) -> ftplib.FTP:
        """Returns a new client, logged in when the server asks for no password."""
        ftp = ftplib.FTP(encoding="utf-8")
        ftp.connect("127.0.0.1", self.port, timeout=10)
        self.addCleanup(ftp.close)
        if not self.ARGS:
            ftp.login()
        return ftp

    def put(self, name: str, data: bytes) -> str:
        """Uploads a file."""
        return self.ftp.storbinary("STOR " + name, io.BytesIO(data))

    def get(self, name: str, rest: int | None = None) -> bytes:
        """Downloads a file, from a place on."""
        out = []
        self.ftp.retrbinary("RETR " + name, out.append, rest=rest)
        return b"".join(out)

    def refused(self, code: int, f: Callable[..., object], *args: object) -> None:
        """Checks that a call is answered with an error code."""
        with self.assertRaises(ftplib.Error) as e:
            f(*args)
        self.assertEqual(str(e.exception)[:3], str(code), e.exception)


class Session(Ftp):
    """What a client can do."""

    def test_files(self) -> None:
        """Files and folders: sent, read, listed, renamed and deleted."""
        self.ftp.mkd("/juegos ñ")
        self.ftp.cwd("juegos ñ")
        self.assertEqual(self.ftp.pwd(), "/juegos ñ")
        for size in (0, 1, 4095, 4096, 4097, 2 << 20, (3 << 20) + 5001, 300001):
            data = os.urandom(size)
            self.put("a.tap", data)  # replaced each time
            self.assertEqual(self.get("a.tap"), data)
            self.assertEqual(self.ftp.size("a.tap"), size)
        self.assertEqual(self.get("a.tap", rest=5001), data[5001:])
        self.ftp.sendcmd("MFMT 20200102030405 a.tap")
        self.assertEqual(self.ftp.sendcmd("MDTM a.tap"), "213 20200102030405")
        self.assertEqual(
            [(n, f["type"], f.get("size"), f["modify"]) for n, f in self.ftp.mlsd()],
            [("a.tap", "file", "300001", "20200102030405")],
        )
        lines = []
        self.ftp.retrlines("LIST -la", lines.append)
        self.assertEqual(lines, ["-rw-r--r-- 1 ftp ftp 300001 Jan 02  2020 a.tap"])
        self.ftp.rename("a.tap", "A.TAP")
        self.assertEqual(self.ftp.nlst(), ["A.TAP"])
        self.refused(550, self.ftp.rmd, "/juegos ñ")  # not empty
        self.refused(550, self.ftp.delete, "/juegos ñ")
        self.ftp.delete("A.TAP")
        self.ftp.cwd("..")
        self.ftp.rmd("juegos ñ")
        self.refused(550, self.ftp.cwd, "juegos ñ")
        self.refused(550, self.get, "nothing")
        self.assertEqual(names(ROOT), [".loader"])

    def test_into_itself(self) -> None:
        """A folder is not moved into itself, by any of its names."""
        self.ftp.mkd("/Mine")
        self.refused(553, self.ftp.rename, "/Mine", "/Mine/other")
        self.refused(553, self.ftp.rename, "/Mine", "/mine/other")
        self.ftp.rename("/Mine", "/Mine 2")
        self.ftp.rename("/Mine 2", "/MINE 2")
        self.ftp.rmd("/MINE 2")

    def test_settings(self) -> None:
        """The rest of the loader knows of a loader.ini replaced, renamed or deleted."""
        self.put("/loader.ini", b"log=1\n")
        self.put("/loader.ini", b"log=0\n")
        self.assertEqual(self.get("/loader.ini"), b"log=0\n")
        self.ftp.rename("/loader.ini", "/other.ini")
        self.ftp.delete("/other.ini")
        self.assertEqual(names(ROOT), [".loader"])
        # no replacement left half done; the folders written to are noted until the next start
        self.assertEqual(names(ROOT / ".loader"), ["firmwares", "uploads.pending"])
        seen = [self.server.stdout.readline().strip() for _ in range(7)]
        changed = [s.rsplit("/", 1)[1] for s in seen if s.startswith("changed: ")]
        self.assertEqual(changed, ["loader.ini", "loader.ini", "loader.ini", "other.ini", "other.ini"], seen)

    def test_long_names(self) -> None:
        """Names as long as the card takes, in any alphabet; a longer one is refused."""
        longest = "é" * 122 + ".tap"  # 248 bytes
        for name in (longest, "ゼビウス “1983” – €.tap"):
            self.put(name, b"x")
            self.assertEqual(self.get(name), b"x")
            self.assertIn(name, self.ftp.nlst())
            self.ftp.rename(name, "b.tap")
            self.ftp.rename("b.tap", name)
            self.ftp.delete(name)
        self.refused(553, self.put, "é" + longest, b"x")

    def test_own_files(self) -> None:
        """The files of the loader are read only."""
        state = ROOT / ".loader/state"
        state.write_text("x")
        self.assertEqual(self.get("/.loader/state"), b"x")
        self.refused(553, self.put, "/.loader/state", b"y")
        self.refused(553, self.put, "/a/../.LOADER/state", b"y")
        self.refused(550, self.ftp.delete, "/.loader/state")
        self.refused(550, self.ftp.mkd, "/.loader/x")
        self.refused(550, self.ftp.rmd, "/.loader")
        self.refused(550, self.ftp.rmd, "/")
        self.refused(550, self.ftp.rename, "/.loader/state", "/state")
        self.put("mine", b"z")
        self.refused(553, self.ftp.rename, "mine", "/.loader/state")
        self.ftp.delete("mine")
        state.unlink()

    def test_images(self) -> None:
        """In the folders of the emulators, only images."""
        folder = "/.loader/firmwares/espectrum"
        self.put(folder + "/beta/a.bin", app())  # its folders are made
        self.assertEqual(self.get(folder + "/beta/a.bin"), app())
        self.refused(553, self.put, folder + "/a.txt", app())
        self.refused(553, self.put, folder + "/a.bin", b"not an image")
        self.refused(553, self.put, "/.loader/firmwares/nobody/a.bin", app())
        self.assertEqual(self.ftp.nlst(folder), ["beta"])
        self.put("b.bin", b"not an image")
        self.refused(553, self.ftp.rename, "b.bin", folder + "/b.bin")
        self.ftp.delete("b.bin")
        self.ftp.delete(folder + "/beta/a.bin")
        self.ftp.rmd(folder + "/beta")

    def test_outside(self) -> None:
        """Nothing outside the card."""
        self.ftp.cwd("/../../..")
        self.assertEqual(self.ftp.pwd(), "/")
        self.refused(550, self.get, "/../../../etc/passwd")

    def test_cancelled(self) -> None:
        """An upload cut half way leaves nothing, and does not replace what there was."""
        self.put("keep.tap", b"old")
        for how in ("abort", "reset", "leave"):
            data = self.ftp.transfercmd("STOR keep.tap")
            data.sendall(bytes(50000))
            if how == "abort":
                self.ftp.sock.sendall(b"\xff\xf4\xff\xf2ABOR\r\n")
            elif how == "reset":
                data.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
            else:
                self.ftp.close()
            data.close()
            if how == "leave":
                self.wait_gone()  # no answer to wait for, as in the others
                self.ftp = self.connect()
            else:
                self.assertEqual(self.ftp.getmultiline()[:3], "426")
                if how == "abort":
                    self.ftp.voidresp()
            self.assertEqual(self.get("keep.tap"), b"old")
        self.assertEqual(names(ROOT), [".loader", "keep.tap"])
        self.ftp.delete("keep.tap")

    def test_two(self) -> None:
        """Two connections, as FileZilla: what one receives, the other cannot overwrite, rename nor delete."""
        other = self.connect()
        self.ftp.mkd("d")
        data = self.ftp.transfercmd("STOR d/a.tap")
        data.sendall(b"one")
        self.assertEqual(other.nlst("d"), [])
        self.refused(450, other.storbinary, "STOR d/A.TAP", io.BytesIO(b"two"))
        self.refused(550, other.rmd, "d")
        self.refused(553, other.rename, "d", "e")
        other.storbinary("STOR d/b.tap", io.BytesIO(b"two"))
        data.close()
        self.ftp.voidresp()
        self.assertEqual(self.get("d/a.tap"), b"one")
        for name in ("d/a.tap", "d/b.tap"):
            other.delete(name)
        other.rmd("d")

    def test_full(self) -> None:
        """A file that does not fit leaves nothing."""
        self.refused(452, self.put, "big", bytes(9 << 20))  # the card of the test has 8 MB
        self.assertEqual(self.ftp.nlst(), [".loader"])

    def test_refused(self) -> None:
        """What the server does not do has its own answer."""
        self.ftp.set_pasv(False)
        self.refused(502, self.ftp.nlst)
        self.refused(425, self.ftp.sendcmd, "LIST")
        self.refused(503, self.ftp.sendcmd, "RNTO x")
        self.ftp.sendcmd("REST 10")
        self.refused(504, self.ftp.sendcmd, "STOR x")
        self.refused(502, self.ftp.sendcmd, "APPE x")

    def test_many(self) -> None:
        """A folder with many games is listed whole, and takes little memory."""
        many = ROOT / "many"
        many.mkdir()
        for i in range(3000):
            (many / f"A game with a long name, number {i}.tap").touch()
        self.assertEqual(len(list(self.ftp.mlsd("/many"))), 3000)
        self.ftp.quit()
        line = self.server.stdout.readline()
        heap = int(line.split("heap ")[1].split(",")[0])
        self.assertLess(heap, 50000, line)
        for f in many.iterdir():
            f.unlink()
        many.rmdir()


class Password(Ftp):
    """A server with a user and a password."""

    ARGS = ["nano", "a b;c"]

    def test_login(self) -> None:
        """Nothing before the right user and password."""
        self.refused(530, self.ftp.nlst)
        self.refused(502, self.ftp.sendcmd, "AUTH TLS")
        self.refused(530, self.ftp.login, "nano", "wrong")
        self.refused(530, self.ftp.login, "other", "a b;c")
        self.ftp.login("nano", "a b;c")
        self.assertEqual(self.ftp.pwd(), "/")

    def test_attempts(self) -> None:
        """Three wrong ones close the connection."""
        for _ in range(3):
            self.refused(530, self.ftp.login, "nano", "wrong")
        with self.assertRaises((EOFError, OSError)):
            self.ftp.sendcmd("NOOP")


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], "-q"])
