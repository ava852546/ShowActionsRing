# ShowActionsRing

Unofficial Windows utility that shows the native Logitech Actions Ring through Logi Options+.

## Requirements and usage

- Windows 10 or Windows 11 (64-bit).
- Logi Options+ installed in Program Files, with Actions Ring available and configured.
- Tested on Windows with Options+ agent **2.8.981479**.

Run `ShowActionsRing.exe`, or assign it to **Launch Application** in G HUB.
The compiled program needs no Node.js, Python, Go, Nuxt, or separate server.

The optional `ShowActionsRing.py` wrapper delegates to the built executable (or
`bin\ShowActionsRing.exe` when no build output exists) so it uses the same transport.

On its first launch, it restarts the Options+ **interface** with a local debugging
endpoint and waits for the interface's existing agent connection to become ready.
The agent and updater are not restarted, and device settings are not changed.
Subsequent launches reuse that interface. If Options+ restarts without the debugging
flag, the next launch restores the connection automatically. Repeated button presses
while a launch is in progress are ignored.

The normal result is one Actions Ring request followed by exit code 0, only after
Options+ replies `SUCCESS`. Failures return exit code 1 and show an error dialog.
`%TEMP%\ShowActionsRing.log` records the latest result without device or account data.

```text
ShowActionsRing.exe --check         Check the local interface without showing the ring
ShowActionsRing.exe --quiet         Show the ring; log errors without a dialog
ShowActionsRing.exe --check --quiet Check silently (exit code and log indicate status)
```

`--check` does not start or restart Options+ and only checks that its local page is
available. It does not verify device support or display the ring.

## Why the old executable failed

Options+ 2.7 and later on Windows reject direct named-pipe connections from
non-Logitech clients. The former executable's `/permissions` handshake therefore
failed with "The pipe has been ended". Sending `/radial_menu/show` directly without
that handshake also fails on the tested 2.8 installation.

This version uses the Options+ interface's existing `electronNet` bridge:

```text
ShowActionsRing.exe
  -> local DevTools connection to the Options+ interface
  -> existing electronNet connection to the Options+ agent
  -> SET /radial_menu/show
  -> matching SUCCESS response
```

It does not replace or disconnect the interface's shared agent connection. A single
message listener is reused, responses are matched by unique message ID, and pending
requests are removed on completion or timeout.

## Local debugging endpoint

The interface runs with:

```text
--remote-debugging-address=127.0.0.1 --remote-debugging-port=19222
```

The endpoint gives **other local programs** control of the Options+ interface while
it is running. It must not be exposed to the network. This utility checks the port's
owning process, executable path, Windows session and loopback binding before use;
it also disables HTTP proxies and redirects. An unrelated or non-loopback listener
on that port produces an error instead of being reused or stopped.

To remove the endpoint, fully quit the Options+ interface and launch Options+
normally. ShowActionsRing will enable it again the next time it is run. The utility
does not add startup entries, firewall rules, scheduled tasks, or modify Logitech
executables, firmware or settings databases.

## Building

Use the **x64 Native Tools Command Prompt for Visual Studio** with the Desktop
development with C++ workload and run:

```bat
build.bat
```

Alternatively use a portable Zig compiler (tested with 0.14.1):

```bat
set "ZIG_EXE=C:\path\to\zig.exe"
build.bat
```

Output: `build\ShowActionsRing.exe`. The build uses Windows system libraries only.
Copy the executable to the permanent path configured in G HUB (for example
`bin\ShowActionsRing.exe`). Preserve a backup when replacing an older version.

## Tests

From a Visual Studio developer command prompt:

```bat
cl /nologo /std:c++17 /EHsc /MT tests\JsonTests.cpp /Febuild\JsonTests.exe /Fobuild\JsonTests.obj
build\JsonTests.exe
node tests\RelayTests.cjs
```

The JSON tests cover nested CDP replies, escaped URLs, Unicode, malformed data and
depth limits. The relay tests cover startup readiness, response ID matching,
rejected requests, timeouts, pending-request cleanup and listener reuse.
Node.js is needed only for the relay tests, not for the executable.

## Compatibility and troubleshooting

This project relies on undocumented Options+ interfaces, which future updates can
change. It cannot add Actions Ring support to an Options+ environment that lacks it.

- **Port 19222 in use:** close the program using that port, then retry.
- **NOT_READY / startup timeout:** open Options+ normally and confirm its interface
  loads. Then run ShowActionsRing again.
- **NO_RESPONSE:** the interface is not receiving an agent reply; open Options+ and
  confirm the device is connected. Do not treat a sent request as success.
- **UNSUPPORTED_INTERFACE / rejected request:** review compatibility with the
  installed Options+ version and the latest result log.

Protocol research: [Options+ 2.7 IPC changes and UI relay](https://github.com/saimanish1/logitech-ipc-protocol/blob/master/optionsplus-2.7-ipc-security.md).

This independent project is not affiliated with or endorsed by Logitech. Logitech,
Logi Options+, G HUB and Actions Ring are trademarks of their respective owners.

## License

MIT. See LICENSE.
