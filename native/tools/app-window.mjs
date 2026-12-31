// How the checks of native/tools and the page tests (native/tests/ui/fixture.js) start the app, never two at the same instant; the app's window
// minimised and restored through Win32 (ShowWindowAsync, from PowerShell), for the checks that hide the window as a user does (page-check.mjs,
// track-page-check.mjs); and the button of the app's strip read and pressed through UI Automation (pages.spec.js, track-page-check.mjs).
import { spawn, spawnSync } from 'node:child_process';
import { existsSync, readFileSync, rmSync } from 'node:fs';
import { createServer } from 'node:net';
import { tmpdir } from 'node:os';
import { basename, join } from 'node:path';

// btg_desktop_run <desktop> <exe> [arguments...] (native/platform/win/desktop_run.cpp) starts the program on the Windows desktop of that name (it
// makes one if there is none): its windows do not appear on the user's screen nor take the keyboard focus. It waits for the program and ends with
// its exit code, and does not pass its output on. The program runs in a job: killing the runner, or the end of the process that started the runner,
// ends it with everything it started (the app's WebView2). BTG_SHOW=1 starts the app itself, on the user's desktop.
const desktopRun = join(import.meta.dirname, '../build/platform/Release/btg_desktop_run.exe');
// The repository's pages, not the copy the build put beside the program: a changed page is tested without a build.
const repositoryPages = join(import.meta.dirname, '../app/ui');
export const shown = process.env.BTG_SHOW === '1';
// The WebView2 of every app startApp starts: no host name resolves but 127.0.0.1, no proxy (a system proxy set by address would carry a request past
// the resolver rules), and no SmartScreen (it looks up the navigations with Microsoft; on a new profile it also holds the port and the folder about
// 6.5 s after the app's start, fixture.js). shortcut: a caller's own --disable-features would stand beside this one (Chromium takes one of the two),
// upgrade: merge the lists when a caller needs one
const NO_NETWORK = '--host-resolver-rules="EXCLUDE 127.0.0.1, MAP * ~NOTFOUND" --no-proxy-server --disable-features=msSmartScreenProtection';

// Apps spawned through the runner within about 100 ms of each other now and then stand with their WebView2 running and no page at all (Task 33g:
// a probe that starts four apps a round through startApp, each on a desktop of its own; spawned at once 20 and 23 of 100 starts without a page,
// 100 ms apart 2 of 100, 300 ms apart 0 of 100; on the user's desktop never, in about 3000 starts). Why two such WebView2 block each other is not
// known. So no two spawns through the runner come closer than this, over every process on this machine: 300 ms measured safe, with a margin (with
// it, the same probe: 1 of 300; the fixture of the page tests still tries such a start once more).
export const START_GAP_MS = 500;
// The gate is a listening socket on this port of 127.0.0.1 (exclusive: not shared through a cluster's primary): one process at a time can hold it,
// and the system frees it when that process ends, also when it is killed, so no lock is left over to be taken over. Its holder spawns and keeps
// it START_GAP_MS longer; a connection to it is closed at once. The port lies far from the debug ports of the checks in native/tools (9333 to
// 9337), of the page tests (9440 + the worker's index, or a later hundred up to 9943) and of the start probe (9350 to 9353), and below Windows'
// dynamic ports (49152 on).
// shortcut: a fixed port: another program that listens on it holds up every start for GATE_WAIT_MS and then fails it (the error names the port),
// upgrade: when that happens, the port from a variable. shortcut: the gate is not first come, first served (every waiter tries again each 20 ms,
// and a newcomer may win); a start of the page tests waited at most 1.7 s (four workers; 158 of 377 starts waited), upgrade: when more processes
// than these start apps at once and a wait comes near GATE_WAIT_MS.
export const GATE_PORT = 39417;
const GATE_WAIT_MS = 10_000;

/** Runs `spawnApp` once no other caller of passGate on this machine has run its own within START_GAP_MS, and gives what it gives. */
export async function passGate(spawnApp) {
  const until = Date.now() + GATE_WAIT_MS;
  const take = () => new Promise((resolve, reject) => {
    const server = createServer((stray) => stray.destroy()).once('error', (e) => (e.code === 'EADDRINUSE' ? resolve(null) : reject(e)));
    server.listen({ port: GATE_PORT, host: '127.0.0.1', exclusive: true }, () => resolve(server));
  });
  let gate;
  while (!(gate = await take())) {
    if (Date.now() > until) throw new Error(`startApp: the port ${GATE_PORT} of its gate stayed taken for ${GATE_WAIT_MS / 1000} s: by another program?`);
    await new Promise((r) => setTimeout(r, 20));
  }
  try {
    return spawnApp();
  } finally {
    // by the clock from here: a timer counts from the start of the event loop's turn, which may lie before the spawn
    const free = Date.now() + START_GAP_MS;
    const release = () => (Date.now() < free ? setTimeout(release, free - Date.now()) : gate.close());
    release();
  }
}

/** Starts the app `exe` as spawn(exe, [], options) does, through the runner on the desktop `desktop` (one per debug port: no two apps share one),
 *  START_GAP_MS after any other start through the runner on this machine, or itself with BTG_SHOW=1 (at once: on the user's desktop coincident
 *  starts never failed); gives the spawned child (the runner: its exit code is the app's, kill() ends the app). The app reads the repository's
 *  pages (BTG_UI_DIR), unless the environment of `options` names a folder already, or asks for none (BTG_UI_DIR empty: the pages beside the program).
 *  It never starts the system's browser (BTG_NO_BROWSER, always: a browser of a test would show on the user's screen): an external link gives the
 *  page the event `external` instead (native/PROTOKOLL.md section 7). It never opens the save dialog (a dialog on a desktop nobody sees would wait
 *  for ever): BTG_SAVE_DIR, if the environment names none, is the app's storage folder (BTG_STORAGE_DIR), so a saved file lies with the caller's
 *  own files; a start without either is refused. Its WebView2 reaches no host but 127.0.0.1 (NO_NETWORK, after the caller's own arguments). */
export async function startApp(exe, desktop, options) {
  for (const file of shown ? [exe] : [exe, desktopRun]) if (!existsSync(file)) throw new Error(`no app at ${file}: build it first (native/build.ps1)`);
  const env = { BTG_UI_DIR: repositoryPages, ...(options.env ?? process.env), BTG_NO_BROWSER: '1' };
  env.WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS = `${env.WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS ?? ''} ${NO_NETWORK}`.trim();
  env.BTG_SAVE_DIR ||= env.BTG_STORAGE_DIR;
  if (!env.BTG_SAVE_DIR) throw new Error('startApp: no BTG_STORAGE_DIR, so no folder of its own for BTG_SAVE_DIR');
  options = { ...options, env };
  // windowsHide: the runner is a console program, and a parent without a console (an IDE's test runner) would get a console window of it on the
  // user's screen per start; not for the app itself (BTG_SHOW=1), whose first window would then be hidden
  return shown ? spawn(exe, [], options) : passGate(() => spawn(desktopRun, [desktop, exe], { ...options, windowsHide: true }));
}

const powershell = join(process.env.SystemRoot, 'System32/WindowsPowerShell/v1.0/powershell.exe');

// Runs the PowerShell `script` where the app's window is (on a desktop of its own through the runner: a process on another desktop does not find
// it), with $window set to the app's window: the visible top-level window of a JUCE class (JUCE_...) that the app's process owns. Not the process's
// MainWindowHandle: on a desktop of its own that was seen to be the input indicator's overlay (UAC_InputIndicatorOverlayWnd, Task 34b), which a
// minimise hides while the app's window stays as it was. Gives the script's exit code (the runner passes it on, not the output); 2: no such window.
function onAppDesktop(app, script) {
  // shortcut: the app is the runner's child of the app's file name (the runner, started without a console window, has its console host as a child
  // too), upgrade: when the runner starts more than one such program, or the app starts itself anew. shortcut: an app that has ended reads as "the
  // app has no window" (exit 2), upgrade: when a check must tell the two apart. shortcut: the window is the first visible JUCE window of the
  // process, so an open JUCE popup (a menu of the language box) could be found as "the" window (stripButton then fails loudly, showWindow would
  // minimise the popup), upgrade: when a check opens one, find the window by its class and title
  const id = shown ? app.pid : `(Get-CimInstance Win32_Process -Filter 'ParentProcessId = ${app.pid}' | Where-Object Name -eq '${basename(app.spawnargs[2])}').ProcessId`;
  const find = `Add-Type -Namespace Btg -Name User32 -MemberDefinition @"
[DllImport("user32.dll")] public static extern bool ShowWindowAsync(System.IntPtr window, int how);
[DllImport("user32.dll")] public static extern bool IsIconic(System.IntPtr window);
[DllImport("user32.dll")] public static extern bool PostMessage(System.IntPtr window, uint message, System.IntPtr w, System.IntPtr l);
public delegate bool Visit(System.IntPtr h, System.IntPtr p);
[DllImport("user32.dll")] public static extern bool EnumWindows(Visit visit, System.IntPtr p);
[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(System.IntPtr h, out uint id);
[DllImport("user32.dll")] public static extern bool IsWindowVisible(System.IntPtr h);
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassName(System.IntPtr h, System.Text.StringBuilder s, int n);
public static System.IntPtr Find(uint id, string kind) {
  System.IntPtr found = System.IntPtr.Zero;
  EnumWindows((h, p) => { uint owner; GetWindowThreadProcessId(h, out owner); var s = new System.Text.StringBuilder(256); GetClassName(h, s, 256);
    if (owner == id && IsWindowVisible(h) && s.ToString().StartsWith(kind)) { found = h; return false; } return true; }, System.IntPtr.Zero);
  return found;
}
"@
$id = ${id}
if ($id) { $window = [Btg.User32]::Find([uint32]$id, 'JUCE_') }
if (-not $window -or $window -eq [System.IntPtr]::Zero) { exit 2 }
`;
  const args = ['-NoProfile', '-NonInteractive', '-Command', find + script];
  const ran = shown ? spawnSync(powershell, args, { encoding: 'utf8', windowsHide: true }) : spawnSync(desktopRun, [app.spawnargs[1], powershell, ...args], { encoding: 'utf8', windowsHide: true });
  return { ...ran, why: `${ran.stdout}${ran.stderr}${ran.error ?? ''}`.trim() };
}

const SW = { minimise: 6, restore: 9 };
// ShowWindowAsync returns before the window changes: a minimise is confirmed in the same call (IsIconic within 2 s), so that a minimise that does nothing
// stops the check instead of letting it test a window that never hid
const CONFIRM = {
  minimise: `
for ($i = 0; $i -lt 40 -and -not ([Btg.User32]::IsIconic($window)); $i++) { Start-Sleep -Milliseconds 50 }
if (-not ([Btg.User32]::IsIconic($window))) { exit 3 }`,
  restore: '',
};
const FAILED = { 2: 'the app has no window of its own (a visible top-level JUCE window)', 3: 'the window is not minimised' };

/** Shows the window of the app that `app` (the child startApp gave) runs minimised or restored; throws when the app has no window of its own, or
 *  when a minimise leaves it not minimised. */
export function showWindow(app, how) {
  const ran = onAppDesktop(app, `[Btg.User32]::ShowWindowAsync($window, ${SW[how]}) | Out-Null${CONFIRM[how]}`);
  if (ran.status !== 0) throw new Error(`the app's window could not be ${how}d: ${FAILED[ran.status] ?? `exit code ${ran.status}`} ${ran.why}`.trim());
}

/** Asks the app to end as its close button does (WM_CLOSE): it writes its settings, which kill() leaves out. */
export function closeWindow(app) {
  const ran = onAppDesktop(app, '[Btg.User32]::PostMessage($window, 16, [System.IntPtr]::Zero, [System.IntPtr]::Zero) | Out-Null');
  if (ran.status !== 0) throw new Error(`the app's window could not be closed: ${FAILED[ran.status] ?? `exit code ${ran.status}`} ${ran.why}`.trim());
}

/** Whether a key the user presses in the app's window reaches the page: the keyboard focus of the window's thread is in the browser, not in JUCE's own window. */
export function hasKeyboard(app) {
  const ran = onAppDesktop(app, `Add-Type -Namespace Btg -Name Focus -MemberDefinition @"
[StructLayout(LayoutKind.Sequential)] public struct Info { public int size, flags; public System.IntPtr active, focus, capture, menu, move, caret; public int l, t, r, b; }
[DllImport("user32.dll")] public static extern bool GetGUIThreadInfo(uint thread, ref Info info);
public static System.IntPtr Of(uint thread) { var i = new Info(); i.size = Marshal.SizeOf(i); GetGUIThreadInfo(thread, ref i); return i.focus; }
"@
$owner = [uint32]0
$focus = [Btg.Focus]::Of([Btg.User32]::GetWindowThreadProcessId($window, [ref]$owner))
$name = New-Object System.Text.StringBuilder 256
[Btg.User32]::GetClassName($focus, $name, 256) | Out-Null
Write-Output "focus: $name"
if ("$name" -notlike 'Chrome*') { exit 4 }`);
  if (ran.status !== 0 && ran.status !== 4) throw new Error(`the keyboard focus could not be read: ${FAILED[ran.status] ?? `exit code ${ran.status}`} ${ran.why}`.trim());
  return ran.status === 0;
}

/** Where the content of the app's window lies on the screen, and what the screen it lies on leaves free of bars (the taskbar and others):
 *  { content, free }, each [left, top, right, bottom] in the screen's pixels. */
export function windowArea(app) {
  const ran = onAppDesktop(app, `Add-Type -Namespace Btg -Name Area -MemberDefinition @"
[StructLayout(LayoutKind.Sequential)] public struct Rect { public int l, t, r, b; public override string ToString() { return "[" + l + "," + t + "," + r + "," + b + "]"; } }
[StructLayout(LayoutKind.Sequential)] public struct Monitor { public int size; public Rect all, free; public int flags; }
[DllImport("user32.dll")] public static extern System.IntPtr SetThreadDpiAwarenessContext(System.IntPtr context);
[DllImport("user32.dll")] public static extern bool GetClientRect(System.IntPtr h, out Rect r);
[DllImport("user32.dll")] public static extern int MapWindowPoints(System.IntPtr from, System.IntPtr to, ref Rect r, uint points);
[DllImport("user32.dll")] public static extern System.IntPtr MonitorFromWindow(System.IntPtr h, uint how);
[DllImport("user32.dll")] public static extern bool GetMonitorInfo(System.IntPtr monitor, ref Monitor m);
public static string Of(System.IntPtr h) {
  SetThreadDpiAwarenessContext((System.IntPtr)(-4));
  Rect r; GetClientRect(h, out r); MapWindowPoints(h, System.IntPtr.Zero, ref r, 2);
  var m = new Monitor(); m.size = Marshal.SizeOf(m); GetMonitorInfo(MonitorFromWindow(h, 2), ref m);
  return r + " " + m.free;
}
"@
Write-Output ([Btg.Area]::Of($window))`);
  const found = /(\[.*\]) (\[.*\])/.exec(ran.stdout);
  if (ran.status !== 0 || !found) throw new Error(`the place of the app's window could not be read: ${FAILED[ran.status] ?? `exit code ${ran.status}`} ${ran.why}`.trim());
  return { content: JSON.parse(found[1]), free: JSON.parse(found[2]) };
}

/** Presses the button `index` (from 0, as the app names them) of the message box the app shows, Windows' own; waits up to 5 s for the box. */
export function answerBox(app, index) {
  const FIRST_ID = 0x100; // JUCE's id of a box's first button (juce_NativeMessageBox_windows.cpp, buttonIdOffset); 1126: TDM_CLICK_BUTTON
  const ran = onAppDesktop(app, `for ($i = 0; $i -lt 50; $i++) {
  Start-Sleep -Milliseconds 100
  $box = [Btg.User32]::Find([uint32]$id, '#32770')
  if ($box -ne [System.IntPtr]::Zero) { [Btg.User32]::PostMessage($box, 1126, [System.IntPtr]${FIRST_ID + index}, [System.IntPtr]::Zero) | Out-Null; exit 0 }
}
exit 5`);
  if (ran.status !== 0) throw new Error(`the app's message box could not be answered: ${{ ...FAILED, 5: 'it shows none' }[ran.status] ?? `exit code ${ran.status}`} ${ran.why}`.trim());
}

let reads = 0;
/** The texts of the two buttons of the app's strip (the JUCE buttons before the language box; each leads to a page that does not show, in the order
 *  generator, own track, audition), read through UI Automation in the app's window (about 0.5 s a read), as an array of two. With `press`, the text of
 *  one of them, that button is pressed after the read, as a click does (UI Automation's Invoke); `null` presses nothing, anything else throws. Throws
 *  too when the window or the buttons are not found, or none has the text `press`. */
export function stripButton(app, press = null) {
  if (press !== null && typeof press !== 'string') throw new TypeError(`stripButton: press is a button's text or null, not ${JSON.stringify(press)}`);
  if (typeof press === 'string') { // by its text: read first (the script's text stays free of the page names' umlauts)
    const index = stripButton(app).indexOf(press);
    if (index < 0) throw new Error(`the strip has no button ${JSON.stringify(press)}`);
    return pressStrip(app, index).buttons;
  }
  return pressStrip(app, null).buttons;
}

/** The strip's text after the language box ("Takt …" or "Sekunde …", the device, the response, the load; or an error), as stripButton reads. */
export const stripText = (app) => pressStrip(app, null).text;

// reads the two buttons' texts and the text after the language box ({ buttons, text }); with `index` (0 or 1) presses that button after the read.
// shortcut: the strip's parts are found by their place beside the language box (its two previous siblings, its next one), upgrade: when the strip
// gets more parts, give each an accessible name of its own and find it by that
function pressStrip(app, index) {
  // the runner passes no output on: the texts come through a file
  const file = join(tmpdir(), `btg-strip-${process.pid}-${++reads}.txt`);
  try {
    const ran = onAppDesktop(app, `Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
$A = [System.Windows.Automation.AutomationElement]
$walker = [System.Windows.Automation.TreeWalker]::ControlViewWalker
$box = $A::FromHandle($window).FindFirst([System.Windows.Automation.TreeScope]::Children, (New-Object System.Windows.Automation.PropertyCondition($A::NameProperty, 'Sprache / Language')))
if ($box) { $second = $walker.GetPreviousSibling($box) }
if ($second) { $first = $walker.GetPreviousSibling($second) }
$buttons = @($first, $second)
foreach ($b in $buttons) { if (-not $b -or $b.Current.ControlType -ne [System.Windows.Automation.ControlType]::Button) { exit 4 } }
$text = $walker.GetNextSibling($box)
[System.IO.File]::WriteAllText('${file.replace(/'/g, "''")}', (($buttons | ForEach-Object { $_.Current.Name }) -join '|') + [char]10 + $(if ($text) { $text.Current.Name } else { '' }))
${index === null ? '' : `$buttons[${index}].GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()`}`);
    if (ran.status !== 0) throw new Error(`the strip's buttons could not be read: ${{ ...FAILED, 4: 'no two buttons before the language box' }[ran.status] ?? `exit code ${ran.status}`} ${ran.why}`.trim());
    const [buttons, text] = readFileSync(file, 'utf8').split('\n');
    return { buttons: buttons.split('|'), text };
  } finally {
    rmSync(file, { force: true });
  }
}
