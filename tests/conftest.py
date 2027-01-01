import json
import socket
import subprocess
import threading
import time

import pytest


PROMPT = "user@host:/$ "

# pytest hook to add command line options for QEMU and ISO path
def pytest_addoption(parser):
    parser.addoption("--qemu", default="qemu-system-i386")
    parser.addoption("--iso", default="os-qemu-test.iso")

class QmpClient:
    # QEMU QMP client to send commands and receive responses
    def __init__(self, host, port, process):
        deadline = time.monotonic() + 15
        while True:
            if process.poll() is not None:
                raise RuntimeError("QEMU exited before opening its QMP socket")
            try:
                self.socket = socket.create_connection((host, port), timeout=1)
                break
            except OSError:
                if time.monotonic() >= deadline:
                    raise TimeoutError("Timed out connecting to QEMU QMP")
                time.sleep(0.1)

        self.socket.settimeout(5)
        self.reader = self.socket.makefile("r", encoding="utf-8")
        greeting = json.loads(self.reader.readline())
        if "QMP" not in greeting:
            raise RuntimeError("QEMU did not provide a QMP greeting")
        self.command_id = 0
        self.execute("qmp_capabilities")

    # Send a command to QEMU and wait for the response
    def execute(self, command, arguments=None):
        self.command_id += 1
        request = {"execute": command, "id": self.command_id}
        if arguments is not None:
            request["arguments"] = arguments
        self.socket.sendall((json.dumps(request) + "\r\n").encode("utf-8"))

        while True:
            response = json.loads(self.reader.readline())
            if response.get("id") != self.command_id:
                continue
            if "error" in response:
                raise RuntimeError("QMP command failed: " + str(response["error"]))
            return response.get("return")

    # Send a key press to QEMU
    def send_key(self, qcode):
        key = {"type": "qcode", "data": qcode}
        self.execute(
            "input-send-event",
            {
                "events": [
                    {"type": "key", "data": {"down": True, "key": key}},
                    {"type": "key", "data": {"down": False, "key": key}},
                ]
            },
        )
        time.sleep(0.02)

    def close(self):
        self.reader.close()
        self.socket.close()


class SerialOutput:
    def __init__(self, process):
        self.process = process
        self.buffer = bytearray()
        self.lock = threading.Lock()
        self.reader_thread = threading.Thread(target=self._read, daemon=True)
        self.reader_thread.start()

    def _read(self):
        while True:
            chunk = self.process.stdout.read1(4096)
            if not chunk:
                return
            with self.lock:
                self.buffer.extend(chunk)

    def position(self):
        with self.lock:
            return len(self.buffer)

    def text(self, start=0):
        with self.lock:
            return self.buffer[start:].decode("ascii", errors="replace").replace("\r", "")

    # Wait for the expected text to appear in the serial output, with a timeout
    def wait_for_text(self, expected, timeout, start=0):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            text = self.text(start)
            if expected in text:
                return text
            if self.process.poll() is not None:
                raise RuntimeError("QEMU exited before expected serial output appeared")
            time.sleep(0.05)
        raise TimeoutError(
            "Timed out waiting for serial output {!r}; received:\n{}".format(
                expected, self.text(start)[-3000:]
            )
        )


class QemuSession:
    prompt = PROMPT

    def __init__(self, qemu, iso):
        self.qemu = qemu
        self.iso = iso
        self.process = None
        self.qmp = None
        self.output = None

    # Start the QEMU process and wait for the prompt to appear in the serial output
    def start(self):
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 0))
            port = listener.getsockname()[1]

        command = [
            self.qemu,
            "-display",
            "none",
            "-serial",
            "stdio",
            "-monitor",
            "none",
            "-qmp",
            "tcp:127.0.0.1:{},server=on,wait=off".format(port),
            "-no-reboot",
            "-cdrom",
            self.iso,
        ]
        self.process = subprocess.Popen(
            command,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        self.output = SerialOutput(self.process)
        self.qmp = QmpClient("127.0.0.1", port, self.process)
        self.output.wait_for_text(PROMPT, timeout=30)

    def send_text(self, text):
        for key in text:
            self.qmp.send_key("spc" if key == " " else key)

    def send_key(self, qcode):
        self.qmp.send_key(qcode)

    def command(self, command, timeout=10):
        start = self.output.position()
        self.send_text(command)
        self.send_key("ret")
        return self.output.wait_for_text(PROMPT, timeout=timeout, start=start)

    def close(self):
        if self.qmp is not None:
            self.qmp.close()
        if self.process is not None and self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()

# Pytest fixture to provide a QEMU session for tests
@pytest.fixture
def qemu(request):
    session = QemuSession(request.config.getoption("--qemu"), request.config.getoption("--iso"))
    try:
        session.start()
        yield session
    finally:
        session.close()
