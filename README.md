# ShowActionsRing

Unofficial Windows utility for triggering the native **Logitech Actions Ring** through the local Logi Options+ agent.

> This project is independent and is not affiliated with, endorsed by, or supported by Logitech.

## What it does

`ShowActionsRing.exe` sends a local IPC request to the running Logi Options+ agent:

```text
SET /radial_menu/show
```

with:

```json
{
  "@type": "type.googleapis.com/logi.protocol.radial_menu.ShowMenu"
}
```

The utility then immediately exits.

This can be useful when you want to trigger the native Actions Ring from another application, hotkey, macro tool, or a device managed by software such as Logitech G HUB.

## Example

```text
G502 X button
      |
      v
Logitech G HUB
      |
      v
ShowActionsRing.exe
      |
      v
Logi Options+ agent
      |
      v
Native Actions Ring
```

## Requirements

- Windows 10 or Windows 11
- Logi Options+ installed
- Logi Options+ background agent running
- Actions Ring available in the installed Options+ environment

The compiled executable does **not** require Python.

## Usage

Run:

```text
ShowActionsRing.exe
```

Normally there is no window. The process sends one request and exits.

If the Options+ agent Named Pipe cannot be found or opened, an error dialog is displayed.

### Logitech G HUB

A typical setup is:

1. Put `ShowActionsRing.exe` in a permanent folder.
2. Open Logitech G HUB.
3. Select the desired G-series device.
4. Assign **Launch Application** (or equivalent) to a button.
5. Select `ShowActionsRing.exe`.

Pressing that button should then ask the running Options+ agent to display the native Actions Ring.

## How it works

The program locates the local Windows Named Pipe whose name begins with:

```text
\\.\pipe\logitech_kiros_agent-
```

It opens the pipe in byte mode and sends the request using the framing expected by the local Options+ agent:

```text
LE32(body length)
BE32(protocol length)
"json"
BE32(message length)
JSON message
```

The JSON request is:

```json
{
  "msg_id": "<unique id>",
  "verb": "SET",
  "path": "/radial_menu/show",
  "payload": {
    "@type": "type.googleapis.com/logi.protocol.radial_menu.ShowMenu"
  }
}
```

No Logitech executable, configuration database, firmware, or device memory is modified.

## Building

### Requirements

Install Visual Studio Build Tools with the **Desktop development with C++** workload.

Then open:

```text
x64 Native Tools Command Prompt for VS
```

and run:

```bat
build.bat
```

Output:

```text
build\ShowActionsRing.exe
```

Equivalent compiler command:

```bat
cl /std:c++17 /O2 /EHsc /DUNICODE /D_UNICODE src\ShowActionsRing.cpp /link /SUBSYSTEM:WINDOWS /OUT:build\ShowActionsRing.exe
```

## Repository layout

```text
ShowActionsRing/
├─ src/
│  └─ ShowActionsRing.cpp
├─ .gitignore
├─ build.bat
├─ LICENSE
└─ README.md
```

## Security / behavior

ShowActionsRing:

- communicates only with a local Windows Named Pipe
- does not connect to the Internet
- does not inject code into Logitech processes
- does not patch Logitech binaries
- does not modify device firmware
- does not require administrator privileges under normal conditions
- sends one Actions Ring request and exits

## Compatibility

This project uses an **undocumented internal Logi Options+ IPC interface**.

A future Options+ update may change:

- the Named Pipe name
- the framing format
- the route
- the protobuf message type
- the behavior of the Actions Ring service

If Logitech changes the internal protocol, this utility may need to be updated.

## Disclaimer

Logitech, Logi, Logi Options+, G HUB, Actions Ring, and related product names are trademarks of their respective owners.

This project is an independent interoperability and research utility and is not affiliated with Logitech.

## License

MIT
