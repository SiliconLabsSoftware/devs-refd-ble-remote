## @file pointer/processor.py
# @brief IMU pointer coordinate processing.
# @ingroup receiver_on_host
import math
import struct
from typing import Tuple

from log import get_logger

logger = get_logger(__name__)

_SAMPLE_FMT = "<6h"  # gx, gy, gz, ax, ay, az
_SAMPLE_SIZE = struct.calcsize(_SAMPLE_FMT)


class PointerProcessor:
    """Turns IMU batches into a gyro-driven screen pointer."""
    _BOOST_START_DPS = 4.0
    _BOOST_MID_DPS = 10.0
    _BOOST_MID_GAIN = 1.5
    _BOOST_HIGH_GAIN = 2.2

    def __init__(
        self,
        x_max: float = 1.0,
        y_max: float = 1.0,
        sensitivity: float = 1.0,
        odr_hz: float = 208.0,
        gyro_unit_dps: float = 0.1,
        accel_unit_g: float = 0.001,
        invert_x: bool = False,
        invert_y: bool = True,
        gyro_deadband_dps: float = 0.6,
        stationary_gyro_dps: float = 1.2,
        stationary_accel_tolerance_g: float = 0.12,
        bias_alpha: float = 0.01,
    ):
        self._x_max = float(x_max)
        self._y_max = float(y_max)
        self._sensitivity = float(sensitivity)
        self._odr_hz = float(odr_hz) if odr_hz > 0 else 208.0
        self._dt = 1.0 / self._odr_hz
        self._gyro_unit_dps = float(gyro_unit_dps)
        self._accel_unit_g = float(accel_unit_g)
        self._sign_x = -1.0 if invert_x else 1.0
        self._sign_y = -1.0 if invert_y else 1.0
        self._gyro_deadband_dps = max(0.0, float(gyro_deadband_dps))
        self._stationary_gyro_dps = max(0.0, float(stationary_gyro_dps))
        self._stationary_capture_dps = self._stationary_gyro_dps + self._gyro_deadband_dps
        self._stationary_accel_tolerance_g = max(0.0, float(stationary_accel_tolerance_g))
        self._bias_alpha = min(1.0, max(0.0, float(bias_alpha)))
        self._bias_gx = 0.0
        self._bias_gy = 0.0
        self._bias_gz = 0.0
        self._x = self._x_max / 2.0
        self._y = self._y_max / 2.0

        logger.info(
            f"PointerProcessor: bounds=({self._x_max:.0f},{self._y_max:.0f}), "
            f"odr={self._odr_hz:.1f}Hz, sensitivity={self._sensitivity:.2f}px/deg, "
            f"deadband={self._gyro_deadband_dps:.2f}dps"
        )

    def process(self, data: bytes) -> Tuple[float, float]:
        usable_len = self._usable_len(data)
        if usable_len == 0:
            return self.position
        start_x, start_y = self._x, self._y
        samples = 0
        for raw_sample in struct.iter_unpack(_SAMPLE_FMT, data[:usable_len]):
            self._process_sample(raw_sample)
            samples += 1
        logger.debug(
            f"IMU: {samples} samples, d=({self._x - start_x:+.1f},{self._y - start_y:+.1f}), "
            f"pos=({self._x:.1f},{self._y:.1f}), "
            f"bias=({self._bias_gx:+.2f},{self._bias_gy:+.2f},{self._bias_gz:+.2f})dps"
        )
        return self.position

    def reset(self) -> None:
        self._x = self._x_max / 2.0
        self._y = self._y_max / 2.0
        self._bias_gx = self._bias_gy = self._bias_gz = 0.0
        logger.info(f"PointerProcessor reset to center ({self._x:.1f}, {self._y:.1f})")

    def set_bounds(self, x_max: float, y_max: float) -> None:
        self._x_max = float(x_max)
        self._y_max = float(y_max)
        self.reset()

    def set_sensitivity(self, sensitivity: float) -> None:
        self._sensitivity = float(sensitivity)

    def set_odr(self, odr_hz: float) -> None:
        if odr_hz > 0:
          self._odr_hz = float(odr_hz)
        self._dt = 1.0 / self._odr_hz

    def set_gyro_unit_dps(self, unit: float) -> None:
        self._gyro_unit_dps = float(unit)

    def set_accel_unit_g(self, unit: float) -> None:
        self._accel_unit_g = float(unit)

    @property
    def position(self) -> Tuple[float, float]:
        return self._x, self._y

    def _usable_len(self, data: bytes) -> int:
        if not data or len(data) < _SAMPLE_SIZE:
            logger.warning(f"Dropping malformed IMU packet (len={len(data) if data else 0}, need >= {_SAMPLE_SIZE})")
            return 0
        usable_len = (len(data) // _SAMPLE_SIZE) * _SAMPLE_SIZE
        if usable_len != len(data):
            logger.warning(f"IMU packet is not sample-aligned (len={len(data)}, using={usable_len})")
        return usable_len

    def _process_sample(self, raw_sample: Tuple[int, int, int, int, int, int]) -> None:
        gx, gy, gz, ax, ay, az = raw_sample
        _, gy_dps, gz_dps = self._corrected_gyro(gx, gy, gz, ax, ay, az)
        gy_motion, gz_motion = self._scaled_planar_motion(gy_dps, gz_dps)
        dx = self._sign_x * gz_motion * self._dt * self._sensitivity
        dy = self._sign_y * gy_motion * self._dt * self._sensitivity
        self._x = self._clamp(self._x + dx, self._x_max)
        self._y = self._clamp(self._y + dy, self._y_max)

    def _corrected_gyro(self, gx: int, gy: int, gz: int,
                        ax: int, ay: int, az: int) -> Tuple[float, float, float]:
        gx_dps = gx * self._gyro_unit_dps
        gy_dps = gy * self._gyro_unit_dps
        gz_dps = gz * self._gyro_unit_dps
        if self._is_stationary(gy_dps, gz_dps, ax, ay, az):
            self._learn_bias(gx_dps, gy_dps, gz_dps)
            return 0.0, 0.0, 0.0
        return gx_dps - self._bias_gx, gy_dps - self._bias_gy, gz_dps - self._bias_gz

    def _is_stationary(self, gy: float, gz: float, ax: int, ay: int, az: int) -> bool:
        if math.hypot(gy, gz) > self._stationary_capture_dps:
            return False
        ax_g = ax * self._accel_unit_g
        ay_g = ay * self._accel_unit_g
        az_g = az * self._accel_unit_g
        accel_mag = math.sqrt(ax_g * ax_g + ay_g * ay_g + az_g * az_g)
        return abs(accel_mag - 1.0) <= self._stationary_accel_tolerance_g

    def _learn_bias(self, gx: float, gy: float, gz: float) -> None:
        alpha = self._bias_alpha
        self._bias_gx += alpha * (gx - self._bias_gx)
        self._bias_gy += alpha * (gy - self._bias_gy)
        self._bias_gz += alpha * (gz - self._bias_gz)

    def _deadband(self, value: float) -> float:
        if abs(value) <= self._gyro_deadband_dps:
            return 0.0
        return value - math.copysign(self._gyro_deadband_dps, value)

    def _scaled_motion_magnitude(self, magnitude: float) -> float:
        if magnitude <= self._BOOST_START_DPS:
            return magnitude

        if magnitude <= self._BOOST_MID_DPS:
            shaped = self._BOOST_START_DPS + (magnitude - self._BOOST_START_DPS) * self._BOOST_MID_GAIN
        else:
            shaped = self._BOOST_START_DPS
            shaped += (self._BOOST_MID_DPS - self._BOOST_START_DPS) * self._BOOST_MID_GAIN
            shaped += (magnitude - self._BOOST_MID_DPS) * self._BOOST_HIGH_GAIN
        return shaped

    def _scaled_planar_motion(self, gy_dps: float, gz_dps: float) -> Tuple[float, float]:
        gy_motion = self._deadband(gy_dps)
        gz_motion = self._deadband(gz_dps)
        magnitude = math.hypot(gy_motion, gz_motion)
        if magnitude <= 1.0e-9:
            return 0.0, 0.0
        shaped_magnitude = self._scaled_motion_magnitude(magnitude)
        scale = shaped_magnitude / magnitude
        return gy_motion * scale, gz_motion * scale

    def _clamp(self, value: float, upper: float) -> float:
        return max(0.0, min(upper, value))
