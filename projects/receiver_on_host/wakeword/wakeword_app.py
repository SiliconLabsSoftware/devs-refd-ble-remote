## @file wakeword/wakeword_app.py
# @brief Remote wake-word detection coordination.
# @ingroup receiver_on_host
import statistics
from bt.bt_app import BtApp
from log import get_logger
from ui.event_bus import EventBus
from ui.ui import EventType, WakeWordMode

logger = get_logger(__name__)

_CHARACTERISTIC = "VoiceAiDetection"
_KEYWORDS = {0: "on", 1: "off"}
_SCORE_MAX = 255
_MODE_WRITES = {
    WakeWordMode.ALWAYS_ON: (("AudioWakeEnable", 0), ("VoiceAiEnable", 1), ("VoiceAiStartStop", 1)),
    WakeWordMode.SLEEP: (("VoiceAiStartStop", 0), ("VoiceAiEnable", 1), ("AudioWakeEnable", 1), ("AudioWakeStartStop", 1)),
    WakeWordMode.DISABLED: (("VoiceAiEnable", 0), ("AudioWakeEnable", 0)),
}


class WakeWordApp:
    """Controls the remote's wake word detection and collects its detections."""

    @classmethod
    def create(cls, bt_app: BtApp, event_bus: EventBus) -> 'WakeWordApp':
        return cls(bt_app, event_bus)

    def __init__(self, bt_app: BtApp, event_bus: EventBus):
        self.bt_app = bt_app
        self.event_bus = event_bus
        self._scores: list[float] = []
        bt_app.register_raw_notification_handler(_CHARACTERISTIC, self._on_notification)
        event_bus.subscribe(EventType.CONNECTED, self._on_connected)

    def _on_connected(self, device_address=None) -> None:
        self._scores = []
        uuid = self.bt_app.remote_characteristics[_CHARACTERISTIC]
        self.bt_app.bt.notify(uuid, self.bt_app.on_ble_notification)
        wake, ai = self._read("AudioWakeEnable"), self._read("VoiceAiEnable")
        if ai:
            mode = WakeWordMode.SLEEP if wake else WakeWordMode.ALWAYS_ON
        else:
            mode = WakeWordMode.DISABLED
        self.event_bus.publish(EventType.WAKE_WORD_CONTROL_STATE, mode)
        self._publish(None)

    def set_mode(self, mode: WakeWordMode) -> None:
        for name, value in _MODE_WRITES[mode]:
            logger.info("%s <- %d", name, value)
            self.bt_app.bt.write(self.bt_app.remote_characteristics[name], bytes((value,)))
        self.event_bus.publish(EventType.WAKE_WORD_CONTROL_STATE, mode)

    def _read(self, name: str) -> bool:
        data = self.bt_app.bt.read(self.bt_app.remote_characteristics[name])
        return bool(data and data[0])

    def _on_notification(self, data: bytes) -> None:
        keyword = _KEYWORDS.get(data[0]) if len(data) == 2 else None
        if keyword is None:
            logger.warning("Ignoring wake word notification: %s", data.hex())
            return
        self._scores.append(100.0 * data[1] / _SCORE_MAX)
        logger.info("Wake word '%s' detected with %.1f%%", keyword, self._scores[-1])
        self._publish(keyword)

    def _publish(self, keyword) -> None:
        scores = list(self._scores)
        self.event_bus.publish(EventType.WAKE_WORD_DETECTION, {
            "keyword": keyword,
            "score": scores[-1] if scores else None,
            "count": len(scores),
            "average": statistics.mean(scores) if scores else None,
            "minimum": min(scores, default=None),
            "maximum": max(scores, default=None),
            "deviation": statistics.pstdev(scores) if scores else None,
        })
