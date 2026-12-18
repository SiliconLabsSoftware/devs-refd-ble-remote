## @file ui/tkinter/pointer_window.py
# @brief Tkinter pointer display window.
# @ingroup receiver_on_host
import random
import threading
import tkinter as tk
from typing import Optional, Tuple
from ui.ui import EventHandlers, EventType
from ui.event_bus import EventBus

class PointerWindow(tk.Toplevel):
    """Tilt the remote to move the red dot; touch a bubble to burst it."""
    CANVAS_WIDTH = 600
    CANVAS_HEIGHT = 600
    POINTER_RADIUS = 8
    BUBBLE_RADIUS = 22
    BUBBLE_COUNT = 5
    BUBBLE_COLORS = ('#ff5577', '#55aaff', '#55ee99', '#ffcc55', '#cc88ff')

    def __init__(self,
                 parent: tk.Misc,
                 handlers: EventHandlers,
                 event_bus: Optional[EventBus] = None):
        # Raises on remotes without an IMU, before any window is created.
        if handlers.pointer_enable is not None:
            handlers.pointer_enable(self.CANVAS_WIDTH, self.CANVAS_HEIGHT)
        super().__init__(parent)
        self.handlers = handlers
        self.event_bus = event_bus
        self._score = 0
        self._pointer_lock = threading.Lock()
        self._pending_position = None
        self._closed = False
        self._position_pump_id = None

        self.title("Pointer Demo - Bubble Burst (Score: 0)")
        self.resizable(False, False)
        self.protocol("WM_DELETE_WINDOW", self.close)

        self.canvas = tk.Canvas(
            self, width=self.CANVAS_WIDTH, height=self.CANVAS_HEIGHT,
            bg='#101820', highlightthickness=0
        )
        self.canvas.pack(padx=10, pady=10)

        self._bubbles = [self._make_bubble(self.BUBBLE_COLORS[i % len(self.BUBBLE_COLORS)])
                         for i in range(self.BUBBLE_COUNT)]
        cx, cy = self.CANVAS_WIDTH / 2, self.CANVAS_HEIGHT / 2
        r = self.POINTER_RADIUS
        self._pointer = self.canvas.create_oval(cx - r, cy - r, cx + r, cy + r,
                                                fill='#ff3344', outline='#ffffff', width=2)
        if self.event_bus:
            self.event_bus.subscribe(EventType.POINTER_POSITION, self._on_pointer_position)
        self._schedule_pointer_pump()

    def _make_bubble(self, color: str) -> dict:
        x = random.uniform(self.BUBBLE_RADIUS, self.CANVAS_WIDTH - self.BUBBLE_RADIUS)
        y = random.uniform(self.BUBBLE_RADIUS, self.CANVAS_HEIGHT - self.BUBBLE_RADIUS)
        r = self.BUBBLE_RADIUS
        item_id = self.canvas.create_oval(x - r, y - r, x + r, y + r,
                                          fill=color, outline='#ffffff', width=2)
        return {'id': item_id, 'x': x, 'y': y, 'color': color}

    def _on_pointer_position(self, position: Tuple[float, float]) -> None:
        with self._pointer_lock:
            self._pending_position = position

    def _schedule_pointer_pump(self) -> None:
        if self._closed:
            return
        try:
            self._position_pump_id = self.after(16, self._pump_pointer_position)
        except tk.TclError:
            self._position_pump_id = None

    def _pump_pointer_position(self) -> None:
        if self._closed:
            return
        with self._pointer_lock:
            position = self._pending_position
            self._pending_position = None
        if position:
            self._update_pointer(*position)
        self._schedule_pointer_pump()

    def _update_pointer(self, x: float, y: float) -> None:
        # after() callbacks may fire after the window is destroyed.
        try:
            r = self.POINTER_RADIUS
            self.canvas.coords(self._pointer, x - r, y - r, x + r, y + r)
            self._check_collisions(x, y)
        except tk.TclError:
            pass

    def _check_collisions(self, x: float, y: float) -> None:
        hit_sq = (self.POINTER_RADIUS + self.BUBBLE_RADIUS) ** 2
        burst = False
        for i, bubble in enumerate(self._bubbles):
            dx = bubble['x'] - x
            dy = bubble['y'] - y
            if dx * dx + dy * dy <= hit_sq:
                self.canvas.delete(bubble['id'])
                self._score += 1
                burst = True
                self._bubbles[i] = self._make_bubble(bubble['color'])
        if burst:
            self.title(f"Pointer Demo - Bubble Burst (Score: {self._score})")

    def close(self) -> None:
        if self._closed:
            return
        self._closed = True
        if self.event_bus:
            self.event_bus.unsubscribe(EventType.POINTER_POSITION, self._on_pointer_position)
        if self.handlers.pointer_disable is not None:
            self.handlers.pointer_disable()
        if self._position_pump_id is not None:
            self.after_cancel(self._position_pump_id)
        self.destroy()
