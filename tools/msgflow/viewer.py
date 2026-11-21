# Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
# SPDX-License-Identifier: BSL-1.0

"""msgflow viewer: shows who sends which message to whom.

Usage: python viewer.py [folder]

The folder (given on the command line or dropped into the window) must contain msgflow.txt (written by msgflow.py)
and kojin.def.txt. Dropping one of the two files works too: its folder is used.

- Home: all classes, modules and other classes, alphabetically. Left click on a class: focus view.
- Focus view: the class in the middle, around it all classes it sends messages to or receives messages from. The
  messages are the labels of the arrows. Left click on an outer class: it moves to the middle. Left click on the
  background: home.
- Modules are the classes in kojin.def.txt. Their boxes are marked with symbols if they receive timeouts or signals.
- Names are shown without namespaces, except for the innermost ones needed to tell names apart (separated by '.').
- F5 reloads the files.
"""

import math
import sys
import tkinter as tk
import tkinter.font as tkfont
from dataclasses import dataclass, field
from pathlib import Path

from tkinterdnd2 import DND_FILES, TkinterDnD

MSGFLOW_FILE = "msgflow.txt"
KOJIN_FILE = "kojin.def.txt"

TIMEOUT_SYMBOL = "⏱"  # stopwatch
SIGNAL_SYMBOL = "⚡"   # lightning

BACKGROUND = "#ffffff"
MODULE_FILL, MODULE_OUTLINE = "#dbeafe", "#2563eb"
OTHER_FILL, OTHER_OUTLINE = "#f3f4f6", "#6b7280"
SEND_COLOR = "#c2410c"     # arrows from the class in the middle
RECEIVE_COLOR = "#0f766e"  # arrows to the class in the middle
SYMBOL_COLOR = "#1e3a8a"
TEXT_COLOR = "#111827"
HINT_COLOR = "#6b7280"


class LoadError(Exception):
    pass


# ---------------------------------------------------------------------------------------------------------------
# Files

@dataclass
class ClassInfo:
    name: str                 # full C++ name, e.g. app::LedModule
    is_module: bool = False
    group: str = ""
    timeouts: bool = False
    signals: bool = False


@dataclass
class Model:
    folder: Path
    classes: dict = field(default_factory=dict)  # full name -> ClassInfo
    edges: dict = field(default_factory=dict)    # (sender, receiver) -> sorted list of messages (full names)
    warnings: list = field(default_factory=list)


def content_lines(path):
    """(line number, text) of the lines that are neither empty nor comments."""
    try:
        lines = path.read_text(encoding="utf-8").splitlines()
    except OSError as error:
        raise LoadError(f"{path}: {error.strerror}") from error
    for number, line in enumerate(lines, 1):
        text = line.strip()
        if text and not text.startswith("#"):
            yield number, text


def read_module(path, group, model):
    """Reads a module definition (<Module>.def.txt) like kojin."""
    module = None
    for number, text in content_lines(path):
        keyword, _, value = text.partition(" ")
        if keyword == "$Module":
            module = ClassInfo(value.strip().removeprefix("::"), is_module=True, group=group)
        elif module is None:
            raise LoadError(f"{path}:{number}: $Module expected")
        elif keyword == "$Timeouts":
            module.timeouts = True
        elif keyword == "$Signals":
            module.signals = True
        # $Start and the received messages are not needed: the messages come from msgflow.txt
    if module is None:
        raise LoadError(f"{path}: no $Module")
    model.classes[module.name] = module


def read_kojin(path, model):
    """Reads the modules of a kojin definition file and the module definitions it includes."""
    group = ""
    for number, text in content_lines(path):
        keyword, _, value = text.partition(" ")
        if keyword == "$Group":
            group = value.strip()
        elif keyword == "$Include":
            read_module(path.parent / value.strip(), group, model)
        # $Config, $Kojin, $IncludePath, $PlainTypes and its types are not needed


def read_msgflow(path, model):
    """Reads the lines '<sender> <message> <receiver>'; the receiver is a config::ModuleId literal."""
    modules = {info.name.rsplit("::", 1)[-1]: info.name for info in model.classes.values() if info.is_module}
    for number, text in content_lines(path):
        parts = text.split()
        if len(parts) != 3:
            raise LoadError(f"{path}:{number}: '<sender> <message> <receiver>' expected")
        sender, message, literal = parts
        receiver = modules.get(literal)
        if receiver is None:  # kojin convention: the literal is the class name of the module without namespace
            model.warnings.append(f"receiver {literal} is not a module in {KOJIN_FILE}")
            receiver = literal
        for name in (sender, receiver):
            model.classes.setdefault(name, ClassInfo(name))
        messages = model.edges.setdefault((sender, receiver), [])
        if message not in messages:
            messages.append(message)
            messages.sort()


def load(path):
    folder = Path(path).resolve()
    if folder.is_file():
        folder = folder.parent
    missing = [name for name in (MSGFLOW_FILE, KOJIN_FILE) if not (folder / name).is_file()]
    if missing:
        raise LoadError(f"{' and '.join(missing)} missing in {folder}")
    model = Model(folder)
    read_kojin(folder / KOJIN_FILE, model)
    read_msgflow(folder / MSGFLOW_FILE, model)
    return model


def short_names(names):
    """Full name -> name with only the innermost namespaces needed to tell the names apart, joined with '.'."""
    split = {name: name.split("::") for name in names}
    result = {}
    for name, parts in split.items():
        count = 1
        while count < len(parts) and any(other != name and other_parts[-count:] == parts[-count:]
                                         for other, other_parts in split.items()):
            count += 1
        result[name] = ".".join(parts[-count:])
    return result


# ---------------------------------------------------------------------------------------------------------------
# Window

class Viewer:
    def __init__(self, root):
        self.root = root
        self.model = None
        self.center = None  # full name of the class in the middle, None: home
        self.class_names = {}
        self.message_names = {}

        root.title("msgflow viewer")
        root.geometry("1100x800")
        self.font = tkfont.Font(family="Segoe UI", size=10)
        self.bold = tkfont.Font(family="Segoe UI", size=10, weight="bold")
        self.title_font = tkfont.Font(family="Segoe UI", size=13, weight="bold")
        self.small = tkfont.Font(family="Segoe UI", size=9)
        self.symbol_font = tkfont.Font(family="Segoe UI Symbol", size=12)

        self.canvas = tk.Canvas(root, background=BACKGROUND, highlightthickness=0)
        scroll_y = tk.Scrollbar(root, orient="vertical", command=self.canvas.yview)
        scroll_x = tk.Scrollbar(root, orient="horizontal", command=self.canvas.xview)
        self.canvas.configure(yscrollcommand=scroll_y.set, xscrollcommand=scroll_x.set)
        self.status = tk.Label(root, anchor="w", font=self.small, foreground=HINT_COLOR, background="#f9fafb")
        self.status.pack(side="bottom", fill="x")
        scroll_x.pack(side="bottom", fill="x")
        scroll_y.pack(side="right", fill="y")
        self.canvas.pack(side="left", fill="both", expand=True)

        self.canvas.bind("<Button-1>", self.on_click)
        self.canvas.bind("<Configure>", lambda event: self.draw())
        self.canvas.bind("<MouseWheel>", lambda event: self.canvas.yview_scroll(-event.delta // 120, "units"))
        root.bind("<F5>", lambda event: self.reload())
        self.canvas.drop_target_register(DND_FILES)
        self.canvas.dnd_bind("<<Drop>>", self.on_drop)

    # -- loading

    def open(self, path):
        try:
            self.model = load(path)
        except LoadError as error:
            self.model = None
            self.message = f"Error: {error}"
        else:
            self.message = ""
            self.class_names = short_names(self.model.classes)
            self.message_names = short_names({m for messages in self.model.edges.values() for m in messages})
            if self.center not in self.model.classes:
                self.center = None
        self.draw()

    def reload(self):
        if self.model is not None:
            self.open(self.model.folder)

    def on_drop(self, event):
        paths = self.root.tk.splitlist(event.data)
        if paths:
            self.center = None
            self.open(paths[0])

    # -- interaction

    def on_click(self, event):
        x, y = self.canvas.canvasx(event.x), self.canvas.canvasy(event.y)
        items = self.canvas.find_overlapping(x, y, x, y)
        for item in reversed(items):
            for tag in self.canvas.gettags(item):
                if tag.startswith("class:"):
                    self.center = tag.removeprefix("class:")
                    self.draw()
                    return
                if tag == "edge":
                    return  # a click on an arrow or its label does nothing
        if self.center is not None:
            self.center = None
            self.draw()

    def show_status(self, text):
        self.status.configure(text=text)

    # -- drawing

    def draw(self):
        self.canvas.delete("all")
        self.canvas.xview_moveto(0)
        self.canvas.yview_moveto(0)
        if self.model is None:
            self.draw_hint()
        elif self.center is None:
            self.draw_home()
        else:
            self.draw_focus()
        self.update_scroll_region()
        if self.model is not None:
            warnings = f" - {len(set(self.model.warnings))} warnings: " + "; ".join(sorted(set(self.model.warnings))) \
                if self.model.warnings else ""
            self.show_status(f"{self.model.folder}{warnings}")
        else:
            self.show_status(self.message)

    def update_scroll_region(self):
        box = self.canvas.bbox("all")
        width, height = self.canvas.winfo_width(), self.canvas.winfo_height()
        if box is None:
            box = (0, 0, width, height)
        self.canvas.configure(scrollregion=(min(box[0] - 20, 0), min(box[1] - 20, 0),
                                            max(box[2] + 20, width), max(box[3] + 20, height)))

    def draw_hint(self):
        width, height = self.canvas.winfo_width(), self.canvas.winfo_height()
        self.canvas.create_text(width / 2, height / 2 - 14, text="Drop a project folder here",
                                font=self.title_font, fill=TEXT_COLOR)
        self.canvas.create_text(width / 2, height / 2 + 14, fill=HINT_COLOR, font=self.font,
                                text=f"The folder must contain {MSGFLOW_FILE} and {KOJIN_FILE}.")

    def draw_home(self):
        classes = self.model.classes.values()
        columns = [("Modules", [info for info in classes if info.is_module]),
                   ("Other classes", [info for info in classes if not info.is_module])]
        x = 40
        for title, infos in columns:
            self.canvas.create_text(x, 30, text=title, anchor="w", font=self.title_font, fill=TEXT_COLOR)
            y = 70
            widths = [0]
            for info in sorted(infos, key=lambda info: self.class_names[info.name].lower()):
                box = self.draw_box(info, x, y, anchor_left=True)
                widths.append(box[2] - box[0])
                y += 40
            x += max(max(widths), 200) + 80
        self.draw_legend(focus=False)

    def draw_focus(self):
        center = self.center
        neighbours = sorted({other for pair in self.model.edges for other in pair
                             if center in pair and other != center},
                            key=lambda name: self.class_names[name].lower())
        width, height = self.canvas.winfo_width(), self.canvas.winfo_height()
        sizes = [self.box_size(self.model.classes[name]) for name in neighbours]
        largest = max((size[0] for size in sizes), default=0)
        # radius: the boxes must fit on the circle, and the labels need room between the boxes
        radius = max(260.0, len(neighbours) * (largest + 30) / (2 * math.pi), min(width, height) / 2 - 90)
        cx, cy = max(width / 2, radius + largest / 2 + 40), max(height / 2, radius + 60)

        center_box = self.draw_box(self.model.classes[center], cx, cy, highlight=True)
        self_messages = self.model.edges.get((center, center))
        if self_messages:
            self.draw_self_loop(center_box, self_messages)

        for index, name in enumerate(neighbours):
            angle = -math.pi / 2 + 2 * math.pi * index / max(len(neighbours), 1)
            nx, ny = cx + radius * math.cos(angle), cy + radius * math.sin(angle)
            box = self.draw_box(self.model.classes[name], nx, ny)
            sends = self.model.edges.get((center, name))
            receives = self.model.edges.get((name, center))
            if sends:
                self.draw_arrow(center_box, box, sends, SEND_COLOR, offset=7 if receives else 0)
            if receives:
                self.draw_arrow(box, center_box, receives, RECEIVE_COLOR, offset=7 if sends else 0)
        if not neighbours:
            self.canvas.create_text(cx, cy + 50, text="no messages", font=self.font, fill=HINT_COLOR)
        self.draw_legend(focus=True)

    def draw_legend(self, focus):
        text = (f"{TIMEOUT_SYMBOL} timeouts   {SIGNAL_SYMBOL} signals   "
                + ("orange: sent by the class in the middle   green: received by it   click on the background: home"
                   if focus else "click on a class to see its messages   F5: reload"))
        height = self.canvas.winfo_height()
        self.canvas.create_text(20, height - 16, text=text, anchor="w", font=self.small, fill=HINT_COLOR,
                                tags=("legend",))

    # -- boxes and arrows

    def symbols(self, info):
        return (TIMEOUT_SYMBOL if info.timeouts else "") + (SIGNAL_SYMBOL if info.signals else "")

    def box_size(self, info, highlight=False):
        font = self.bold if highlight or info.is_module else self.font
        width = font.measure(self.class_names[info.name]) + 28
        symbols = self.symbols(info)
        if symbols:
            width += self.symbol_font.measure(symbols) + 8
        return width, 32

    def draw_box(self, info, x, y, anchor_left=False, highlight=False):
        """Draws a class box at its center (or left edge) x, y; returns its bounding box."""
        width, height = self.box_size(info, highlight)
        left = x if anchor_left else x - width / 2
        top = y - height / 2
        box = (left, top, left + width, top + height)
        tag = f"class:{info.name}"
        outline_width = 3 if highlight else 1
        if info.is_module:
            self.rounded_rectangle(box, 10, fill=MODULE_FILL, outline=MODULE_OUTLINE, width=outline_width,
                                   tags=(tag,))
        else:
            self.canvas.create_rectangle(*box, fill=OTHER_FILL, outline=OTHER_OUTLINE, width=outline_width,
                                         tags=(tag,))
        font = self.bold if highlight or info.is_module else self.font
        self.canvas.create_text(left + 14, y, text=self.class_names[info.name], anchor="w", font=font,
                                fill=TEXT_COLOR, tags=(tag,))
        symbols = self.symbols(info)
        if symbols:
            self.canvas.create_text(box[2] - 10, y, text=symbols, anchor="e", font=self.symbol_font,
                                    fill=SYMBOL_COLOR, tags=(tag,))
        for item in self.canvas.find_withtag(tag):
            self.canvas.tag_bind(item, "<Enter>", lambda event, info=info: self.show_status(self.describe(info)))
            self.canvas.tag_bind(item, "<Leave>", lambda event: self.draw_status_default())
        return box

    def draw_status_default(self):
        if self.model is not None:
            self.show_status(str(self.model.folder))

    def describe(self, info):
        if not info.is_module:
            return info.name
        extras = [word for flag, word in ((info.timeouts, "timeouts"), (info.signals, "signals")) if flag]
        return f"{info.name} - module in {info.group or 'no group'}" + (f", receives {' and '.join(extras)}"
                                                                         if extras else "")

    def rounded_rectangle(self, box, radius, **options):
        x1, y1, x2, y2 = box
        points = [x1 + radius, y1, x2 - radius, y1, x2, y1, x2, y1 + radius, x2, y2 - radius, x2, y2,
                  x2 - radius, y2, x1 + radius, y2, x1, y2, x1, y2 - radius, x1, y1 + radius, x1, y1]
        return self.canvas.create_polygon(points, smooth=True, **options)

    @staticmethod
    def border_point(box, toward_x, toward_y):
        """Point where the line from the center of box to (toward_x, toward_y) leaves the box."""
        cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
        dx, dy = toward_x - cx, toward_y - cy
        half_width, half_height = (box[2] - box[0]) / 2 + 4, (box[3] - box[1]) / 2 + 4
        scale = min(half_width / abs(dx) if dx else math.inf, half_height / abs(dy) if dy else math.inf)
        return cx + dx * scale, cy + dy * scale

    def draw_arrow(self, start_box, end_box, messages, color, offset):
        sx, sy = (start_box[0] + start_box[2]) / 2, (start_box[1] + start_box[3]) / 2
        ex, ey = (end_box[0] + end_box[2]) / 2, (end_box[1] + end_box[3]) / 2
        length = math.hypot(ex - sx, ey - sy) or 1
        nx, ny = -(ey - sy) / length * offset, (ex - sx) / length * offset  # to the side, per direction
        x1, y1 = self.border_point(start_box, ex, ey)
        x2, y2 = self.border_point(end_box, sx, sy)
        self.canvas.create_line(x1 + nx, y1 + ny, x2 + nx, y2 + ny, fill=color, width=2, arrow="last",
                                arrowshape=(10, 12, 4), tags=("edge",))
        # label near the middle, moved along the arrow so that the labels of both directions do not overlap
        position = 0.5 if not offset else 0.42
        lx, ly = x1 + (x2 - x1) * position + nx * 3, y1 + (y2 - y1) * position + ny * 3
        self.draw_label(lx, ly, messages, color)

    def draw_self_loop(self, box, messages):
        x, top = (box[0] + box[2]) / 2, box[1]
        self.canvas.create_line(x - 20, top - 2, x - 30, top - 40, x + 30, top - 40, x + 20, top - 2, smooth=True,
                                fill=SEND_COLOR, width=2, arrow="last", arrowshape=(10, 12, 4), tags=("edge",))
        self.draw_label(x, top - 50 - 8 * len(messages), messages, SEND_COLOR)

    def draw_label(self, x, y, messages, color):
        text = "\n".join(self.message_names[message] for message in messages)
        item = self.canvas.create_text(x, y, text=text, font=self.small, fill=color, justify="center",
                                       tags=("edge",))
        x1, y1, x2, y2 = self.canvas.bbox(item)
        background = self.canvas.create_rectangle(x1 - 3, y1 - 1, x2 + 3, y2 + 1, fill=BACKGROUND, outline="",
                                                  tags=("edge",))
        self.canvas.tag_lower(background, item)


def main(arguments):
    root = TkinterDnD.Tk()
    viewer = Viewer(root)
    viewer.message = ""
    if arguments:
        root.after(100, lambda: viewer.open(arguments[0]))
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
