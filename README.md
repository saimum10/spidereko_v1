<p align="center"><img src="assets/spidereko.svg" width="96" alt="Spidereko logo"></p>

<h1 align="center">Spidereko</h1>

<p align="center">A little spider that chases your mouse pointer around the Linux desktop,<br>
like <i>oneko</i> - but a spider.</p>

<p align="center"><b>English</b> · <a href="README.bn.md">বাংলা</a></p>

![Spidereko: running, running, asleep, and the logo](assets/preview.png)

It walks on eight legs (two-bone inverse kinematics for every leg), turns to face the pointer, sits just
above it, and when you stop moving it curls up and falls asleep ("z z z"). Move the pointer and it wakes up.

**Two versions of the same program live in this repo** - pick the one that suits you (see below).
They use the same options, the same settings file and the same lock, so they behave like one program.

---

## Which version?

| | **C** (`c/`) | **Python** (`python/`) |
|---|---|---|
| Built with | C, Xlib, Cairo | Python 3, PyQt6 |
| Memory (RSS) | **about 6 MB** | about 54 MB |
| CPU, spider asleep | **about 0.4 %** | about 0.8 % |
| Needs | a C compiler + 4 dev packages (once, to build) | `python3-pyqt6` |
| No compositing manager | automatically draws a hard-edged shaped window | black box around the spider |
| `-tofocus` (chase the focused window) | built in | needs `xdotool` |
| Tray icon | classic X11 system tray (XEmbed) | Qt tray icon |
| Settings window | drawn with Cairo (no toolkit) | Qt |
| Good for | lightest possible, no runtime dependencies | nothing to compile, easy to read and change |

*The memory and CPU numbers were measured in a test X server (Xvfb) with default settings - on a real
desktop they differ a little, the ratio is what matters.*

**Install only one of them** - both install to the same place (`~/.local/bin/spidereko`). Installing the
other one later simply replaces it, and your settings stay.

## Advance version: the spider weaves a web instead of sleeping

`c-advance/` is a copy of the C version with **one extra choice** for what the spider does when the pointer stops:

* **falls asleep** (z z z) - exactly as before, still the default, or
* **weaves a web and hangs on it** - it never goes to sleep. It hangs head-down above the pointer and, if you
  typed a **Web text** in the settings window, it walks along and *writes that text in silk threads* first;
  with no text it weaves an orb web of its own and sits in the middle of it. Move the pointer and the web
  dissolves while the spider runs after you again.

Everything else (all options, settings, tray, `-install` ...) is unchanged; settings are shared with the other versions.
New options: `-web` / `-noweb`, `-webtext 'TEXT'` (empty `''` = a web without text; up to 95 bytes of UTF-8).
The *Web text* box in the settings window takes typing (with your input method, so Bengali and other scripts
work), paste (Ctrl+V, Shift+Insert, middle click) and is applied with **Enter** or the **Set** button.
Build it with `make -C c-advance` (needs `libpango1.0-dev` as well for Bengali-style complex scripts; without
it everything works but such scripts are drawn unshaped). The web threads are drawn in the outline color.
Ready-made files: `spidereko-advance-<version>-x86_64.AppImage` and `spidereko-advance_<version>_amd64.deb`.

## Requirements (both versions)

* Linux with an **X11 session**. On **Wayland** the spider cannot see the pointer, so it will not follow
  it. KDE: choose **"Plasma (X11)"** on the login screen; GNOME: **"GNOME on Xorg"**.
* For soft, anti-aliased edges, a **compositing manager** (KWin, Mutter, xfwm4, picom, ... - all normal
  desktops have one). Without one, the C version falls back to a hard-edged window; the Python version
  shows a black square.

---

## Ready-made files (no build needed)

Every release on the **Releases** page has four files - **pick one**:

| File | |
|---|---|
| `spidereko-c-<version>-x86_64.AppImage` | C version, **portable**: make it executable and double-click, nothing to install |
| `spidereko-python-<version>-x86_64.AppImage` | Python version, **portable** (Python and Qt are inside) |
| `spidereko_<version>_amd64.deb` | C version, installer: `sudo apt install ./spidereko_<version>_amd64.deb` |
| `spidereko-python_<version>_all.deb` | Python version, installer (uses the system `python3-pyqt6`) |
| `spidereko-advance-<version>-x86_64.AppImage` | C version **Advance** (web mode), portable |
| `spidereko-advance_<version>_amd64.deb` | C version **Advance**, installer: `sudo apt install ./spidereko-advance_<version>_amd64.deb` |

To double-click an AppImage: right-click -> Properties -> Permissions -> *Allow executing file as program* (or `chmod +x file`).
An AppImage can also install itself: `./spidereko-...AppImage -install` (menu entry + `~/.local/bin`), `-uninstall` removes it.
The `.deb` packages (C, Python, Advance) replace each other. Building from source (below) still works exactly as before.

---

## Install

First get the code:

```bash
git clone https://github.com/saimum10/spidereko.git
cd spidereko
```

### Option 1 - the C version (lightest)

```bash
# Debian / Ubuntu
sudo apt install build-essential pkg-config libx11-dev libxext-dev libxrandr-dev libcairo2-dev

cd c
make
./spidereko -install        # or:  make install
cd ../..
rm -rf spidereko
```

Other distributions - the same four libraries under their usual names:

```bash
sudo dnf install gcc make pkgconf-pkg-config libX11-devel libXext-devel libXrandr-devel cairo-devel   # Fedora
sudo pacman -S base-devel libx11 libxext libxrandr cairo                                               # Arch
```

You can also just try it without installing: `./spidereko`.

### Option 2 - the Python version (nothing to compile)

```bash
# Debian / Ubuntu
sudo apt install python3 python3-pyqt6
sudo apt install xdotool            # optional: only for the -tofocus option

cd python
python3 spidereko.py -install
cd ../..
rm -rf spidereko
```

(`pip install PyQt6` works too if your distribution has no `python3-pyqt6`.)
You can also just try it without installing: `python3 spidereko.py`.

---

## Use

Start it with `spidereko`. A tray icon appears: **click** = settings window, **right-click** = menu
(Settings..., Hide/Show spider, Quit).

| Command | What it does |
|---|---|
| `spidereko` | start the spider |
| `spidereko -settings` | open the settings window (starts the spider if needed) |
| `spidereko -speed 600 -size 2` | change settings - saved, and applied at once to a running spider |
| `spidereko -fg '#202020' -bg tan -accent red` | colors: `#rgb`, `#rrggbb` or a color name |
| `spidereko -off` / `-on` | hide / show the spider (the program keeps running) |
| `spidereko -tofocus` / `-notofocus` | chase the top edge of the focused window / the pointer |
| `spidereko -shadow` / `-noshadow` | soft shadow under the spider (off by default) |
| `spidereko -hidefs` / `-nohidefs` | hide the spider while a full-screen window (video, game) is in front / keep it visible (on by default; also a checkbox in the settings window) |
| `spidereko -web` / `-noweb` | (advance) weave a web and hang on it when the pointer stops / fall asleep as usual |
| `spidereko -webtext 'Hello'` | (advance) the text the spider writes in silk on its web; `''` = no text, it weaves its own web |
| `spidereko -reset` | back to the default settings |
| `spidereko -toggle` | start it, or stop it if it is running |
| `spidereko -stop` | stop the running spider |
| `spidereko -install` / `-uninstall` | add / remove the per-user install |
| `spidereko -h` | all options |

### Settings

| Option | Meaning | Range | Default |
|---|---|---|---|
| `-speed` | speed in pixels per second | 10 - 10000 | 420 |
| `-idle` | seconds standing still before it falls asleep | 0 - 3600 | 2.5 |
| `-size` | spider scale | 0.3 - 8 | 1 |
| `-lift` | height above the pointer (0 = just above, higher = further up, negative = below) | -100 - 100 | 0 |
| `-fg` `-bg` `-accent` | body / outline and eyes / mark on the back | colors | `#16161c` `#9a9aae` `#e45cc0` |
| `-fps` | animation frame rate - lower = lighter on the CPU | 5 - 240 | 30 |

They are stored in `~/.config/spidereko/config.json` (you may edit it by hand; invalid values are
ignored). A running spider picks up changes from the command line and from the settings window at once.

### Start at login

```bash
mkdir -p ~/.config/autostart
cat > ~/.config/autostart/spidereko.desktop <<DESKTOP
[Desktop Entry]
Type=Application
Name=Spidereko
Exec=$HOME/.local/bin/spidereko
Terminal=false
DESKTOP
```

(On KDE you can also add it under *System Settings -> Autostart*.)

---

## Uninstall

```bash
spidereko -uninstall                           # stops the spider, removes the program, icons and menu entry
rm -rf ~/.config/spidereko                     # optional: also delete the saved settings
rm -f ~/.config/autostart/spidereko.desktop    # only if you set up autostart
```

This is the same for both versions. Afterwards you can delete the cloned `spidereko` folder.
(If `spidereko` is no longer in your `PATH`, run the uninstall from the folder instead:
`./c/spidereko -uninstall` or `python3 python/spidereko.py -uninstall`.)

**Switching between the versions:** just run `-install` of the other one; it replaces the first. Your
settings are kept.

---

## Troubleshooting

* **The spider does not follow the pointer / sits still.** You are probably on Wayland - see
  *Requirements*. Check with `echo $XDG_SESSION_TYPE` (it should say `x11`).
* **A black square around the spider** (Python version). No compositing manager is running; turn the
  compositor on (KDE: *System Settings -> Display and Monitor -> Compositor*).
* **No tray icon.** Some panels have no tray. Use the app-menu entry or `spidereko -settings` instead.
* **`-tofocus` does nothing.** Python version: install `xdotool`. C version: your window manager must
  support `_NET_ACTIVE_WINDOW` (all common ones do).
* **The spider vanishes while I watch a video / play a game.** That is the *hide during full-screen* option
  (on by default): it hides the spider while the active window is full-screen and shows it again when you leave
  full-screen. Turn it off in the settings window, or with `spidereko -nohidefs`.
* **"spidereko is already running".** That is intended - only one spider runs. `spidereko -stop` stops it.
* **How do I open the settings of the portable AppImage (no tray, no menu entry)?** Double-click the
  AppImage **again** while the spider is running - the running spider opens its settings window.
  (From a terminal, use `spidereko -settings`; a plain `spidereko` there only tells you it is running.)
* **Build error in `c/`.** One of the four `-dev` packages is missing; install them as shown above.


## License

[MIT]
([LICENSE](https://github.com/saimum10/spidereko?tab=MIT-1-ov-file))
