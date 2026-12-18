## @file ui/tkinter/wakeword_pane.py
# @brief Tkinter wake-word controls and statistics pane.
# @ingroup receiver_on_host
import tkinter as tk
from tkinter import ttk
from ui.ui import WakeWordMode

_FIELDS = (("keyword", "Keyword"),
           ("score", "Score"),
           ("count", "Detections"),
           ("average", "Average"),
           ("minimum", "Minimum"),
           ("maximum", "Maximum"),
           ("deviation", "Deviation"))


class WakeWordPane(ttk.Frame):
    """Pane showing the last wake word detection and the score statistics."""

    def __init__(self, parent, handlers):
        super().__init__(parent, padding=10)
        frame = ttk.LabelFrame(self, text="Wake Word Detection")
        frame.pack(fill=tk.X, expand=False)

        self._vars = {}
        for key, label in _FIELDS:
            self._vars[key] = tk.StringVar(value=f"{label}: --")
            ttk.Label(frame, textvariable=self._vars[key]).pack(anchor="w", padx=8, pady=2)

        self._mode = ttk.Combobox(frame, state=tk.DISABLED,
                                  values=[mode.value for mode in WakeWordMode])
        self._mode.pack(anchor="w", padx=8, pady=8)
        self._mode.bind("<<ComboboxSelected>>",
                        lambda _: handlers.wake_mode(WakeWordMode(self._mode.get())))

    def set_connected_state(self, connected: bool):
        self._mode.config(state="readonly" if connected else tk.DISABLED)

    def update_control_state(self, mode: WakeWordMode):
        self._mode.set(mode.value)

    def update_statistics(self, statistics: dict):
        for key, label in _FIELDS:
            value = statistics.get(key)
            if value is None:
                text = "--"
            elif isinstance(value, float):
                text = f"{value:.1f}%"
            else:
                text = str(value)
            self._vars[key].set(f"{label}: {text}")
