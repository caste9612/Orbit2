using System;
// A shell of make-believe: it answers with invented lines and starts nothing, whatever is written in it.
static class P {
    static void Main() {
        Console.OutputEncoding = System.Text.Encoding.UTF8;
        Console.CancelKeyPress += (s, e) => { e.Cancel = true; };
        for (;;) {
            Console.Write("\x1b[33m\u25c9\x1b[0m ");
            string l = Console.ReadLine();
            if (l == null) { System.Threading.Thread.Sleep(50); continue; }
            int n = l.Length % 7 == 3 ? 400 : l.Length % 5;
            for (int i = 0; i < n; ++i) Console.WriteLine("\x1b[3" + (i % 8) + "mriga " + i + "\x1b[0m src/uno.cpp:" + (i % 40 + 1) + " " + l);
        }
    }
}
