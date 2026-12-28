# For the tests of what a browser draws in the window (e2e.ps1 -Round html): the colour of a point as the system composes it, and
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
    public static bool ClickPage(IntPtr h, int x, int y, bool right) { IntPtr p = Page(h, ref x, ref y); if (p == IntPtr.Zero) return false; Press(p, x, y, right ? 0x204u : 0x201u, right ? 2u : 1u); return true; }
    public static void WheelPage(IntPtr h, int x, int y, int notches) {
        Place s; s.x = x; s.y = y; ClientToScreen(h, ref s); IntPtr p = Page(h, ref x, ref y); PostMessage(p, 0x20A, (IntPtr)((notches * 120) << 16), At(s.x, s.y));
    }
    public static void KeyPage(IntPtr h, int code) { // after a click in the page. The keyboard is in another window of the browser than the mouse
        IntPtr p = Inside(h, "Chrome_WidgetWin_1"); long scan = (long)MapVirtualKey((uint)code, 0) << 16;
        PostMessage(p, 0x100, (IntPtr)code, (IntPtr)(1 | scan)); PostMessage(p, 0x101, (IntPtr)code, (IntPtr)(int)(0xC0000001 | scan));
    }
}
'@
