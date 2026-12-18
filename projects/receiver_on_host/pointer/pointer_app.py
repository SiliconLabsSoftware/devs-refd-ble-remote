## @file pointer/pointer_app.py
# @brief IMU pointer application integration.
# @ingroup receiver_on_host
import struct
import threading
from bt.bt_app import BtApp
from pointer.processor import PointerProcessor
from config import Config
from log import get_logger
from ui.event_bus import EventBus
from ui.ui import EventType

logger = get_logger(__name__)
_IMU_CONFIG_FMT = "<HHH"
_IMU_CONFIG_SIZE = struct.calcsize(_IMU_CONFIG_FMT)
_IMU_SCALE_DIVISOR = 32768.0

class PointerApp:
    """Controls IMU streaming and publishes pointer positions."""
    @classmethod
    def create(
        cls,
        bt_app: BtApp,
        config: Config,
        event_bus: EventBus,
    ) -> 'PointerApp':
        processor = PointerProcessor(
            odr_hz=float(config.get("pointer_odr_hz", 208)),
            sensitivity=float(config.get("pointer_sensitivity", 12)),
            gyro_unit_dps=float(config.get("pointer_gyro_unit_dps", 0.1)),
            accel_unit_g=float(config.get("pointer_accel_unit_g", 0.001)),
            invert_x=bool(config.get("pointer_invert_x", False)),
            invert_y=bool(config.get("pointer_invert_y", False)),
            gyro_deadband_dps=float(config.get("pointer_gyro_deadband_dps", 0.6)),
            stationary_gyro_dps=float(config.get("pointer_stationary_gyro_dps", 1.2)),
            stationary_accel_tolerance_g=float(config.get("pointer_stationary_accel_tolerance_g", 0.12)),
            bias_alpha=float(config.get("pointer_bias_alpha", 0.01)),
        )
        app = cls()
        app.bt_app = bt_app
        app.processor = processor
        app.event_bus = event_bus
        # Bleak notification callbacks arrive on a background event-loop thread.
        app._state_lock = threading.Lock()
        app._active = False
        app._notif_count = 0
        app._imu_characteristic_name = "ImuSensorData"
        return app

    @property
    def is_active(self) -> bool:
        with self._state_lock:
            return self._active

    def set_bounds(self, x_max: float, y_max: float) -> None:
        with self._state_lock:
            self.processor.set_bounds(x_max, y_max)

    def enable(self) -> None:
        with self._state_lock:
            if self._active:
                return
        self._configure_processor_from_remote()
        with self._state_lock:
            self.processor.reset()
            self._notif_count = 0
        self.bt_app.register_raw_notification_handler(self._imu_characteristic_name, self._on_imu_notification)
        self._start_notifications()
        with self._state_lock:
            self._active = True
        logger.info("IMU pointer streaming enabled")

    def disable(self) -> None:
        with self._state_lock:
            if not self._active:
                return
            self._active = False
            notif_count = self._notif_count
        self._stop_notifications()
        self.bt_app.unregister_raw_notification_handler(self._imu_characteristic_name, self._on_imu_notification)
        self._write_command("ImuSamplingStart", 0)
        self._write_command("ImuSamplingEnable", 0)
        logger.info(f"IMU pointer streaming disabled ({notif_count} notifications received)")

    def _characteristic(self, name: str) -> str:
        return self.bt_app.remote_characteristics[name]

    def _start_notifications(self) -> None:
        imu_uuid = self._characteristic("ImuSensorData")
        self.bt_app.bt.notify(imu_uuid, self.bt_app.on_ble_notification)
        self._write_command("ImuSamplingEnable", 1)
        threading.Event().wait(0.1) # IMU might reset
        self._write_command("ImuSamplingStart", 1)

    def _stop_notifications(self) -> None:
        imu_uuid = self._characteristic("ImuSensorData")
        self.bt_app.bt.notify(imu_uuid, None)

    def _write_command(self, name: str, value: int) -> None:
        self.bt_app.bt.write(self._characteristic(name), value.to_bytes(1, "little"))

    def _configure_processor_from_remote(self) -> None:
        data = self.bt_app.bt.read(self._characteristic("ImuSensorConfig"))
        if data is None:
            raise ValueError("Failed to read IMU config from remote")
        if len(data) != _IMU_CONFIG_SIZE:
            raise ValueError(f"Unexpected IMU config size {len(data)} (expected {_IMU_CONFIG_SIZE})")
        sample_rate_hz, accel_scale_g, gyro_scale_dps = struct.unpack(_IMU_CONFIG_FMT, data)
        if sample_rate_hz > 0:
            self.processor.set_odr(sample_rate_hz)
        if accel_scale_g > 0:
            self.processor.set_accel_unit_g(accel_scale_g / _IMU_SCALE_DIVISOR)
        if gyro_scale_dps > 0:
            self.processor.set_gyro_unit_dps(gyro_scale_dps / _IMU_SCALE_DIVISOR)
        logger.info(f"Applied IMU config: odr={sample_rate_hz}Hz accel={accel_scale_g:.3f}g gyro={gyro_scale_dps:.3f}dps")

    def _on_imu_notification(self, data: bytes) -> None:
        with self._state_lock:
            if not self._active:
                return
            self._notif_count += 1
            x, y = self.processor.process(data)
        if self.event_bus:
            self.event_bus.publish(EventType.POINTER_POSITION, (x, y))
