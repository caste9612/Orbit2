# For the tests of what a browser draws in the window (e2e.ps1 -Round html, touches): the colour of a point as the system composes it, and
# the mouse, by messages to that window only. The window is off the screen, and the real pointer and keyboard are never touched.
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class OnWindow {
    delegate bool Each(IntPtr h, IntPtr l);
    struct Box { public int l, t, r, b; }
    struct Place { public int x, y; }
    [DllImport("user32.dll")] static extern bool EnumWindows(Each e, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h, Each e, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out Box r);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out Box r);
    [DllImport("user32.dll")] static extern bool ScreenToClient(IntPtr h, ref Place p);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref Place p);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int w, int hh, uint f);
    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code, uint how);
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool on);
    [DllImport("user32.dll")] static extern bool GetKeyboardState(byte[] keys);
    [DllImport("user32.dll")] static extern bool SetKeyboardState(byte[] keys);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
    [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
    [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr v);
    [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleBitmap(IntPtr dc, int w, int h);
    [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
    [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern uint GetPixel(IntPtr dc, int x, int y);
    static OnWindow() { SetProcessDpiAwarenessContext((IntPtr)(-4)); }

    public static IntPtr Of(int process) { // its largest one that is shown
        IntPtr best = IntPtr.Zero; long most = 0;
        EnumWindows((h, l) => { uint p; Box r; GetWindowThreadProcessId(h, out p);
            if (p == process && IsWindowVisible(h) && GetWindowRect(h, out r)) { long a = (long)(r.r - r.l) * (r.b - r.t); if (a > most) { most = a; best = h; } }
            return true; }, IntPtr.Zero);
        return best;
    }
    // To a place of its own: the browser gives the wheel to the window that is at that point, and all those of the tests are at one.
    public static void Apart(IntPtr h, int x, int y) { SetWindowPos(h, IntPtr.Zero, x, y, 0, 0, 0x0001 | 0x0004 | 0x0010); }
    public static string Colour(IntPtr h, int x, int y) { // x, y: of its client area. "rrggbb"
        Box all; GetWindowRect(h, out all);
        Place p; p.x = x; p.y = y; ClientToScreen(h, ref p);
        IntPtr screen = GetDC(IntPtr.Zero), dc = CreateCompatibleDC(screen), map = CreateCompatibleBitmap(screen, all.r - all.l, all.b - all.t), old = SelectObject(dc, map);
        PrintWindow(h, dc, 2);
        uint c = GetPixel(dc, p.x - all.l, p.y - all.t);
        SelectObject(dc, old); DeleteObject(map); DeleteDC(dc); ReleaseDC(IntPtr.Zero, screen);
        return string.Format("{0:x2}{1:x2}{2:x2}", c & 255, (c >> 8) & 255, (c >> 16) & 255);
    }
    static IntPtr At(int x, int y) { return (IntPtr)((y << 16) | (x & 0xFFFF)); }
    static IntPtr Inside(IntPtr h, string kind) {
        IntPtr found = IntPtr.Zero;
        EnumChildWindows(h, (c, l) => { var name = new StringBuilder(80); GetClassName(c, name, 80); if (name.ToString() == kind) found = c; return true; }, IntPtr.Zero);
        return found;
    }
    static IntPtr Page(IntPtr h, ref int x, ref int y) { // the browser's own window, and the point in it
        IntPtr page = Inside(h, "Chrome_RenderWidgetHostHWND");
        Place p; p.x = x; p.y = y; ClientToScreen(h, ref p); ScreenToClient(page, ref p); x = p.x; y = p.y;
        return page;
    }
    static void Press(IntPtr h, int x, int y, uint down, uint held) {
        PostMessage(h, 0x200, IntPtr.Zero, At(x, y)); PostMessage(h, down, (IntPtr)held, At(x, y)); PostMessage(h, down + 1, IntPtr.Zero, At(x, y));
    }
    public static void Click(IntPtr h, int x, int y) { Press(h, x, y, 0x201, 1); }
    public static void ClickScreen(IntPtr h, int x, int y, bool right) { Place p; p.x = x; p.y = y; ScreenToClient(h, ref p); Press(h, p.x, p.y, right ? 0x204u : 0x201u, right ? 2u : 1u); }
    public static bool ClickPage(IntPtr h, int x, int y, bool right) { IntPtr p = Page(h, ref x, ref y); if (p == IntPtr.Zero) return false; Press(p, x, y, right ? 0x204u : 0x201u, right ? 2u : 1u); return true; }
    public static void OverPage(IntPtr h, int x, int y) { IntPtr p = Page(h, ref x, ref y); PostMessage(p, 0x200, IntPtr.Zero, At(x, y)); }
    public static void CtrlKeyPage(IntPtr h, int code) { // Ctrl is held for the threads of that window only, and not at the keyboard
        uint p, page = GetWindowThreadProcessId(Inside(h, "Chrome_WidgetWin_1"), out p), me = GetCurrentThreadId(); var keys = new byte[256];
        AttachThreadInput(me, page, true); GetKeyboardState(keys); keys[0x11] = keys[0xA2] = 0x80; SetKeyboardState(keys);
        KeyPage(h, code); System.Threading.Thread.Sleep(250);
        keys[0x11] = keys[0xA2] = 0; SetKeyboardState(keys); AttachThreadInput(me, page, false);
    }
    public static void DoublePage(IntPtr h, int x, int y) { IntPtr p = Page(h, ref x, ref y); Press(p, x, y, 0x201, 1); PostMessage(p, 0x203, (IntPtr)1, At(x, y)); PostMessage(p, 0x202, IntPtr.Zero, At(x, y)); }
    public static void TypePage(IntPtr h, string text) { // not right after a key: the letters that are already waiting then, the browser takes for that key's
        System.Threading.Thread.Sleep(200); IntPtr p = Inside(h, "Chrome_WidgetWin_1"); foreach (char c in text) PostMessage(p, 0x102, (IntPtr)c, (IntPtr)1); }
    public static void WheelPage(IntPtr h, int x, int y, int notches) {
        Place s; s.x = x; s.y = y; ClientToScreen(h, ref s); IntPtr p = Page(h, ref x, ref y); PostMessage(p, 0x20A, (IntPtr)((notches * 120) << 16), At(s.x, s.y));
    }
    public static void Key(IntPtr h, int code, int with) { // in the window itself, with another key held for its threads only, and not at the keyboard
        uint p, page = GetWindowThreadProcessId(h, out p), me = GetCurrentThreadId(); var keys = new byte[256]; long scan = (long)MapVirtualKey((uint)code, 0) << 16;
        AttachThreadInput(me, page, true); GetKeyboardState(keys); keys[with] = 0x80; SetKeyboardState(keys);
        PostMessage(h, 0x100, (IntPtr)code, (IntPtr)(1 | scan)); PostMessage(h, 0x101, (IntPtr)code, (IntPtr)(int)(0xC0000001 | scan)); System.Threading.Thread.Sleep(200);
        keys[with] = 0; SetKeyboardState(keys); AttachThreadInput(me, page, false);
    }
    public static void KeyPage(IntPtr h, int code) { // after a click in the page. The keyboard is in another window of the browser than the mouse
        IntPtr p = Inside(h, "Chrome_WidgetWin_1"); long scan = (long)MapVirtualKey((uint)code, 0) << 16;
        PostMessage(p, 0x100, (IntPtr)code, (IntPtr)(1 | scan)); PostMessage(p, 0x101, (IntPtr)code, (IntPtr)(int)(0xC0000001 | scan));
    }
}
'@

# Orbit 2 with those files open beside, the first in front; then the functions below are about $p, its $window, and the point $x, $y.
function OpenPages([string[]]$files, [string]$instance) {
    "repo $work\Misure`nbeside 500 open`n$(($files | ForEach-Object { "file $_`n" }) -join '')sheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $start = [Diagnostics.ProcessStartInfo]::new($exe)
    foreach ($a in '--background', '--size', '1200x700', '--scale', '1', '--claude', $fake, '--data', "$work\data", '--crash-dir', "$work\crash", '--instance', $instance) { $start.ArgumentList.Add($a) }
    $start.UseShellExecute = $false
    $start.Environment['CLAUDE_CONFIG_DIR'] = "$work\config"
    [Diagnostics.Process]::Start($start)
}
$window = [IntPtr]::Zero
$x = 500; $y = 200 # in the page, near its top
function Sees([string]$colour, [double]$seconds = 6, [int]$atY = $y) { # a point of the page becomes of that colour
    $until = [DateTime]::Now.AddSeconds($seconds)
    do {
        if ($script:window -eq [IntPtr]::Zero -and ($script:window = [OnWindow]::Of($p.Id)) -ne [IntPtr]::Zero) { [OnWindow]::Apart($script:window, $apart, $apart) }
        if ($script:window -ne [IntPtr]::Zero -and ($script:seen = [OnWindow]::Colour($script:window, $x, $atY)) -eq $colour) { return $true }
        Start-Sleep -Milliseconds 60
    } while ([DateTime]::Now -lt $until -and -not $p.HasExited)
    $false
}
function Tree { (& "$root\celere.ps1" access tree -ProcessId $p.Id 6>$null | Out-String) -replace '\x1b\[[0-9;]*m', '' }
function Reads([string]$what, [double]$seconds = 5) { # the window says it, soon
    $until = [DateTime]::Now.AddSeconds($seconds)
    do { if (($script:last = Tree) -match $what) { return $true }; Start-Sleep -Milliseconds 100 } while ([DateTime]::Now -lt $until)
    $false
}
function Holds([string]$file, [string]$what, [double]$seconds = 6) { # a file has it, soon
    $until = [DateTime]::Now.AddSeconds($seconds)
    do {
        try { if ((Test-Path $file) -and [IO.File]::ReadAllText((Get-Item $file)[0].FullName).Contains($what)) { return $true } } catch [IO.IOException], [Management.Automation.ItemNotFoundException] {} # somebody is writing it, just now: while a file is replaced, for an instant it is not there
        Start-Sleep -Milliseconds 100
    } while ([DateTime]::Now -lt $until)
    $false
}
function PressOn([string]$what, [string]$node, [string]$value = '') { & "$root\celere.ps1" access do $what $node $value -ProcessId $p.Id *>&1 | Out-Null }
function EndsWell { # and no browser is left
    [void]$p.CloseMainWindow()
    Check 'it ends well' ($p.WaitForExit(8000) -and $p.ExitCode -eq 0)
    if (-not $p.HasExited) { $p.Kill() }
    $until = [DateTime]::Now.AddSeconds(5) # its processes end one after the other, later when the machine is busy
    do {
        Start-Sleep -Milliseconds 200
        $left = @(Get-CimInstance Win32_Process -Filter "Name='msedgewebview2.exe'" | Where-Object { $_.CommandLine -like "*$Config-$Round*" })
    } while ($left.Count -and [DateTime]::Now -lt $until)
    Check 'and leaves no browser behind' (-not $left.Count)
}
# On the row whose line in the tree matches, with the mouse: for what a client of automation has no word for.
function ClickRow([string]$like, [bool]$right = $false) {
    if (-not (Reads $like)) { return $false } # (a tree read while a widget goes away ends there: it is read again)
    $line = @($script:last -split "`n" | Where-Object { $_ -match $like })[0]
    if ("$line" -notmatch '\((-?\d+),(-?\d+) (\d+)x(\d+)\)') { return $false }
    [OnWindow]::ClickScreen($script:window, [int]$Matches[1] + [int]$Matches[3] / 2, [int]$Matches[2] + [int]$Matches[4] / 2, $right)
    $true
}
