# ShowActionsRing

**Use the built-in Logi Options+ shortcut to open Actions Ring.** You can press
the shortcut on your keyboard or assign it to a mouse button in Logitech G HUB.
You can skip downloading and running `ShowActionsRing.exe`.

If your mouse button currently launches the EXE, replace its **Launch Application**
assignment with the macro in [Step 2](#2-assign-the-shortcut-to-a-mouse-button-in-g-hub).
This lets you use the ring with the Options+ settings window closed.

## 1. Set the shortcut in Logi Options+

You need a compatible device with Actions Ring available in Options+. Logitech
documents keyboard shortcuts in the [Options+ 3.0 release notes for Windows](https://support.logi.com/hc/en-001/articles/45117980225687-Logi-Options).

1. Open **Logi Options+**. Click the **Actions Ring** icon (the circle of dots)
   near the top right of the home screen.

   ![Actions Ring icon beside the profile picture in Logi Options+](docs/images/options-actions-ring.png)

2. Select **Settings** in the left sidebar. Click **Keyboard shortcut** and
   press a key combination you don't already use. Include at least one modifier
   and one other key. The example here uses **Ctrl + Shift + Alt + F11**.

   ![Actions Ring settings with Ctrl + Shift + Alt + F11 in the Keyboard shortcut field](docs/images/options-keyboard-shortcut.png)

3. Close the Options+ window and press the shortcut in another app. The ring
   should open at your cursor. Press **Esc** to dismiss it.

If you only need keyboard access, you're done. For more controls, see
[Logitech's Actions Ring guide](https://support.logi.com/hc/en-us/articles/17844647906967-Logi-Options-Actions-Ring).

## 2. Assign the shortcut to a mouse button in G HUB

The screenshots use a **G502 X LIGHTSPEED** and button **G5**. Choose the
mouse, profile and button you want to use.

1. Open **Logitech G HUB**, select your mouse and check the active profile at
   the top. Go to **Assignments → Macros → Create New Macro**.

   ![Create New Macro highlighted in the G HUB Assignments panel](docs/images/ghub-create-macro.png)

2. Name the macro `ring` and press **Enter**.

   ![G HUB macro name set to ring](docs/images/ghub-macro-name.png)

3. Choose **No Repeat** so each button press sends the shortcut once.

   ![No Repeat selected as the macro type](docs/images/ghub-no-repeat.png)

4. Click **Start Now → Record Keystrokes**. Hold the modifiers, tap **F11**
   and release the modifiers. If you chose a different shortcut in Options+,
   record that exact combination. Click **Stop Recording**, then **Save**.

   ![Recorded macro showing the press and release of Ctrl, Alt, Shift and F11](docs/images/ghub-record-shortcut.png)

5. Drag `ring` from the macro list onto the mouse button. If you used
   ShowActionsRing before, drop it on the button that launched the EXE.

   ![The ring macro assigned to G5 on the G502 X LIGHTSPEED](docs/images/ghub-assign-button.png)

**Test the button.** Keep G HUB and the Options+ background agent running.
Close the settings windows and press the mouse button once. Actions Ring
should appear at the cursor.

## Troubleshooting

- **The keyboard shortcut doesn't work.** Check the shortcut in Options+ and
  try a combination that another app doesn't use. If the field is missing,
  update Options+ and check that your device supports Actions Ring.
- **The keyboard works but the mouse doesn't.** Check the active G HUB profile
  in the app where you're testing. Confirm the button shows `ring` and the
  macro sends the same keys you set in Options+. See [Logitech's G HUB macro guide](https://support.logi.com/hc/en-ca/articles/4461144061975-What-is-G-HUB-and-how-do-I-set-up-customize-and-troubleshoot-my-Logitech-G-devices).
- **The Options+ window keeps opening.** Check for an old **Launch Application**
  assignment in each profile you use. If the old EXE started Options+ in
  debugging mode, fully quit the Options+ interface once and reopen it normally.

<details>
<summary>Legacy Windows utility and developer instructions</summary>

The original ShowActionsRing utility used the Options+ interface to request
the ring. The legacy relay can restart that interface and enable a local
debugging endpoint on `127.0.0.1:19222`, giving other local programs control
of the interface while it runs. The built-in shortcut works without this relay.

### Building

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

### Tests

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

</details>

## License

[MIT](LICENSE). This independent project is not affiliated with or endorsed by Logitech.
