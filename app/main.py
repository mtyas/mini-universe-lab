# SPDX-License-Identifier: MIT
"""Mini Universe Librarian: choose a firmware, read its manual and cheat sheet, install it, go back to a backup.
The window runs as the normal user. Only the short flashing job runs with administrator rights, in a second process."""
import json, os, queue, shutil, subprocess, sys, tempfile, threading, webbrowser
from pathlib import Path
HERE = Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent.parent)); FROZEN = getattr(sys, "frozen", False)
if not FROZEN: sys.path.insert(0, str(HERE / "firmware"))
import jobs, links, pedal as P, shelf
VERSION = "1.0"; WIN, MAC = links.WIN, links.MAC; PAGE = "https://github.com/mtyas/mini-universe-lab"
def data_dir():
    if WIN: return Path(os.environ.get("LOCALAPPDATA", Path.home())) / "MiniUniverseLibrarian"
    return Path.home() / ("Library/Application Support/MiniUniverseLibrarian" if MAC else ".local/share/mini-universe-librarian")
BACKUPS = Path.home() / "Mini Universe backups"

# ---------- the second process ----------
def command(job): return ([sys.executable] if FROZEN else [sys.executable, str(Path(__file__).resolve())]) + ["--helper", str(job)]
def clean_env():
    e = dict(os.environ)                                            # a packed app changes these for itself; other programs need the real ones
    for k in ("LD_LIBRARY_PATH", "DYLD_LIBRARY_PATH"):
        if k + "_ORIG" in e: e[k] = e[k + "_ORIG"]
        elif FROZEN: e.pop(k, None)
    return e
def elevated(job):
    """Run the helper with administrator rights and wait. Returns None, or why it could not start."""
    c = command(job)
    if WIN:
        import ctypes; from ctypes import wintypes as W
        class Info(ctypes.Structure): _fields_ = [("cb", W.DWORD), ("mask", W.ULONG), ("hwnd", W.HWND), ("verb", W.LPCWSTR), ("file", W.LPCWSTR), ("args", W.LPCWSTR), ("dir", W.LPCWSTR), ("show", ctypes.c_int),
            ("inst", W.HINSTANCE), ("idl", ctypes.c_void_p), ("cls", W.LPCWSTR), ("key", W.HKEY), ("hot", W.DWORD), ("icon", W.HANDLE), ("proc", W.HANDLE)]
        i = Info(); i.cb, i.mask, i.verb, i.file, i.args = ctypes.sizeof(i), 0x40, "runas", c[0], subprocess.list2cmdline(c[1:])
        if not ctypes.WinDLL("shell32", use_last_error=True).ShellExecuteExW(ctypes.byref(i)): return "Administrator rights were not given. Nothing was changed."
        k = ctypes.WinDLL("kernel32"); k.WaitForSingleObject.argtypes = [W.HANDLE, W.DWORD]; k.CloseHandle.argtypes = [W.HANDLE]; k.WaitForSingleObject(i.proc, 0xFFFFFFFF); k.CloseHandle(i.proc); return None
    if MAC:
        import shlex
        text = " ".join(shlex.quote(x) for x in c).replace("\\", "\\\\").replace('"', '\\"')
        r = subprocess.run(["osascript", "-e", f'do shell script "{text}" with administrator privileges with prompt "Mini Universe Librarian needs access to the pedal."'], capture_output=True, text=True, env=clean_env())
        return "Administrator rights were not given. Nothing was changed." if "-128" in r.stderr else None
    if os.geteuid() == 0: subprocess.run(c); return None
    if not shutil.which("pkexec"): return "pkexec is missing. Install polkit, or start this app with sudo."
    r = subprocess.run(["pkexec"] + c, env=clean_env()).returncode
    return "Administrator rights were not given. Nothing was changed." if r in (126, 127) else None

def app(shot=None):
    import tkinter as tk; from tkinter import ttk, filedialog, messagebox
    BG, PANEL, INK, SOFT, HOT, LINE = "#14161c", "#1d2029", "#eceef4", "#9aa1b2", "#ffb454", "#2d3240"
    if WIN:
        import ctypes
        try: ctypes.windll.shcore.SetProcessDpiAwareness(1)
        except OSError: pass
    r = tk.Tk(); r.title("Mini Universe Librarian"); r.configure(bg=BG); k = max(1.0, r.winfo_fpixels("1i") / 96) if not MAC else 1.0
    r.geometry(f"{int(980 * k)}x{int(680 * k)}"); r.minsize(int(820 * k), int(560 * k)); FF = "Segoe UI" if WIN else "Helvetica Neue" if MAC else "DejaVu Sans"
    pt = 13 if MAC else 10; f = lambda d=0, b="normal": (FF, pt + d, b)
    st = ttk.Style(); st.theme_use("clam")
    st.configure(".", bordercolor=LINE, lightcolor=LINE, darkcolor=LINE, troughcolor=PANEL, arrowcolor=SOFT); st.configure("TScrollbar", background=LINE); st.map("TScrollbar", background=[("disabled", PANEL), ("active", "#3d4456")])
    st.configure("TFrame", background=BG); st.configure("TLabel", background=BG, foreground=INK, font=f())
    st.configure("TButton", background=PANEL, foreground=INK, font=f(), borderwidth=0, padding=(int(12 * k), int(6 * k)), focuscolor=HOT); st.map("TButton", background=[("disabled", BG), ("active", LINE)], foreground=[("disabled", "#5b6170")])
    st.configure("Go.TButton", background=HOT, foreground="#1a1200", font=f(1, "bold")); st.map("Go.TButton", background=[("disabled", LINE), ("active", "#ffc67a")], foreground=[("disabled", SOFT)])
    st.configure("TNotebook", background=BG, borderwidth=0); st.configure("TNotebook.Tab", background=BG, foreground=SOFT, font=f(), padding=(int(14 * k), int(6 * k)), borderwidth=0); st.map("TNotebook.Tab", background=[("selected", PANEL)], foreground=[("selected", INK)])
    st.configure("Treeview", background=PANEL, fieldbackground=PANEL, foreground=INK, font=f(), rowheight=int(30 * k), borderwidth=0); st.map("Treeview", background=[("selected", HOT)], foreground=[("selected", "#1a1200")])
    st.configure("Horizontal.TProgressbar", background=HOT, troughcolor=LINE, borderwidth=0)
    own = data_dir(); sh = shelf.Shelf(HERE / "library", own / "library", BACKUPS); q = queue.Queue(); S = {"state": "?", "busy": False, "pic": None, "row": {}}

    top = ttk.Frame(r); top.pack(fill="x", padx=18, pady=(14, 8)); ttk.Label(top, text="Mini Universe Librarian", font=f(7, "bold")).pack(side="left")
    pedal = ttk.Label(top, text="Looking for the pedal", foreground=SOFT); pedal.pack(side="right")
    foot = ttk.Frame(r); foot.pack(side="bottom", fill="x", padx=18, pady=(8, 14))
    note = ttk.Label(foot, text="", foreground=SOFT, wraplength=int(560 * k), justify="left"); note.pack(side="left", fill="x", expand=True)
    go = ttk.Button(foot, text="Install on the pedal", style="Go.TButton"); go.pack(side="right"); bk = ttk.Button(foot, text="Back up only"); bk.pack(side="right", padx=8)
    bar = ttk.Progressbar(r, maximum=1.0); bar.pack(side="bottom", fill="x", padx=18)
    mid = ttk.Frame(r); mid.pack(fill="both", expand=True, padx=18)
    left = ttk.Frame(mid, width=int(290 * k)); left.pack(side="left", fill="y", padx=(0, 14)); left.pack_propagate(False)
    btn = ttk.Frame(left); btn.pack(side="bottom", fill="x", pady=(8, 0))
    tree = ttk.Treeview(left, show="tree", selectmode="browse"); tree.pack(fill="both", expand=True)
    tabs = ttk.Notebook(mid); tabs.pack(side="left", fill="both", expand=True)
    def page(name):
        fr = tk.Frame(tabs, bg=PANEL); tabs.add(fr, text=name); return fr
    pm, pc = page("Manual"), page("Cheat sheet")
    sb = ttk.Scrollbar(pm); sb.pack(side="right", fill="y")
    man = tk.Text(pm, wrap="word", bg=PANEL, fg=INK, bd=0, padx=20, pady=14, font=f(1), spacing1=2, spacing3=3, highlightthickness=0, yscrollcommand=sb.set, cursor="arrow"); man.pack(fill="both", expand=True); sb.configure(command=man.yview)
    man.tag_configure("h1", font=f(8, "bold"), spacing3=8); man.tag_configure("h2", font=f(3, "bold"), foreground=HOT, spacing1=14, spacing3=4); man.tag_configure("b", font=f(1, "bold")); man.tag_configure("li", lmargin1=14, lmargin2=28)
    cb = tk.Frame(pc, bg=PANEL); cb.pack(side="bottom", fill="x", padx=14, pady=10); sb2 = ttk.Scrollbar(pc); sb2.pack(side="right", fill="y")
    cv = tk.Canvas(pc, bg=PANEL, highlightthickness=0, yscrollcommand=sb2.set); cv.pack(fill="both", expand=True); sb2.configure(command=cv.yview)
    for w in (cv, man): w.bind("<MouseWheel>", lambda e, w=w: (w.yview_scroll(-1 if e.delta > 0 else 1, "units"), "break")[1]); w.bind("<Button-4>", lambda e, w=w: w.yview_scroll(-1, "units")); w.bind("<Button-5>", lambda e, w=w: w.yview_scroll(1, "units"))

    def markdown(t):
        import re
        man.configure(state="normal"); man.delete("1.0", "end")
        for line in t.splitlines():
            tag = ()
            if line.startswith("## "): line, tag = line[3:], ("h2",)
            elif line.startswith("# "): line, tag = line[2:], ("h1",)
            elif line.startswith("- "): line, tag = "\u2022 " + line[2:], ("li",)
            elif not line.strip(): continue
            for i, part in enumerate(re.split(r"\*\*(.+?)\*\*", line)): man.insert("end", part, tag + (("b",) if i % 2 else ()))
            man.insert("end", "\n")
        man.configure(state="disabled"); man.yview_moveto(0)
    def chosen(): return S["row"].get((tree.selection() or [None])[0])
    def show(*_):
        e = chosen(); cv.delete("all"); S["pic"] = None; sheet = None
        if e is None: markdown("# Welcome\n\nChoose a firmware on the left."); buttons(); return
        if isinstance(e, Path): markdown(f"# Backup\n\n**{e.name}**\n\nA full copy of a pedal. Installing it puts back the effects that were in the pedal when it was made.\n\nUse it only on the pedal it came from. Keep a second copy somewhere safe.\n\nFolder: {e.parent}")
        elif e["folder"] is None: markdown(f"# {e['name']} {e['version']}\n\n{e.get('summary', '')}\n\nThis one is online. Press **Get it** to download it with its manual and cheat sheet.")
        else:
            m = e["folder"] / "manual.md"; sheet = e["folder"] / "cheatsheet.png"
            markdown(m.read_text("utf8") if m.exists() else f"# {e['name']}\n\n{e.get('summary', '')}\n\nNo manual came with this firmware.")
        if sheet and sheet.exists():
            S["pic"] = tk.PhotoImage(file=str(sheet)); cv.create_image(20, 16, image=S["pic"], anchor="nw"); cv.configure(scrollregion=(0, 0, S["pic"].width() + 40, S["pic"].height() + 32))
        else: cv.create_text(20, 20, text="No cheat sheet for this one.", fill=SOFT, font=f(1), anchor="nw"); cv.configure(scrollregion=(0, 0, 10, 10))
        S["sheet"] = sheet if S["pic"] else None; buttons()
    def refresh(select=None):
        tree.delete(*tree.get_children()); S["row"] = {}; a = tree.insert("", "end", text="Firmware", open=True); b = tree.insert("", "end", text="My backups", open=True); first = None
        for e in sh.list():
            i = tree.insert(a, "end", text=f"{e['name']} {e['version']}" + ("  (untried)" if shelf.untried(e) else "") + ("" if e["folder"] else "  (online)")); S["row"][i] = e; first = first or i
            if e["id"] == select: first = i
        for p in sh.saved(): S["row"][tree.insert(b, "end", text=p.stem.replace("mini-universe-", ""))] = p
        if not sh.saved(): tree.insert(b, "end", text="none yet")
        if first: tree.selection_set(first)
    WORDS = {"flash": "Pedal ready, in flash mode", "original": "Pedal connected, original firmware", "custom": "Pedal connected, custom firmware", "none": "No pedal on USB", "several": "Several pedals: leave only one connected", "?": "Looking for the pedal"}
    def buttons():
        e, there = chosen(), S["state"] in ("flash", "original", "custom"); online = isinstance(e, dict) and e["folder"] is None
        pedal.configure(text=WORDS[S["state"]], foreground=HOT if there else SOFT)
        go.configure(text="Get it" if online else "Put this backup back" if isinstance(e, Path) else "Install on the pedal", state="normal" if e is not None and not S["busy"] and (there or online) else "disabled")
        bk.configure(state="normal" if there and not S["busy"] else "disabled")
        for b in (b_on, b_add): b.configure(state="disabled" if S["busy"] else "normal")
        for b in (b_open, b_save): b.configure(state="normal" if S.get("sheet") else "disabled")
    def say(t, bad=False): note.configure(text=t, foreground="#ff8b7a" if bad else SOFT)
    def later(work, done):
        """work() off the window's thread, then done(result or exception) on it"""
        S["busy"] = True; buttons()
        def go_():
            try: x = work()
            except Exception as e: x = e
            q.put(("done", done, x))
        threading.Thread(target=go_, daemon=True).start()
    def online():
        say("Looking on GitHub")
        later(sh.look_online, lambda n: (say(f"Could not look online: {n}", True) if isinstance(n, Exception) else say(f"{n} new firmware found." if n else "You have everything that is online."), refresh()))
    def add():
        p = filedialog.askopenfilename(title="Add a firmware file", filetypes=[("Firmware", "*.bin")])
        if p:
            try: refresh(sh.add_file(p)); say("Added to your library.")
            except (P.Stop, OSError) as e: say(f"Not added: {e}", True)
    def flash(with_image):
        e = chosen(); img = None; path = None
        if with_image and isinstance(e, dict) and e["folder"] is None:
            say("Downloading"); later(lambda: sh.download(e), lambda x: (say(f"Not downloaded: {x}", True), refresh()) if isinstance(x, Exception) else (say("Downloaded, with its manual and cheat sheet."), refresh(e["id"]))); return
        if with_image:
            path = e if isinstance(e, Path) else e["folder"] / "firmware.bin"
            try: img = jobs.load(path)[1]
            except (P.Stop, OSError) as x: say(str(x), True); return
            if isinstance(e, dict) and P.sha(img) != e["sha256"]: say("This firmware file does not match its checksum: not used.", True); return
            what = f"the backup {e.name}" if isinstance(e, Path) else f"{e['name']} {e['version']}"
            new = "\u2022 NOBODY HAS TRIED THIS ONE ON A PEDAL YET. It has only passed tests on a computer. If it fails in a way that also breaks USB, you may not be able to put anything else on the pedal without opening it.\n" if isinstance(e, dict) and shelf.untried(e) else ""
            if not messagebox.askokcancel("Before you go on", f"This replaces the effects in the pedal with {what}.\n\n{new}"
                "\u2022 Turn your amp off: the pedal may make noise.\n\u2022 Do not unplug the pedal or let the computer sleep until it says finished.\n\u2022 The whole pedal is backed up first.\n\n"
                "This is unofficial and at your own risk. It may end your warranty.", icon="warning"): return
        label = S["state"] if S["state"] in ("original", "custom") else "pedal"
        def work():
            h = jobs.loader(own); BACKUPS.mkdir(parents=True, exist_ok=True); d = Path(tempfile.mkdtemp(prefix="mini-universe-")); log = d / "log"; log.touch()
            job = {"loader": str(h), "folder": str(BACKUPS), "label": label, "log": str(log)}
            if os.name == "posix": job.update(uid=os.getuid(), gid=os.getgid())
            if img is not None: job.update(image=str(path), sha256=P.sha(img))
            (d / "job.json").write_text(json.dumps(job), "utf8")
            if not (os.name == "posix" and not MAC): links.enter()          # on Linux only the helper may write to the pedal's ports
            stop = threading.Event(); last = {}
            def tail():
                with open(log, encoding="utf8") as t:
                    part = ""
                    while True:
                        quiet = stop.is_set(); part += t.readline()
                        if part.endswith("\n"):
                            m = json.loads(part); part = ""; last.update(m) if "end" in m else q.put(("say", m["text"], m["part"]))
                        elif quiet: return
                        else: stop.wait(.1)
            th = threading.Thread(target=tail); th.start(); why = elevated(d / "job.json"); stop.set(); th.join(); shutil.rmtree(d, ignore_errors=True)
            if why: raise P.Stop(why)
            if not last.get("end"): raise P.Stop(last.get("text") or "the flashing part ended without a result")
            return last["text"]
        def done(x):
            bar.configure(value=0); refresh(e["id"] if isinstance(e, dict) else None)
            if isinstance(x, Exception): say(f"Stopped: {x}", True); messagebox.showerror("Stopped", f"{x}\n\nIf writing had started, leave the pedal connected and powered, and press the button again."); return
            say(f"Finished. Backup saved: {x}")
            messagebox.showinfo("Finished", ("Every byte was checked.\n\n" if with_image else "The backup is saved.\n\n") + "Unplug the pedal, wait 5 seconds and plug it in again.")
        say("Starting"); later(work, done)
    b_on = ttk.Button(btn, text="Look online", command=online); b_on.pack(side="left"); b_add = ttk.Button(btn, text="Add a file", command=add); b_add.pack(side="left", padx=8)
    def opened():
        p = str(S["sheet"]); os.startfile(p) if WIN else subprocess.Popen(["open" if MAC else "xdg-open", p], env=clean_env())
    def save():
        p = filedialog.asksaveasfilename(defaultextension=".png", initialfile="mini-universe-cheatsheet.png")
        if p: shutil.copyfile(S["sheet"], p); say("Cheat sheet saved.")
    b_open = ttk.Button(cb, text="Open to print", command=opened); b_open.pack(side="left"); b_save = ttk.Button(cb, text="Save a copy", command=save); b_save.pack(side="left", padx=8)
    ttk.Button(cb, text="Project page", command=lambda: webbrowser.open(PAGE)).pack(side="right")
    go.configure(command=lambda: flash(True)); bk.configure(command=lambda: flash(False)); tree.bind("<<TreeviewSelect>>", show)
    def watch():
        while True:
            try: s = links.state()
            except Exception: s = "none"
            q.put(("state", s)); threading.Event().wait(2)
    def pump():
        while not q.empty():
            m = q.get()
            if m[0] == "state":
                if m[1] != S["state"]: S["state"] = m[1]; buttons()
            elif m[0] == "say":
                if m[1]: say(m[1])
                if m[2] is not None: bar.configure(value=m[2])
            else: S["busy"] = False; m[1](m[2]); buttons()
        r.after(100, pump)
    def leave():
        if S["busy"] and not messagebox.askyesno("Still working", "The pedal may be in the middle of a write. Really close?", icon="warning", default="no"): return
        r.destroy()
    r.protocol("WM_DELETE_WINDOW", leave); refresh(); show(); threading.Thread(target=watch, daemon=True).start(); pump()
    if shot: shot(r, tabs, S)
    r.mainloop()

if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["--helper"] and len(a) == 2: sys.exit(jobs.helper_main(a[1]))
    if a == ["--self-test"]:                                       # used by the build: everything the app needs is inside it
        import tkinter, serial.tools.list_ports
        n = [jobs.load(e["folder"] / "firmware.bin")[0] for e in shelf.Shelf(HERE / "library", data_dir() / "none", BACKUPS).list()]; assert n == ["firmware"] * len(n) and len(n) >= 6
        print("ok", len(n), "firmware,", "pedal:", links.state()); sys.exit(0)
    app()
