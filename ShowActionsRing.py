import os
import json
import struct
import win32file
import win32pipe


def find_pipe():
    for name in os.listdir(r"\\.\pipe"):
        if name.startswith("logitech_kiros_agent-"):
            return rf"\\.\pipe\{name}"

    raise RuntimeError("Logi Options+ agent not found")


def make_frame(message):
    data = json.dumps(
        message,
        separators=(",", ":")
    ).encode("utf-8")

    protocol = b"json"

    body = (
        struct.pack(">I", len(protocol))
        + protocol
        + struct.pack(">I", len(data))
        + data
    )

    return struct.pack("<I", len(body)) + body


pipe = find_pipe()

handle = win32file.CreateFile(
    pipe,
    win32file.GENERIC_READ | win32file.GENERIC_WRITE,
    0,
    None,
    win32file.OPEN_EXISTING,
    0,
    None
)

try:
    win32pipe.SetNamedPipeHandleState(
        handle,
        win32pipe.PIPE_READMODE_BYTE,
        None,
        None
    )

    request = {
        "msg_id": "actions-ring",
        "verb": "SET",
        "path": "/radial_menu/show",
        "payload": {
            "@type":
            "type.googleapis.com/logi.protocol.radial_menu.ShowMenu"
        }
    }

    win32file.WriteFile(
        handle,
        make_frame(request)
    )

finally:
    win32file.CloseHandle(handle)